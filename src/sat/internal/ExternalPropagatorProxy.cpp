#include "ExternalPropagatorProxy.hpp"

#include "Context.hpp"

#include <span>

namespace samet::sat::internal {
std::optional<Literal> ExternalPropagatorProxy::cb_external_propagate() {
    if (not propagator)
        return std::nullopt;
    return propagator->cb_propagate();
}

bool ExternalPropagatorProxy::cb_has_external_clause() {
    return propagator and propagator->cb_has_external_clause();
}

Clause ExternalPropagatorProxy::get_external_clause() {
    assert(propagator);
    auto literals = propagator->cb_add_external_clause();
    return Clause(std::move(literals));
}

Clause ExternalPropagatorProxy::get_reason_clause(Literal const propagated_lit) const {
    assert(propagator);
    return Clause(propagator->cb_add_reason_clause(propagated_lit));
}

std::optional<Literal> ExternalPropagatorProxy::cb_decide() {
    if (not propagator)
        return std::nullopt;
    return propagator->cb_decide();
}

std::optional<Literal> ExternalPropagatorProxy::cb_decide_polarity(Variable v) {
    if (not propagator)
        return std::nullopt;
    return propagator->cb_decide_polarity(v);
}

ExternalPropagatorProxy::CheckModelResult ExternalPropagatorProxy::cb_check_model() {
    if (not propagator)
        return CheckModelResult::make_ok();
    bool const ok = propagator->cb_check_found_model(context->current_trail());
    if (ok)
        return CheckModelResult::make_ok();
    bool const has_conflict_clause = propagator->cb_has_external_clause();
    if (not has_conflict_clause) {
        throw std::logic_error("External propagator did not fulfill expected contract");
    }
    auto clause = propagator->cb_add_external_clause();
    return CheckModelResult::make_conflict(std::move(clause));
}

void ExternalPropagatorProxy::notify_new_decision_level() {
    if (propagator)
        propagator->notify_new_decision_level();
}

void ExternalPropagatorProxy::notify_assignments() {
    if (not propagator)
        return;
    VERIFY(next_trail_element_to_check <= context->current_trail().size());
    if (next_trail_element_to_check == context->current_trail().size()) { return; }
    auto literals_to_notify = std::span{context->current_trail()}.subspan(next_trail_element_to_check);
    VERIFY(assignments_to_propagate.empty());
    assignments_to_propagate.reserve(literals_to_notify.size());
    std::ranges::copy(literals_to_notify, std::back_inserter(assignments_to_propagate));
    propagator->notify_assignment(assignments_to_propagate);
    assignments_to_propagate.clear();
    next_trail_element_to_check = context->current_trail().size();
}

void ExternalPropagatorProxy::notify_backtrack(std::size_t const level) {
    if (not propagator)
        return;
    propagator->notify_backtrack(level);
    next_trail_element_to_check = std::min(next_trail_element_to_check, context->current_trail().size());
}

} // namespace samet::sat::internal