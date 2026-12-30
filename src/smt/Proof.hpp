#ifndef SAMET_PROOF_HPP
#define SAMET_PROOF_HPP

#include <numbers/Rationals.hpp>
#include <terms/TermTypes.hpp>

#include <cstddef>
#include <variant>
#include <vector>

namespace samet::smt {

/// A refutation of the given formulas: resolution derives the empty clause, which is the last step
struct Proof {
    /// The clause is the given formula with this index
    struct Assertion {
        std::size_t index;
    };
    /// The clause is true by the meaning of this term: an OR, an arithmetic ite, an equality, or the constant true
    struct Definition {
        terms::term_t term; // Never negated
    };
    /// The negations of the literals are inequalities; multiplied by the coefficients, they add up to a contradiction
    struct Farkas {
        std::vector<Rational> coefficients; // One for each literal, all positive
    };
    using ClauseOrigin = std::variant<Assertion, Definition, Farkas>;

    /// A clause that resolution starts from
    struct InputClause {
        std::vector<terms::term_t> clause;
        ClauseOrigin origin;
    };
    /// Resolving the first antecedent with the others, in this order, gives the clause; each resolution has one pivot
    struct ResolutionStep {
        std::vector<terms::term_t> clause;
        std::vector<std::size_t> antecedents; // Indices of earlier steps
    };
    using Step = std::variant<InputClause, ResolutionStep>;

    std::vector<Step> steps;
};

} // namespace samet::smt

#endif // SAMET_PROOF_HPP
