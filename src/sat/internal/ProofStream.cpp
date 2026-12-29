#include "ProofStream.hpp"

#include "Context.hpp"

#include <utils/Macros.hpp>

#include <algorithm>

namespace samet::sat::internal {

void ProofStream::Table::set(std::size_t const index, step_t const step) {
    if (index >= steps.size()) { steps.resize(index + 1, no_step); }
    steps[index] = step;
}

step_t ProofStream::Table::get(std::size_t const index) const {
    VERIFY(index < steps.size() and steps[index] != no_step);
    return steps[index];
}

void ProofStream::connect(ProofListener & listener) {
    VERIFY(context.var_count() == 0);
    listeners.push_back(&listener);
}

void ProofStream::add_input(std::span<Literal const> const clause) {
    if (not is_active()) { return; }
    step_t const step = new_step(clause);
    for (auto * const listener : listeners) { listener->notify_input(step, clause); }
}

void ProofStream::add_lemma(std::span<Literal const> const clause) {
    if (not is_active()) { return; }
    step_t const step = new_step(clause);
    for (auto * const listener : listeners) { listener->notify_lemma(step, clause); }
}

void ProofStream::resolve_with(clauses::ClauseRef const ref) {
    if (is_active()) { resolve_with(clause_steps.get(ref.offset), context.get_clause(ref)); }
}

void ProofStream::resolve_with_lemma(std::span<Literal const> const lemma) {
    if (not is_active()) { return; }
    add_lemma(lemma);
    resolve_with(last_step(), lemma);
}

void ProofStream::derive_learnt(clauses::ClauseRef const learnt) {
    if (not is_active()) { return; }
    derive(context.get_clause(learnt));
    clause_steps.set(learnt.offset, last_step());
}

void ProofStream::derive_unit(Literal const lit) {
    if (is_active()) { derive(std::span{&lit, 1}); }
}

void ProofStream::derive_simplified(clauses::ClauseRef const simplified, std::span<Literal const> const given) {
    if (not is_active()) { return; }
    auto const & clause = context.get_clause(simplified);
    if (clause.size() < given.size() or clause.is_empty()) {
        antecedents.push_back(last_step());
        for (Literal const l : given) {
            if (not std::ranges::contains(clause, l)) { units.push_back(unit_steps.get((~l).index())); }
        }
        derive(clause);
    }
    clause_steps.set(simplified.offset, last_step());
}

void ProofStream::on_delete(clauses::ClauseRef const ref) {
    for (auto * const listener : listeners) {
        listener->notify_deleted(clause_steps.get(ref.offset), context.get_clause(ref));
    }
}

step_t ProofStream::new_step(std::span<Literal const> const clause) {
    step_t const step = next_step++;
    if (clause.size() == 1) { unit_steps.set(clause[0].index(), step); }
    return step;
}

void ProofStream::resolve_with(step_t const step, std::span<Literal const> const clause) {
    antecedents.push_back(step);
    for (Literal const l : clause) {
        bool const is_false_at_level_0 = context.decision_level(l.var()) == 0 and context.is_true(~l);
        if (is_false_at_level_0) { units.push_back(unit_steps.get((~l).index())); }
    }
}

void ProofStream::derive(std::span<Literal const> const clause) {
    std::ranges::sort(units);
    auto const repeated = std::ranges::unique(units);
    antecedents.insert(antecedents.end(), units.begin(), repeated.begin());
    step_t const step = new_step(clause);
    for (auto * const listener : listeners) { listener->notify_derived(step, clause, antecedents); }
    antecedents.clear();
    units.clear();
}

} // namespace samet::sat::internal
