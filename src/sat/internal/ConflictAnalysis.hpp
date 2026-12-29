#ifndef CONFLICTANALYSIS_HPP
#define CONFLICTANALYSIS_HPP

#include "ClauseAllocator.hpp"
#include "ClauseMinimizer.hpp"

#include <sat/Types.hpp>

#include <span>
#include <vector>

namespace samet::sat::internal {

class Context;
class ProofStream;

struct ConflictAnalysisResult {
    dec_lev_t backtrack_level = 0u;
    Clause learnt_clause;
};

struct Conflict {
    clauses::ClauseRef conflict_clause;
};

class ConflictAnalysis {
public:
    ConflictAnalysis(Context const & context, ProofStream & proof)
        : context(context), proof(proof), minimizer(context, proof) {}
    ConflictAnalysisResult analyze_conflict(Conflict);
    void new_var();
    /// The variables above level 0 of the conflict and of the reasons resolved in the last analysis
    [[nodiscard]] std::span<Variable const> analyzed_variables() const { return analyzed; }
private:
    void process_literal(Literal l);
    dec_lev_t compute_backtrack_level();

    enum struct Flag : char { NOT_SEEN, SEEN };

    Context const & context;
    ProofStream & proof;
    std::vector<Flag> var_flags;
    std::size_t current_level_count = 0;
    std::vector<Literal> learnt_clause;
    std::vector<Variable> analyzed;
    ClauseMinimizer minimizer;
};
}

#endif //CONFLICTANALYSIS_HPP
