#ifndef SAMET_SMT_PROOF_ALETHE_ARITHMETIC_HPP
#define SAMET_SMT_PROOF_ALETHE_ARITHMETIC_HPP

#include <frontend/smt/OriginalTerms.hpp>
#include <frontend/smt/proof/alethe/Printing.hpp>
#include <numbers/Rationals.hpp>
#include <terms/TermManager.hpp>

#include <string>
#include <vector>

namespace samet::frontend::smt::proof::alethe {

/// How to write an equality and its sides
struct Equality {
    std::string text;
    std::string lhs;
    std::string rhs;
};

/// The negation of an atom that implies an equality, or one direction of it
struct NegatedAtom {
    std::string literal;
    Rational ratio; // The factor q such that lhs - rhs of the equality is q * (lhs - rhs) of the atom
    bool is_inequality = false;
};

/// Steps that use the rule la_generic, which checks that a linear combination of atoms is a contradiction
class Arithmetic {
public:
    Arithmetic(TermWriter const & term_writer, terms::TermManager const & tm, OriginalTerms const & original_terms)
        : term_writer(term_writer), tm(tm), original_terms(original_terms) {}

    /// The steps for a clause that consists of the equality and the negations of atoms that imply it: another equality,
    /// two inequalities, or nothing if the equality is always true
    [[nodiscard]] std::string equality_steps(std::string const & name, Equality const &,
                                             std::vector<NegatedAtom> const &) const;

    /// The term is an equality in its normal form
    [[nodiscard]] Equality to_equality(terms::term_t equality) const;

    /// The factor q such that lhs - rhs of the first atom is q * (lhs - rhs) of the second one. Both may be negated.
    [[nodiscard]] Rational ratio(terms::term_t atom, terms::term_t other) const;

    /// The coefficient of the variable in lhs - rhs of the atom
    [[nodiscard]] Rational coefficient(terms::term_t atom, terms::term_t variable) const;

    /// The constant in rhs - lhs of an atom as written
    [[nodiscard]] Rational constant(terms::term_t atom) const;
private:
    TermWriter const & term_writer;
    terms::TermManager const & tm;
    OriginalTerms const & original_terms;
};

} // namespace samet::frontend::smt::proof::alethe

#endif // SAMET_SMT_PROOF_ALETHE_ARITHMETIC_HPP
