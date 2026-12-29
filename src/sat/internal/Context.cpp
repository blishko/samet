#include "Context.hpp"

#include "ImplicationGraph.hpp"

#include <utils/Macros.hpp>
#include <utils/Tracing.hpp>

#include <algorithm>
#include <functional>
#include <limits>
#include <optional>
#include <ranges>
#include <vector>

#ifdef TRACING_ENABLED
#include <sat/Formatting.hpp>

#include <format>
#endif

namespace samet::sat::internal {

namespace {
/// Returns the literals sorted and without duplicates, or nothing if the clause is a tautology
std::optional<std::vector<Literal>> normalize(Clause clause) {
    auto literals = std::move(clause).as_vector_of_literals();
    std::sort(literals.begin(), literals.end());
    literals.erase(std::unique(literals.begin(), literals.end()), literals.end());
    if (std::ranges::adjacent_find(literals, [](Literal l1, Literal l2) { return l1 == ~l2; }) != literals.end()) {
        return std::nullopt;
    }
    return literals;
}
} // namespace

Context::Context() : conflict_analysis(*this, proof), propagation_queue(trail), external_propagator_proxy(this), proof(*this) {}

void Context::connect_external_propagator(ExternalPropagator * p) {
    external_propagator_proxy.set_external_propagator(p);
}

Result Context::check() {
    Result res = Result::UNKNOWN;
    while (res == Result::UNKNOWN) {
        auto maybeConflict = propagate();
        if (maybeConflict.has_value()) {
            res = process_conflict(maybeConflict.value());
            continue;
        }
        auto const next_action = check_external_info();
        if (next_action == NextAction::UNSAT) { return Result::UNSAT; }
        if (next_action == NextAction::PROPAGATE) { continue; }
        if (current_decision_level() == 0) {
            remove_satisfied_clauses();
        }
        auto maybeLiteral = decide();
        if (maybeLiteral.has_value()) {
            TRACE("sat", std::format("Literal {} picked as the decision at level {}", maybeLiteral.value(), current_decision_level()));
            ++stats.decisions;
            trail.new_decision_level();
            external_propagator_proxy.notify_new_decision_level();
            process_assigned_literal(maybeLiteral.value(), implication_graph::Reason::from_decision());
            external_propagator_proxy.notify_assignments();
        } else {
            auto result = external_propagator_proxy.cb_check_model();
            if (result.is_ok()) {
                return Result::SAT;
            } else {
                auto next_action = process_external_clause(std::move(result).get_conflict());
                if (next_action == NextAction::UNSAT) { return Result::UNSAT; }
                VERIFY(next_action == NextAction::PROPAGATE);
                res = Result::UNKNOWN; // continue with propagation in the next iteration
            }
        }
    }
    return res;
}

std::optional<Conflict> Context::propagate() {
    std::optional<Conflict> maybeConflict = std::nullopt;
    while (not propagation_queue.is_empty()) {
        Literal lit = propagation_queue.pop_front();
        ++stats.propagations;
        Literal falsified_lit = ~lit;
        auto & watches = watchlists.watched_by(falsified_lit);
        std::size_t to_read = 0;
        std::size_t to_write = 0;
        auto size = watches.size();
        loop_over_watches:
        while (to_read != size) {
            auto watch = watches[to_read];
            ++to_read;
            if (assignment.is_true(watch.blocking_literal)) {
                watches[to_write] = std::move(watch);
                ++to_write;
                continue;
            }
            // Ensure the falsified literal is clause[1]
            auto & clause = clause_allocator.get(watch.clause_ref);
            assert(clause.size() >= 2);
            if (clause[0] == falsified_lit) {
                clause.swap(0,1);
            }
            assert(clause[1] == falsified_lit);
            Literal other_watched_literal = clause[0];
            watch.blocking_literal = other_watched_literal;
            if (assignment.is_true(other_watched_literal)) {
                watches[to_write] = std::move(watch);
                ++to_write;
                continue;
            }
            // Look for new watched literal
            for (unsigned i = 2u; i < clause.size(); ++i) {
                Literal l = clause[i];
                if (not assignment.is_false(l)) {
                    clause.swap(1, i);
                    watchlists.watched_by(l).push_back(watch);
                    // Deliberately not incrementing to_write, effectively removing this watch from watchlist of falsified_lit
                    goto loop_over_watches;
                }
            }
            // We did not find other literal to watch. The clause is either satisfied or we propagate
            watches[to_write] = watch;
            ++to_write;

            if (assignment.is_false(other_watched_literal)) {
                // clause is falsified and we have a conflict
                maybeConflict = Conflict{watch.clause_ref};
                propagation_queue.clear();
                // Copy remaining watches
                while (to_read < size) {
                    watches[to_write++] = watches[to_read++];
                }
            } else {
                // clause is unit
                assert(not assignment.has_value(other_watched_literal));
                process_assigned_literal(other_watched_literal, implication_graph::Reason::from_clause(watch.clause_ref));
            }
        }
        assert(to_write <= watches.size());
        while (to_write < watches.size()) { watches.pop_back(); }
    }
    return maybeConflict;
}

void Context::process_assigned_literal(Literal const lit, implication_graph::Reason const reason) {
    assert(not assignment.has_value(lit));
    assignment.set(lit);
    implication_graph.literal_assigned_event(lit, reason, trail.current_decision_level());
    trail.push(lit);
    // At level 0, every true literal needs the step of its unit clause; a unit clause as the reason has one already
    if (proof.is_active() and current_decision_level() == 0 and not reason.unit_clause()) {
        if (reason.external()) {
            proof.resolve_with_lemma(external_reason(lit));
        } else {
            proof.resolve_with(reason.general_clause_reason());
        }
        proof.derive_unit(lit);
    }
}

Context::NextAction Context::check_external_info() {
    if (not external_propagator_proxy.has_propagator()) { return NextAction::DECIDE; }
    if (auto const next_action = check_external_propagate(); next_action != NextAction::DECIDE) { return next_action; }
    return check_external_clauses();
}

Context::NextAction Context::check_external_propagate() {
    VERIFY(external_propagator_proxy.has_propagator());
    external_propagator_proxy.notify_assignments();
    while (auto const maybeLiteral = external_propagator_proxy.cb_external_propagate()) {
        Literal const lit = *maybeLiteral;
        if (assignment.is_true(lit)) { continue; } // skip, already known
        if (assignment.is_false(lit)) {
            // The reason is false: a conflict, or a missed propagation at a lower level
            return process_external_clause({.literals = external_reason(lit).as_vector_of_literals()});
        }
        ++stats.external_propagations;
        process_assigned_literal(lit, implication_graph::Reason::from_external_propagator());
        return NextAction::PROPAGATE;
    }
    return NextAction::DECIDE;
}

Context::NextAction Context::check_external_clauses() {
    VERIFY(external_propagator_proxy.has_propagator());
    external_propagator_proxy.notify_assignments();
    while (external_propagator_proxy.cb_has_external_clause()) {
        auto const next_action = process_external_clause(external_propagator_proxy.get_external_clause());
        if (next_action != NextAction::DECIDE) { return next_action; }
    }
    return NextAction::DECIDE;
}

Clause Context::external_reason(Literal const lit) const {
    Clause reason = external_propagator_proxy.get_reason_clause(lit);
    VERIFY(std::ranges::contains(reason, lit));
    VERIFY(std::ranges::all_of(reason, [&](Literal const l) {
        return l == lit or (l != ~lit and assignment.is_false(l));
    }));
    // Not checked: that the other literals were assigned before lit; otherwise, a VERIFY fails later
    return reason;
}

Context::NextAction Context::process_external_clause(ExternalClause clause) {
    VERIFY(not clause.literals.empty());
    ++stats.external_clauses;
    proof.add_lemma(clause.literals);
    auto normalized = normalize(Clause{clause.literals});
    if (not normalized) { return NextAction::DECIDE; } // Ignore a tautology
    auto & literals = normalized.value();
    auto const level_of = [this](Literal const lit) { return implication_graph.decision_level(lit.var()); };
    if (std::ranges::any_of(literals, [&](Literal const l) { return assignment.is_true(l) and level_of(l) == 0; })) {
        return NextAction::DECIDE; // Ignore a clause satisfied at level 0
    }
    // Watch the two literals that become false last: those that are not false, then false ones from the highest level
    auto const watch_priority = [&](Literal const l) {
        return assignment.is_false(l) ? level_of(l) : std::numeric_limits<dec_lev_t>::max();
    };
    std::ranges::partial_sort(literals, std::ranges::next(literals.begin(), 2, literals.end()), std::ranges::greater{},
                              watch_priority);
    Literal const first = literals[0];
    std::optional<Literal> const second = literals.size() > 1 ? std::optional{literals[1]} : std::nullopt;
    auto const ref = allocate_clause(Clause{std::move(literals)});
    proof.derive_simplified(ref, clause.literals);
    if (second) {
        attach_clause(ref, clause.forgettable ? clauses::ClauseTag::LEARNT : clauses::ClauseTag::ORIGINAL);
        if (not assignment.is_false(*second) or assignment.is_true(first)) { return NextAction::DECIDE; }
    }
    // The clause became unit or false at the level of its second literal, or at level 0 if it has only one literal
    dec_lev_t const level = second ? level_of(*second) : 0;
    if (assignment.is_false(first) and level_of(first) > level) {
        // This conflict skips analysis, which could only shorten the clause: bump the variables it would see
        std::vector<Variable> involved;
        for (Literal const lit : clause_allocator.get(ref)) {
            if (level_of(lit) > 0) { involved.push_back(lit.var()); }
        }
        decision_heuristic.on_conflict(involved);
    }
    if (level < current_decision_level()) { backtrack(level); }
    if (assignment.is_false(first)) {
        switch (process_conflict(Conflict{ref})) {
            case Result::UNSAT:
                return NextAction::UNSAT;
            case Result::UNKNOWN:
                return NextAction::PROPAGATE;
            default:
                SHOULD_BE_UNREACHABLE;
        }
    }
    auto const reason = second ? implication_graph::Reason::from_clause(ref) : implication_graph::Reason::from_unit_clause();
    process_assigned_literal(first, reason);
    return NextAction::PROPAGATE;
}

std::optional<Literal> Context::decide() {
    VERIFY(propagation_queue.is_empty());
    if (external_propagator_proxy.has_propagator()) {
        external_propagator_proxy.notify_assignments();
        auto const maybeLit = external_propagator_proxy.cb_decide();
        if (maybeLit) {
            Literal const lit = *maybeLit;
            if (not assignment.has_value(lit))
                return maybeLit;
        }
    }
    if (current_trail().size() == assignment.var_count()) { return std::nullopt; }
    auto const var = decision_heuristic.next_decision(assignment);
    auto const maybeLit = external_propagator_proxy.cb_decide_polarity(var);
    VERIFY(not maybeLit or maybeLit->var() == var);
    return maybeLit.value_or(decision_heuristic.saved_literal(var));
}

Result Context::process_conflict(Conflict conflict) {
    ++stats.conflicts;
    auto [backtrack_level, learnt_clause] = conflict_analysis.analyze_conflict(conflict);
    decision_heuristic.on_conflict(conflict_analysis.analyzed_variables());
    stats.learnt_literals += learnt_clause.size();
    auto const ref = allocate_clause(std::move(learnt_clause));
    proof.derive_learnt(ref);

    Clause const & learnt = clause_allocator.get(ref);
    if (learnt.is_empty()) {
        VERIFY(backtrack_level == 0);
        VERIFY(trail.current_decision_level() == 0);
        return Result::UNSAT;
    }
    backtrack(backtrack_level);

    VERIFY(not assignment.has_value(learnt[0]));
    if (learnt.size() == 1) {
        process_assigned_literal(learnt[0], implication_graph::Reason::from_unit_clause());
    } else {
        attach_clause(ref, clauses::ClauseTag::LEARNT);
        process_assigned_literal(learnt[0], implication_graph::Reason::from_clause(ref));
    }
    return Result::UNKNOWN;
}

void Context::backtrack(dec_lev_t const level) {
    VERIFY(level <= trail.current_decision_level());
    if (level == trail.current_decision_level()) {
        VERIFY(level == 0);
        return;
    }
    trail.backtrack(level, [this](Literal const lit) {
        assignment.unset(lit);
        decision_heuristic.on_unassign(lit);
    });
    propagation_queue.on_backtrack();
    external_propagator_proxy.notify_backtrack(level);
    // TODO: We don't need to drop the information in implication graph!?
}

Result Context::add_original_clause(Clause const & clause) {
    VERIFY(current_decision_level() == 0);
    for (Literal lit : clause) {
        add_var(lit.var());
    }
    proof.add_input(clause);
    auto normalized = normalize(clause);
    // Ignore tautological clauses
    if (not normalized) { return Result::UNKNOWN; }
    auto & literals = normalized.value();
    // Ignore satisfied clauses
    if (std::ranges::any_of(literals, [this](Literal l) { return assignment.is_true(l); })) { return Result::UNKNOWN; }
    // Remove falsified literals
    std::erase_if(literals, [this](Literal l) { return assignment.is_false(l); });
    auto const ref = allocate_clause(Clause{std::move(literals)});
    proof.derive_simplified(ref, clause);

    Clause const & simplified = clause_allocator.get(ref);
    if (simplified.is_empty()) {
        return Result::UNSAT;
    }
    if (simplified.size() == 1) {
        process_assigned_literal(simplified[0], implication_graph::Reason::from_unit_clause());
    } else {
        attach_clause(ref, clauses::ClauseTag::ORIGINAL);
    }
    return Result::UNKNOWN;
}

clauses::ClauseRef Context::allocate_clause(Clause clause) {
    return clause_allocator.allocate_clause(std::move(clause));
}

void Context::attach_clause(clauses::ClauseRef const ref, clauses::ClauseTag const tag) {
    auto const & clause = clause_allocator.get(ref);
    VERIFY(clause.size() >= 2);
    clause_database.add_clause(ref, tag);
    watchlists.watch(ref, clause[0], clause[1]);
}

void Context::detach_clause(clauses::ClauseRef const cref) {
    auto const & clause = clause_allocator.get(cref);
    VERIFY(clause.size() >= 2);
    watchlists.unwatch(cref, clause[0], clause[1]);
}

void Context::add_var(Variable v) {
    while (assignment.var_count() <= v.index) {
        new_var();
    }
}

void Context::new_var() {
    this->implication_graph.new_var();
    this->assignment.new_var();
    this->conflict_analysis.new_var();
    this->decision_heuristic.new_var();
    this->watchlists.new_var();
}

void Context::remove_satisfied_clauses() {
    auto is_satisfied = [this](clauses::ClauseRef const cref) {
        auto const & clause = clause_allocator.get(cref);
        return std::ranges::any_of(clause, [this](Literal const l) { return assignment.is_true(l); });
    };
    clause_database.delete_clauses([&](clauses::ClauseRef const cref) {
        bool const should_delete = is_satisfied(cref);
        if (should_delete) {
            detach_clause(cref);
            proof.on_delete(cref);
        }
        return should_delete;
    });
}

} // namespace samet::sat::internal
