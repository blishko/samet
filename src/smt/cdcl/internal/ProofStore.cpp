#include "ProofStore.hpp"

#include <utils/Macros.hpp>

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <utility>

namespace samet::smt::cdcl::internal {

void ProofStore::add_input_clause(std::span<sat::Literal const> const clause, Proof::ClauseOrigin origin) {
    unreported.push_back({.clause = {clause.begin(), clause.end()}, .origin = std::move(origin)});
}

void ProofStore::notify_input(sat::step_t const step, std::span<sat::Literal const> const clause) {
    add_reported_input(step, clause);
}

void ProofStore::notify_lemma(sat::step_t const step, std::span<sat::Literal const> const clause) {
    add_reported_input(step, clause);
}

void ProofStore::add_reported_input(sat::step_t const step, std::span<sat::Literal const> const clause) {
    VERIFY(step == steps.size());
    VERIFY(not unreported.empty() and std::ranges::equal(unreported.front().clause, clause));
    steps.push_back(std::move(unreported.front()));
    unreported.pop_front();
}

void ProofStore::notify_derived(sat::step_t const step, std::span<sat::Literal const> const clause,
                                std::span<sat::step_t const> const antecedents) {
    VERIFY(step == steps.size());
    VERIFY(not antecedents.empty());
    steps.push_back(ResolutionStep{
        .clause = {clause.begin(), clause.end()},
        .antecedents = {antecedents.begin(), antecedents.end()},
    });
}

std::optional<Proof> ProofStore::get_proof(std::function<terms::term_t(sat::Literal)> const & to_term) const {
    if (steps.empty()) { return std::nullopt; }
    auto const * const last = std::get_if<ResolutionStep>(&steps.back());
    if (not last or not last->clause.empty()) { return std::nullopt; }

    std::size_t empty_clause = steps.size() - 1;
    if (last->antecedents.size() == 1) { // The step only repeats an empty input clause
        empty_clause = last->antecedents[0];
        auto const * const input = std::get_if<InputClause>(&steps[empty_clause]);
        VERIFY(input and input->clause.empty());
    }
    std::vector<bool> needed(steps.size());
    needed[empty_clause] = true;
    for (std::size_t i = steps.size(); i-- > 0;) {
        auto const * const resolution = std::get_if<ResolutionStep>(&steps[i]);
        if (not needed[i] or not resolution) { continue; }
        for (sat::step_t const antecedent : resolution->antecedents) { needed[antecedent] = true; }
    }

    auto const to_terms = [&](std::vector<sat::Literal> const & clause) {
        return clause | std::views::transform(to_term) | std::ranges::to<std::vector>();
    };
    Proof proof;
    std::vector<std::size_t> new_indices(steps.size()); // Of the needed steps
    auto const to_new_index = [&](sat::step_t const step) { return new_indices[step]; };
    for (std::size_t i = 0; i < steps.size(); ++i) {
        if (not needed[i]) { continue; }
        new_indices[i] = proof.steps.size();
        if (auto const * const input = std::get_if<InputClause>(&steps[i])) {
            proof.steps.push_back(Proof::InputClause{.clause = to_terms(input->clause), .origin = input->origin});
        } else {
            auto const & [clause, antecedents] = std::get<ResolutionStep>(steps[i]);
            proof.steps.push_back(Proof::ResolutionStep{
                .clause = to_terms(clause),
                .antecedents = antecedents | std::views::transform(to_new_index) | std::ranges::to<std::vector>(),
            });
        }
    }
    return proof;
}

} // namespace samet::smt::cdcl::internal
