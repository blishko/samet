#ifndef SAMET_SMT_ALETHEWRITER_HPP
#define SAMET_SMT_ALETHEWRITER_HPP

#include <frontend/smt/SemanticContext.hpp>
#include <smt/Proof.hpp>
#include <terms/TermManager.hpp>

#include <iosfwd>

namespace samet::frontend::smt {

/// Writes the proof in the Alethe format, with holes for the assertions.
/// The functions are those declared in the input; their names must not start with '@'.
void write_alethe(std::ostream &, terms::TermManager const &, FunctionTable const &, samet::smt::Proof const &);

} // namespace samet::frontend::smt

#endif // SAMET_SMT_ALETHEWRITER_HPP
