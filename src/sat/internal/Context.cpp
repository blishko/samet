#include "Context.hpp"

#include "ImplicationGraph.hpp"

#include <utils/Todo.hpp>

#include <ranges>

namespace samet::sat::internal {

Context::Context() : conflict_analysis(*this), external_propagator_proxy(this) {}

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
        maybeConflict = external_propagate();
        if (maybeConflict.has_value()) {
            res = process_conflict(maybeConflict.value());
            continue;
        }
        maybeConflict = add_external_clause();
        if (maybeConflict.has_value()) {
            res = process_conflict(maybeConflict.value());
            continue;
        }
        auto maybeLiteral = decide();
        if (maybeLiteral.has_value()) {
            trail.new_decision_level();
            external_propagator_proxy.notify_new_decision_level();
            process_assigned_literal(maybeLiteral.value(), implication_graph::Reason::from_decision());
            external_propagator_proxy.notify_assignments();
        } else {
            auto result = external_propagator_proxy.cb_check_model();
            if (result.is_ok()) {
                return Result::SAT;
            } else {
                auto conflict_clause = result.get_conflict();
                auto maybeRef = process_external_clause(Clause{std::move(conflict_clause)});
                assert(maybeRef);
                res = process_conflict({*maybeRef});
            }
        }
    }
    return res;
}

std::optional<Conflict> Context::propagate() {
    std::optional<Conflict> maybeConflict = std::nullopt;
    while (not propagation_queue.is_empty()) {
        Literal lit = propagation_queue.pop_front();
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
    propagation_queue.push_back(lit);
}

std::optional<Conflict> Context::external_propagate() {
    if (not external_propagator_proxy.has_propagator())
        return std::nullopt;
    external_propagator_proxy.notify_assignments();
    auto maybeLiteral = external_propagator_proxy.cb_external_propagate();
    while (maybeLiteral) {
        Literal const lit = *maybeLiteral;
        if (assignment.is_true(lit)) {
            // skip, already known
        } else if (assignment.is_false(lit)) {
            TODO; // conflict
        } else {
            assert(not assignment.has_value(lit));
            process_assigned_literal(lit, implication_graph::Reason::from_external_propagator());
            auto maybe_conflict = propagate();
            if (maybe_conflict)
                return maybe_conflict;
        }
        external_propagator_proxy.notify_assignments();
        maybeLiteral = external_propagator_proxy.cb_external_propagate();
    }
    return std::nullopt;
}

std::optional<Conflict> Context::add_external_clause() {
    if (not external_propagator_proxy.has_propagator())
        return std::nullopt;
    external_propagator_proxy.notify_assignments();
    bool external_clause_exists = external_propagator_proxy.cb_has_external_clause();
    while (external_clause_exists) {
        auto clause = external_propagator_proxy.get_external_clause();
        bool const falsified = std::ranges::all_of(clause, [&](Literal const l) { return assignment.is_false(l); });
        auto maybeRef = process_external_clause(std::move(clause));
        if (falsified) {
            assert(maybeRef);
            return Conflict{maybeRef.value()};
        }
        auto maybeConflict = propagate();
        if (maybeConflict)
            return *maybeConflict;
        external_clause_exists = external_propagator_proxy.cb_has_external_clause();
    }
    return std::nullopt;
}

std::optional<clauses::ClauseRef> Context::process_external_clause(Clause clause) {
    auto is_satisfied_at_level_0 = [&] {
        return std::any_of(clause.begin(), clause.end(), [&](Literal const l) {
            return assignment.is_true(l) and implication_graph.decision_level(l.var()) == 0;
        });
    };
    if (is_satisfied_at_level_0()) {
        return std::nullopt;
    }
    auto const tag = ClauseTag::ORIGINAL; // TODO: Enable forgettable external clauses
    auto const ref = attach_clause(std::move(clause), tag);
    return ref;
}

std::optional<Literal> Context::decide() {
    if (external_propagator_proxy.has_propagator()) {
        external_propagator_proxy.notify_assignments();
        auto const maybeLit = external_propagator_proxy.cb_decide();
        if (maybeLit) {
            Literal const lit = *maybeLit;
            if (not assignment.has_value(lit))
                return maybeLit;
        }
    }
    auto const maybeVar = assignment.get_unassigned();
    if (not maybeVar)
        return std::nullopt;
    auto const var = *maybeVar;
    auto const maybeLit = external_propagator_proxy.cb_decide_polarity(var);
    // TODO: Improve
    return maybeLit.value_or(Literal(var, Sign::POSITIVE));
}

Result Context::process_conflict(Conflict conflict) {
    auto [backtrack_level, learnt_clause] = conflict_analysis.analyze_conflict(conflict);

    if (learnt_clause.is_empty()) {
        assert(backtrack_level == 0);
        assert(trail.current_decision_level() == 0);
        return Result::UNSAT;
    }
    backtrack(backtrack_level);

    Literal assigned_lit = learnt_clause[0];
    assert(not assignment.has_value(assigned_lit));
    implication_graph::Reason reason = [&]() {
        if (learnt_clause.size() == 1) { return implication_graph::Reason::from_unit_clause(); }
        clauses::ClauseRef cref = attach_clause(std::move(learnt_clause), ClauseTag::LEARNT);
        return implication_graph::Reason::from_clause(cref);
    }();
    process_assigned_literal(assigned_lit, reason);
    return Result::UNKNOWN;
}

void Context::backtrack(dec_lev_t const level) {
    assert(level <= trail.current_decision_level()); // TODO: Check if this is really true
    trail.backtrack(level, [this](Literal lit) {
        assignment.unset(lit);
    });
    external_propagator_proxy.notify_backtrack(level);
    // TODO: We don't need to drop the information in implication graph!?
}

Result Context::add_original_clause(Clause clause) {
    assert(current_decision_level() == 0);
    for (Literal lit : clause) {
        add_var(lit.var());
    }
    auto literals = std::move(clause).as_vector_of_literals();
    // sort and remove duplicates
    std::sort(literals.begin(), literals.end());
    literals.erase(std::unique(literals.begin(), literals.end()), literals.end());
    // Ignore tautological clauses
    if (std::ranges::adjacent_find(literals, [](Literal l1, Literal l2) { return l1 == ~l2; }) != literals.end()) { return Result::UNKNOWN; }
    // Ignore satisfied clauses
    if (std::ranges::any_of(literals, [this](Literal l) { return assignment.is_true(l); })) { return Result::UNKNOWN; }
    // Remove falsified literals
    std::erase_if(literals, [this](Literal l) { return assignment.is_false(l); });

    if (literals.empty()) {
        return Result::UNSAT;
    }
    if (literals.size() == 1) {
        process_assigned_literal(literals[0], implication_graph::Reason::from_unit_clause());
    } else {
        attach_clause(Clause{std::move(literals)}, ClauseTag::ORIGINAL);
    }
    return Result::UNKNOWN;
}


clauses::ClauseRef Context::attach_clause(Clause clause, ClauseTag tag) {
    assert(clause.size() >= 2);
    Literal first = clause[0];
    Literal second = clause[1];
    auto ref = clause_allocator.add_clause(std::move(clause));
    switch (tag) {
        case ClauseTag::ORIGINAL:
            clause_database.add_input_clause(ref);
            break;
        case ClauseTag::LEARNT:
            clause_database.add_learnt_clause(ref);
            break;
    }
    watchlists.watch(ref, first, second);
    return ref;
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
    this->watchlists.new_var();
}



}
