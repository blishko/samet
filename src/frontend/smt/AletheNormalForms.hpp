#ifndef SAMET_SMT_ALETHENORMALFORMS_HPP
#define SAMET_SMT_ALETHENORMALFORMS_HPP

#include <frontend/smt/AlethePrinting.hpp>
#include <frontend/smt/OriginalTerms.hpp>
#include <terms/TermManager.hpp>

#include <iosfwd>
#include <span>
#include <string>

namespace samet::frontend::smt {

// Here, a formula is a term as written or its negation. It has no applications of not at the top.

/// Writes a step (cl (not o) n) for each formula o, where n is its normal form, and before it the steps it needs.
/// If n is false, the step is (cl (not o)). Otherwise, n may be repeated or have a double negation, which resolution
/// removes.
/// Steps for distinct, chains such as (=> a b c), and atoms that la_generic cannot read, such as those with (/ x 2.0),
/// are holes. The formulas must already be defined.
void write_normal_forms(std::ostream &, AletheTermWriter &, terms::TermManager const &, OriginalTerms const &,
                        std::span<terms::term_t const> formulas);

/// The name of the step for this formula
std::string normal_form_step(terms::term_t formula);

} // namespace samet::frontend::smt

#endif // SAMET_SMT_ALETHENORMALFORMS_HPP
