#ifndef CLAUSEMINIMIZER_HPP
#define CLAUSEMINIMIZER_HPP

#include <sat/Types.hpp>
#include <utils/GenerationSet.hpp>

#include <vector>

namespace samet::sat::internal {

class Context;

/// Removes redundant literals from learnt clauses: those whose value follows from the values of the other literals
class ClauseMinimizer {
public:
    explicit ClauseMinimizer(Context const & context) : context(context) {}
    /// Precondition: all literals are false. Keeps the first literal.
    void minimize(std::vector<Literal> & clause);

private:
    /// Whether the reason of v is a clause whose other literals follow from the values of the literals of the clause
    bool has_implied_reason(Variable v, unsigned depth = 0);

    static constexpr unsigned max_depth = 1000; // Prevents a stack overflow

    Context const & context;
    utils::GenerationSet implied{0}; // The variables of the clause, and others whose value is known to follow from them
};

} // namespace samet::sat::internal

#endif // CLAUSEMINIMIZER_HPP
