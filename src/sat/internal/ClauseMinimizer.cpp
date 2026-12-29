#include "ClauseMinimizer.hpp"

#include "Context.hpp"
#include "ProofStream.hpp"

#include <algorithm>
#include <ranges>

namespace samet::sat::internal {

void ClauseMinimizer::minimize(std::vector<Literal> & clause) {
    implied.ensure_domain_size(context.var_count());
    implied.clear();
    for (Literal const l : clause) { implied.insert(l.var().index); }
    auto const redundant = std::ranges::stable_partition(clause | std::views::drop(1), [this](Literal const l) {
        return not has_implied_reason(l.var());
    });
    if (proof.is_active() and not redundant.empty()) { resolve_away(redundant, {clause.begin(), redundant.begin()}); }
    clause.erase(redundant.begin(), redundant.end());
}

void ClauseMinimizer::resolve_away(std::span<Literal const> const redundant, std::span<Literal const> const rest) {
    kept.ensure_domain_size(context.var_count());
    kept.clear();
    for (Literal const l : rest) { kept.insert(l.var().index); }
    to_resolve.ensure_domain_size(context.var_count());
    to_resolve.clear();
    for (Literal const l : redundant) { to_resolve.insert(l.var().index); }
    // The reason of a literal depends only on literals before it on the trail, so the latest must be resolved away first
    for (Literal const lit : context.current_trail() | std::views::reverse) {
        if (context.decision_level(lit.var()) == 0) { break; }
        if (not to_resolve.contains(lit.var().index)) { continue; }
        auto const reason = context.reason(lit.var()).general_clause_reason();
        proof.resolve_with(reason);
        for (Literal const l : context.get_clause(reason)) {
            if (not kept.contains(l.var().index)) { to_resolve.insert(l.var().index); }
        }
    }
}

bool ClauseMinimizer::has_implied_reason(Variable const v, unsigned const depth) {
    auto const reason = context.reason(v);
    // Decisions have no reason, and the reasons from the external propagator are not stored
    if (not reason.general_clause() or depth == max_depth) { return false; }
    bool const res = std::ranges::all_of(context.get_clause(reason.general_clause_reason()), [&](Literal const l) {
        Variable const u = l.var();
        return u == v or context.decision_level(u) == 0 or implied.contains(u.index) or
               has_implied_reason(u, depth + 1);
    });
    if (res) { implied.insert(v.index); }
    return res;
}

} // namespace samet::sat::internal
