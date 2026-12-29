#ifndef CLAUSEMINIMIZER_HPP
#define CLAUSEMINIMIZER_HPP

#include <sat/Types.hpp>
#include <utils/GenerationSet.hpp>

#include <span>
#include <vector>

namespace samet::sat::internal {

class Context;
class ProofStream;

/// Removes redundant literals from learnt clauses: those whose value follows from the values of the other literals
class ClauseMinimizer {
public:
    ClauseMinimizer(Context const & context, ProofStream & proof) : context(context), proof(proof) {}
    /// Precondition: all literals are false. Keeps the first literal.
    void minimize(std::vector<Literal> & clause);

private:
    /// Whether the reason of v is a clause whose other literals follow from the values of the literals of the clause
    bool has_implied_reason(Variable v, unsigned depth = 0);
    /// Tells the proof how to resolve away the redundant literals of a clause
    void resolve_away(std::span<Literal const> redundant, std::span<Literal const> rest);

    static constexpr unsigned max_depth = 1000; // Prevents a stack overflow

    Context const & context;
    ProofStream & proof;
    utils::GenerationSet implied{0}; // The variables of the clause, and others whose value is known to follow from them
    // Used by resolve_away
    utils::GenerationSet kept{0};       // The variables of the rest
    utils::GenerationSet to_resolve{0}; // The redundant variables, and others that their reasons depend on
};

} // namespace samet::sat::internal

#endif // CLAUSEMINIMIZER_HPP
