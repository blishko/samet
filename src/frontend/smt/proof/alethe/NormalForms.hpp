#ifndef SAMET_SMT_PROOF_ALETHE_NORMALFORMS_HPP
#define SAMET_SMT_PROOF_ALETHE_NORMALFORMS_HPP

#include <frontend/smt/OriginalTerms.hpp>
#include <frontend/smt/proof/alethe/Printing.hpp>
#include <terms/TermManager.hpp>

#include <iosfwd>
#include <span>
#include <string>

namespace samet::frontend::smt::proof::alethe {

// Here, a formula is a term as written or its negation. It has no applications of not at the top.

/// Writes a step (cl (not o) n) for each formula o, where n is its normal form, and before it the steps it needs.
/// If n is false, the step is (cl (not o)). Otherwise, n may be repeated or have a double negation, which resolution
/// removes.
/// Steps for distinct, chains such as (=> a b c), and real terms that la_generic cannot read, such as (/ x 2.0), are
/// holes. The formulas must already be defined.
void write_normal_forms(std::ostream &, TermWriter &, terms::TermManager const &, OriginalTerms const &,
                        std::span<terms::term_t const> formulas);

/// The name of the step for this formula or real term
std::string normal_form_step(terms::term_t);

} // namespace samet::frontend::smt::proof::alethe

#endif // SAMET_SMT_PROOF_ALETHE_NORMALFORMS_HPP
