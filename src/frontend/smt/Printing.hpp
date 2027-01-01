#ifndef SAMET_SMT_PRINTING_HPP
#define SAMET_SMT_PRINTING_HPP

#include <numbers/Rationals.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <string>
#include <string_view>

namespace samet::frontend::smt {

[[nodiscard]] std::string to_smtlib(terms::type_t);

[[nodiscard]] std::string to_smtlib(Rational const &);

/// The operator of the composite terms of this kind that TermManager creates
[[nodiscard]] std::string_view to_smtlib(terms::Kind);

/// Precondition: the term is true, false or a number
[[nodiscard]] std::string to_smtlib(terms::TermManager const &, terms::term_t constant);

} // namespace samet::frontend::smt

#endif // SAMET_SMT_PRINTING_HPP
