#ifndef SAMET_SMT_PROOF_ALETHE_PRINTING_HPP
#define SAMET_SMT_PROOF_ALETHE_PRINTING_HPP

#include <frontend/smt/OriginalTerms.hpp>
#include <frontend/smt/SemanticContext.hpp>
#include <numbers/Rationals.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermVisitor.hpp>

#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace samet::frontend::smt::proof::alethe {

/// The texts of the elements, separated by spaces
std::string join(auto const & elements, auto const & to_text) {
    std::string result;
    for (auto const & element : elements) {
        if (not result.empty()) { result += ' '; }
        result += to_text(element);
    }
    return result;
}

/// Alethe has its own notation for numbers, such as 2.0 and -3/2
std::string to_alethe(Rational const &);

/// The text of a step; the text of the rule includes its premises and arguments
std::string step_text(std::string_view name, std::string_view literals, std::string_view rule);

/// Defines a name for each visited composite term
class TermPrinterConfig : public terms::DefaultVisitorConfig {
public:
    TermPrinterConfig(std::ostream &, terms::TermManager const &, FunctionTable const &, OriginalTerms const &);

    void visit(terms::term_t) override;

    /// How to write visited terms in a step
    [[nodiscard]] std::string text(terms::term_t) const;
    [[nodiscard]] std::string text(std::span<terms::term_t const>) const;
private:
    std::ostream & output;
    terms::TermManager const & tm;
    std::unordered_map<terms::term_t, std::string> symbols; // How to write declared functions and operators
};

using TermPrinter = terms::Visitor<TermPrinterConfig>;

/// Writes the definitions of the terms in a proof
class TermWriter {
public:
    TermWriter(std::ostream &, terms::TermManager const &, FunctionTable const &, OriginalTerms const &);
    TermWriter(TermWriter const &) = delete;

    /// Gives each composite subterm a name with define-fun, unless it already has one
    void define(terms::term_t const term) { term_printer.visit(term); }
    void define(std::span<terms::term_t const> const terms) { term_printer.visit(terms); }

    /// How to write a term after define, such as @7, (not @7), |x| or 3/2
    [[nodiscard]] std::string text(terms::term_t const term) const { return config.text(term); }
    [[nodiscard]] std::string text(std::span<terms::term_t const> const terms) const { return config.text(terms); }
private:
    TermPrinterConfig config;
    TermPrinter term_printer;
};

} // namespace samet::frontend::smt::proof::alethe

#endif // SAMET_SMT_PROOF_ALETHE_PRINTING_HPP
