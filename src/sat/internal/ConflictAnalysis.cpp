#include "ConflictAnalysis.hpp"

#include "Context.hpp"

#include <utils/Macros.hpp>

#include <algorithm>
#include <cassert>
#include <ranges>
#include <utility>

namespace samet::sat::internal {
ConflictAnalysisResult ConflictAnalysis::analyze_conflict(Conflict conflict) {
    VERIFY(learnt_clause.empty() and current_level_count == 0);
    analyzed.clear();
    assert(std::all_of(var_flags.begin(), var_flags.end(), [](auto flag) { return flag == Flag::NOT_SEEN; }));
    for (Literal literal : context.get_clause(conflict.conflict_clause)) {
        process_literal(literal);
    }
    auto const & current_trail = context.current_trail();
    for (auto lit : std::ranges::reverse_view(current_trail)) {
        auto & flag = var_flags[lit.var().index];
        if (flag == Flag::SEEN) {
            flag = Flag::NOT_SEEN;
            VERIFY(current_level_count > 0);
            current_level_count--;
            VERIFY(context.decision_level(lit.var()) == context.current_decision_level());
            if (current_level_count == 0) {
                // This was the last literal from current level
                // We put the negation of the trail's literal in the first position
                auto last_index = learnt_clause.size();
                learnt_clause.push_back(~lit);
                std::swap(learnt_clause[0], learnt_clause[last_index]);
                break;
            } else {
                // Resolution with the reason for this literal
                auto const process_reason = [&](Clause const & reason_clause) {
                    for (Literal const reason_lit : reason_clause) {
                        if (reason_lit != lit) { process_literal(reason_lit); }
                    }
                };
                auto const reason = context.reason(lit.var());
                if (reason.general_clause()) {
                    process_reason(context.get_clause(reason.general_clause_reason()));
                } else {
                    VERIFY(reason.external());
                    process_reason(context.external_reason(lit));
                }
            }
        }
        // else: skip this literal
    }
    // Remove each literal whose reason is a clause with all other literals in the learnt clause or false at level 0.
    // The first literal stays: its own variable is no longer SEEN.
    std::erase_if(learnt_clause, [&](Literal const l) {
        auto const reason = context.reason(l.var());
        return reason.general_clause() and
            std::ranges::all_of(context.get_clause(reason.general_clause_reason()), [&](Literal const r) {
                return context.decision_level(r.var()) == 0 or var_flags[r.var().index] == Flag::SEEN;
            });
    });
    for (Variable const v : analyzed) { var_flags[v.index] = Flag::NOT_SEEN; }
    assert(std::ranges::all_of(var_flags, [](Flag const flag) { return flag == Flag::NOT_SEEN; }));
    dec_lev_t level = compute_backtrack_level();
    return {level, Clause(std::exchange(learnt_clause, {}))};
}

void ConflictAnalysis::process_literal(Literal literal) {
    dec_lev_t current_decision_level = context.current_decision_level();
    dec_lev_t lit_level = context.decision_level(literal.var());
    if (lit_level > 0 && var_flags[literal.var().index] == Flag::NOT_SEEN) {
        if (lit_level == current_decision_level) {
            current_level_count += 1;
        } else {
            VERIFY(lit_level < current_decision_level);
            learnt_clause.push_back(literal);
        }
        var_flags[literal.var().index] = Flag::SEEN;
        analyzed.push_back(literal.var());
    }
}

dec_lev_t ConflictAnalysis::compute_backtrack_level() {
    if (learnt_clause.size() <= 1u) {
        return 0;
    }
    // The literal from current decision level is at position 0
    assert(context.current_decision_level() == context.decision_level(learnt_clause[0].var()));
    std::size_t index = 1;
    dec_lev_t backtrack_to = context.decision_level(learnt_clause[1].var());
    for (auto it = learnt_clause.begin() + 2; it != learnt_clause.end(); ++it) {
        Literal lit = *it;
        dec_lev_t lit_level = context.decision_level(lit.var());
        if (lit_level > backtrack_to) {
            backtrack_to = lit_level;
            index = it - learnt_clause.begin();
        }
    }
    std::swap(learnt_clause[1], learnt_clause[index]);
    return backtrack_to;
}

void ConflictAnalysis::new_var() {
    var_flags.emplace_back();
}



}