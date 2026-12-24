#include "ClauseMinimizer.hpp"

#include "Context.hpp"

#include <algorithm>
#include <ranges>

namespace samet::sat::internal {

void ClauseMinimizer::minimize(std::vector<Literal> & clause) {
    implied.ensure_domain_size(context.var_count());
    implied.clear();
    for (Literal const l : clause) { implied.insert(l.var().index); }
    auto const redundant = std::ranges::remove_if(clause | std::views::drop(1), [this](Literal const l) {
        return has_implied_reason(l.var());
    });
    clause.erase(redundant.begin(), redundant.end());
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
