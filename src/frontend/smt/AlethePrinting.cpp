#include <frontend/smt/AlethePrinting.hpp>

#include <frontend/smt/Printing.hpp>
#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <format>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

namespace samet::frontend::smt {

using namespace samet::terms;

namespace {
std::string_view operator_of(Kind const kind) {
    switch (kind) {
        case Kind::OR_TERM:
            return "or";
        case Kind::ITE_TERM:
            return "ite";
        case Kind::ARITH_PRODUCT:
            return "*";
        case Kind::ARITH_POLY:
            return "+";
        case Kind::ARITH_GE_ATOM:
            return ">=";
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM:
            return "=";
        default:
            SHOULD_BE_UNREACHABLE;
    }
}
} // namespace

std::string to_alethe(Rational const & value) {
    return value.den().is_one() ? std::format("{}.0", value.num().pp())
                                : std::format("{}/{}", value.num().pp(), value.den().pp());
}

TermPrinterConfig::TermPrinterConfig(std::ostream & output, TermManager const & tm, FunctionTable const & functions,
                                     OriginalTerms const & original_terms)
    : output(output), tm(tm) {
    for (auto const & [name, function] : functions) {
        VERIFY(not name.starts_with('@')); // As the names of the terms
        symbols.emplace(function.symbol_term, std::format("|{}|", name));
    }
    for (auto const & [name, symbol] : original_terms.operator_symbols()) { symbols.emplace(symbol, name); }
}

void TermPrinterConfig::visit(term_t const term) {
    auto const args = tm.get_args(term);
    if (args.empty()) { return; }
    auto const kind = tm.get_kind(term);
    std::string_view const op =
        kind == Kind::APP_TERM ? std::string_view{symbols.at(tm.get_fnc_symbol(term))} : operator_of(kind);
    auto definition = std::format("{} {}", op, text(args));
    if (kind == Kind::ARITH_GE_ATOM or kind == Kind::ARITH_EQ_ATOM) { definition += ' ' + to_alethe(Rational{0}); }
    output << std::format("(define-fun {} () {} ({}))\n", text(positive_term(term)), to_smtlib(tm.get_type(term)),
                          definition);
}

std::string TermPrinterConfig::text(term_t const term) const {
    if (is_negated(term)) { return std::format("(not {})", text(opposite_term(term))); }
    switch (tm.get_kind(term)) {
        case Kind::CONSTANT_TERM:
            return to_smtlib(tm, term);
        case Kind::ARITH_CONSTANT:
            return to_alethe(tm.arithmetic_constant_value(term));
        case Kind::UNINTERPRETED_TERM:
            return symbols.at(term);
        case Kind::APP_TERM:
            if (tm.get_args(term).empty()) { return symbols.at(tm.get_fnc_symbol(term)); }
            [[fallthrough]];
        default:
            return std::format("@{}", index_of(term));
    }
}

std::string TermPrinterConfig::text(std::span<term_t const> const terms) const {
    return join(terms, [this](term_t const term) { return text(term); });
}

AletheTermWriter::AletheTermWriter(std::ostream & output, TermManager const & tm, FunctionTable const & functions,
                                   OriginalTerms const & original_terms)
    : config(output, tm, functions, original_terms), term_printer(tm, config) {}

} // namespace samet::frontend::smt
