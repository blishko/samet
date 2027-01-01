#ifndef SAMET_SMT_ALETHEPROOFWRITER_HPP
#define SAMET_SMT_ALETHEPROOFWRITER_HPP

#include <frontend/smt/OriginalTerms.hpp>
#include <frontend/smt/SemanticContext.hpp>
#include <smt/Proof.hpp>
#include <terms/TermManager.hpp>

#include <iosfwd>

namespace samet::frontend::smt {

/// Writes the proof in the Alethe format, with holes for the steps from the assertions to their normal forms.
/// The functions are those declared in the input; their names must not start with '@'.
/// The original terms must include all assertions, in the order in which the solver got their normal forms.
void write_alethe(std::ostream &, terms::TermManager const &, FunctionTable const &, OriginalTerms const &,
                  samet::smt::Proof const &);

} // namespace samet::frontend::smt

#endif // SAMET_SMT_ALETHEPROOFWRITER_HPP
