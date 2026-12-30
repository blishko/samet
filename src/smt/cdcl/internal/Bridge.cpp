#include "Bridge.hpp"

#include <smt/Proof.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <algorithm>
#include <utility>

namespace samet::smt::cdcl::internal {

namespace {
std::vector<sat::Literal> negate_literals(std::vector<sat::Literal> literals) {
    std::ranges::transform(literals, literals.begin(), [](sat::Literal const l) { return ~l; });
    return literals;
}
} // namespace

void Bridge::notify_assignment(std::vector<sat::Literal> const & lits) {
    trail.insert(trail.end(), lits.begin(), lits.end());
    notify_literals();
}
void Bridge::notify_new_decision_level() {
    VERIFY(next_position_to_notify == trail.size());
    decision_levels.push_back(trail.size());
    theory_module.make_checkpoint();
}
void Bridge::notify_backtrack(std::size_t const new_level) {
    if (new_level >= decision_levels.size()) { return; }
    auto const new_trail_size = decision_levels[new_level];
    auto const decision_levels_to_pop = decision_levels.size() - new_level;
    for (std::size_t i = 0u; i < decision_levels_to_pop; ++i) {
        decision_levels.pop_back();
        theory_module.backtrack_to_last_checkpoint();
    }
    assert(decision_levels.size() == new_level);
    VERIFY(new_trail_size <= trail.size());
    trail.erase(trail.begin() + new_trail_size, trail.end());
    assert(trail.size() == new_trail_size);
    next_position_to_notify = std::min(next_position_to_notify, trail.size());
}
std::optional<sat::Literal> Bridge::cb_decide() {
    return std::nullopt;
}
std::optional<sat::Literal> Bridge::cb_decide_polarity(sat::Variable const v) {
    return theory_module.decide_polarity(v);
}
std::optional<sat::Literal> Bridge::cb_propagate() {
    return theory_module.propagate();
}
bool Bridge::cb_check_found_model(const std::vector<sat::Literal> & model) {
    VERIFY(model.size() == trail.size());
    VERIFY(std::ranges::equal(trail, model));
    notify_literals();
    auto const res = theory_module.check_satisfiability();
    switch (res) {
        case Result::SAT:
            return true;
        case Result::UNSAT:
            conflicts.push_back(theory_module.get_conflict());
            return false;
        default: {
            SHOULD_BE_UNREACHABLE;
        }
    }
    std::unreachable();
}
bool Bridge::cb_has_external_clause() {
    if (not conflicts.empty()) {
        return true;
    }
    if (next_position_to_notify < trail.size()) {
        notify_literals();
    }
    auto const res = theory_module.partial_satisfiability_check();
    switch (res) {
        case PartialConflictCheckResult::CONFLICT_NOT_FOUND:
            return false;
        case PartialConflictCheckResult::CONFLICT_FOUND:
            conflicts.push_back(theory_module.get_conflict());
            return true;
    }
    std::unreachable();
}
sat::ExternalClause Bridge::cb_add_external_clause() {
    VERIFY(not conflicts.empty());
    auto [literals, coefficients] = std::move(conflicts.back());
    conflicts.pop_back();
    auto clause = negate_literals(std::move(literals));
    if (proof_store) { proof_store->add_input_clause(clause, Proof::Farkas{std::move(coefficients)}); }
    // The clauses are theory conflicts, which the theory finds again
    return {.literals = std::move(clause), .forgettable = true};
}
std::vector<sat::Literal> Bridge::cb_add_reason_clause(sat::Literal const propagated_lit) {
    auto [literals, coefficients] = theory_module.explain(propagated_lit);
    auto clause = negate_literals(std::move(literals));
    if (proof_store) { proof_store->add_input_clause(clause, Proof::Farkas{std::move(coefficients)}); }
    return clause;
}

void Bridge::notify_literals() {
    while (next_position_to_notify < trail.size()) {
        theory_module.assert_literal(trail[next_position_to_notify++]);
    }
}

} // namespace samet::smt::cdcl::internal