#ifndef SAMET_SMT_ALETHEARITHMETIC_HPP
#define SAMET_SMT_ALETHEARITHMETIC_HPP

#include <frontend/smt/AlethePrinting.hpp>
#include <frontend/smt/OriginalTerms.hpp>
#include <numbers/Rationals.hpp>
#include <terms/TermManager.hpp>

#include <span>
#include <string>

namespace samet::frontend::smt {

/// Steps that use the rule la_generic, which checks that a linear combination of atoms is a contradiction
class AletheArithmetic {
public:
    AletheArithmetic(AletheTermWriter const & term_writer, terms::TermManager const & tm,
                     OriginalTerms const & original_terms)
        : term_writer(term_writer), tm(tm), original_terms(original_terms) {}

    /// The steps for (cl (not o) n), where n is the normal form of o, which is an atom that la_generic can read, or its
    /// negation
    [[nodiscard]] std::string normal_form_steps(std::string const & name, terms::term_t formula) const;

    /// The steps for a clause that consists of the equality and the negations of atoms that imply it: another equality,
    /// two inequalities, or nothing if the equality is always true
    [[nodiscard]] std::string equality_steps(std::string const & name, std::span<terms::term_t const> clause,
                                             terms::term_t equality) const;

    /// The factor q such that lhs - rhs of the first atom is q * (lhs - rhs) of the second one
    [[nodiscard]] Rational ratio(terms::term_t atom, terms::term_t other) const;

    /// The coefficient of the variable in lhs - rhs of the atom
    [[nodiscard]] Rational coefficient(terms::term_t atom, terms::term_t variable) const;
private:
    AletheTermWriter const & term_writer;
    terms::TermManager const & tm;
    OriginalTerms const & original_terms;
};

} // namespace samet::frontend::smt

#endif // SAMET_SMT_ALETHEARITHMETIC_HPP
