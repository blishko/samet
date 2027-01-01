#include <frontend/smt/Printing.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <format>

namespace samet::frontend::smt {

std::string to_smtlib(terms::type_t const type) {
    if (type == terms::type_t::bool_type()) {
        return "Bool";
    } else if (type == terms::type_t::real_type()) {
        return "Real";
    } else {
        TODO;
    }
}

// SMT-LIB has no literals for negative numbers and fractions
std::string to_smtlib(Rational const & value) {
    auto const magnitude = std::format("{}.0", abs(value.num()).pp());
    auto const numerator = is_negative(value) ? std::format("(- {})", magnitude) : magnitude;
    return value.den().is_one() ? numerator : std::format("(/ {} {}.0)", numerator, value.den().pp());
}

std::string_view to_smtlib(terms::Kind const kind) {
    using terms::Kind;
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

std::string to_smtlib(terms::TermManager const & term_manager, terms::term_t const constant) {
    if (constant == term_manager.get_true_term()) { return "true"; }
    if (constant == term_manager.get_false_term()) { return "false"; }
    VERIFY(term_manager.is_arithmetic_constant(constant));
    return to_smtlib(term_manager.arithmetic_constant_value(constant));
}

} // namespace samet::frontend::smt
