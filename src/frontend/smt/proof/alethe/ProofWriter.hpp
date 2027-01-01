#ifndef SAMET_SMT_PROOF_ALETHE_PROOFWRITER_HPP
#define SAMET_SMT_PROOF_ALETHE_PROOFWRITER_HPP

#include <frontend/smt/OriginalTerms.hpp>
#include <frontend/smt/SemanticContext.hpp>
#include <smt/Proof.hpp>
#include <terms/TermManager.hpp>

#include <iosfwd>

namespace samet::frontend::smt::proof::alethe {

/// Writes the proof in the Alethe format. Some steps to normal forms are holes, see write_normal_forms.
/// The functions are those declared in the input; their names must not start with '@'.
/// The original terms must include all assertions, in the order in which the solver got their normal forms.
void write_proof(std::ostream &, terms::TermManager const &, FunctionTable const &, OriginalTerms const &,
                 samet::smt::Proof const &);

} // namespace samet::frontend::smt::proof::alethe

#endif // SAMET_SMT_PROOF_ALETHE_PROOFWRITER_HPP
