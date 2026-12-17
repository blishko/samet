#include "Context.hpp"

#include "ImplicationGraph.hpp"

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>
#include <utils/Tracing.hpp>

#include <ranges>

#ifdef TRACING_ENABLED
#include <sat/Formatting.hpp>

#include <format>
#endif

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
        res = check_external_info();
        if (res != Result::UNKNOWN) {
            continue;
        }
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
                auto conflict_clause = result.get_conflict();
                auto next_action = process_external_clause(Clause{std::move(conflict_clause)});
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
    propagation_queue.push_back(lit);
}

Result Context::check_external_info() {
    if (not external_propagator_proxy.has_propagator())
        return Result::UNKNOWN;
    auto const propagate_result = check_external_propagate();
    if (propagate_result == Result::UNSAT) { return Result::UNSAT; }
    VERIFY(propagate_result == Result::UNKNOWN);
    auto const external_clauses_result = check_external_clauses();
    // TODO: If we have propagated something while checking external clauses, we could try another round of external propagate
    return external_clauses_result;

}

Result Context::check_external_propagate() {
    VERIFY(external_propagator_proxy.has_propagator());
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
            if (maybe_conflict) {
                // NOTE: Let's stop with external propagation even if we only backtrack (to fix the conflict).
                return process_conflict(*maybe_conflict);
            }
        }
        external_propagator_proxy.notify_assignments();
        maybeLiteral = external_propagator_proxy.cb_external_propagate();
    }
    return Result::UNKNOWN;
}

Result Context::check_external_clauses() {
    VERIFY(external_propagator_proxy.has_propagator());
    external_propagator_proxy.notify_assignments();
    bool external_clause_exists = external_propagator_proxy.cb_has_external_clause();
    while (external_clause_exists) {
        auto clause = external_propagator_proxy.get_external_clause();
        auto const result = process_external_clause(std::move(clause));
        switch (result) {
            case NextAction::UNDEF:
                SHOULD_BE_UNREACHABLE;
            case NextAction::PROPAGATE: {
                while (true) {
                    auto maybeConflict = propagate();
                    if (not maybeConflict)
                        break;
                    auto const res = process_conflict(*maybeConflict);
                    if (res == Result::UNSAT)
                        return res;
                    VERIFY(not propagation_queue.is_empty());
                }
            }
            case NextAction::DECIDE:
                break;
            case NextAction::UNSAT:
                return Result::UNSAT;
        }
        external_propagator_proxy.notify_assignments();
        external_clause_exists = external_propagator_proxy.cb_has_external_clause();
    }
    return Result::UNKNOWN;
}

Context::NextAction Context::process_external_clause(Clause clause) {
    VERIFY(not clause.is_empty());
    ++stats.external_clauses;
    // TODO: Ensure the clause is normalized
    // TODO: Unify with add_original_clause?
    auto const tag = clauses::ClauseTag::ORIGINAL; // TODO: Enable forgettable external clauses
    auto const maybe_min_level_where_satisfied = [&] {
        std::optional<dec_lev_t> satisfied_at = std::nullopt;
        for (Literal l : clause) {
            if (not assignment.is_true(l)) { continue; }
            auto level = implication_graph.decision_level(l.var());
            if (not satisfied_at or satisfied_at.value() > level) { satisfied_at = level; }
        }
        return satisfied_at;
    }();
    if (maybe_min_level_where_satisfied) {
        if (maybe_min_level_where_satisfied.value() == 0) {
            return NextAction::DECIDE; // Satisfied at level 0 -> We can ignore it
        }
        if (clause.size() == 1) {
            TODO;
        }
        attach_clause(allocate_clause(std::move(clause)), tag);
        return NextAction::DECIDE;
    }
    // Here we know the clause is not satisfied, let's check if it is falsified
    if (bool const falsified = std::ranges::all_of(clause, [&](Literal const l) { return assignment.is_false(l); })) {
        dec_lev_t const max_decision_level = std::ranges::max(
            clause | std::views::transform([this](Literal const lit) { return implication_graph.decision_level(lit.var()); })
        );
        if (max_decision_level < current_decision_level()) {
            backtrack(max_decision_level);
        }

        auto const ref = allocate_clause(std::move(clause));
        // TODO: attach this clause as well or not?
        auto res = process_conflict(Conflict{ref});
        switch (res) {
            case Result::UNSAT:
                return NextAction::UNSAT;
            case Result::UNKNOWN:
                return NextAction::PROPAGATE;
            default:
                SHOULD_BE_UNREACHABLE;
        }
    }
    // Here we know the clause is not satisfied nor falsified -> just do what you would do with original clause
    if (clause.size() == 1) {
        backtrack(0);
        process_assigned_literal(clause[0], implication_graph::Reason::from_unit_clause());
        return NextAction::PROPAGATE;
    }
    // TODO: We can propagate if there is only one non-falsified literal
    attach_clause(allocate_clause(std::move(clause)), tag);
    return NextAction::DECIDE;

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
    auto const maybeVar = assignment.get_unassigned();
    if (not maybeVar)
        return std::nullopt;
    auto const var = *maybeVar;
    auto const maybeLit = external_propagator_proxy.cb_decide_polarity(var);
    // TODO: Improve
    return maybeLit.value_or(Literal(var, Sign::POSITIVE));
}

Result Context::process_conflict(Conflict conflict) {
    ++stats.conflicts;
    auto [backtrack_level, learnt_clause] = conflict_analysis.analyze_conflict(conflict);

    if (learnt_clause.is_empty()) {
        VERIFY(backtrack_level == 0);
        VERIFY(trail.current_decision_level() == 0);
        return Result::UNSAT;
    }
    backtrack(backtrack_level);

    Literal const assigned_lit = learnt_clause[0];
    VERIFY(not assignment.has_value(assigned_lit));
    implication_graph::Reason const reason = [&]() {
        if (learnt_clause.size() == 1) { return implication_graph::Reason::from_unit_clause(); }
        clauses::ClauseRef const cref = allocate_clause(std::move(learnt_clause));
        attach_clause(cref, clauses::ClauseTag::LEARNT);
        return implication_graph::Reason::from_clause(cref);
    }();
    process_assigned_literal(assigned_lit, reason);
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
    });
    external_propagator_proxy.notify_backtrack(level);
    // TODO: We don't need to drop the information in implication graph!?
}

Result Context::add_original_clause(Clause clause) {
    VERIFY(current_decision_level() == 0);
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
        attach_clause(allocate_clause(Clause{std::move(literals)}), clauses::ClauseTag::ORIGINAL);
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
    this->watchlists.new_var();
}

void Context::remove_satisfied_clauses() {
    auto is_satisfied = [this](clauses::ClauseRef const cref) {
        auto const & clause = clause_allocator.get(cref);
        return std::ranges::any_of(clause, [this](Literal const l) { return assignment.is_true(l); });
    };
    clause_database.delete_clauses([&](clauses::ClauseRef const cref) {
        bool const should_delete = is_satisfied(cref);
        if (should_delete) { detach_clause(cref); }
        return should_delete;
    });
}

} // namespace samet::sat::internal
