#include <frontend/smt/AletheArithmetic.hpp>

#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <format>
#include <span>
#include <string>
#include <vector>

namespace samet::frontend::smt {

using namespace samet::terms;

namespace {
std::span<term_t const> monomials_of(TermManager const & tm, term_t const & term) {
    return tm.is_arithmetic_polynomial(term) ? tm.get_args(term) : std::span{&term, 1};
}

term_t variable_of(TermManager const & tm, term_t const monomial) {
    return tm.is_arithmetic_product(monomial) ? tm.var_of_product(monomial) : monomial;
}

/// The constant of a sum, which is always its first monomial
Rational constant_of(TermManager const & tm, term_t const term) {
    term_t const first = monomials_of(tm, term).front();
    return tm.is_arithmetic_constant(first) ? tm.arithmetic_constant_value(first) : Rational{0};
}
} // namespace

Equality AletheArithmetic::to_equality(term_t const equality) const {
    bool const has_two_sides = tm.get_kind(equality) == Kind::ARITH_BINARY_EQ_ATOM;
    VERIFY(not is_negated(equality) and (has_two_sides or tm.get_kind(equality) == Kind::ARITH_EQ_ATOM));
    auto const args = tm.get_args(equality);
    return {.text = term_writer.text(equality),
            .lhs = term_writer.text(args[0]),
            .rhs = has_two_sides ? term_writer.text(args[1]) : to_alethe(Rational{0})};
}

std::string AletheArithmetic::equality_steps(std::string const & name, Equality const & equality,
                                             std::vector<NegatedAtom> const & premises) const {
    auto const & [text, lhs, rhs] = equality;
    auto const leq = std::format("(<= {} {})", lhs, rhs);
    auto const geq = std::format("(<= {} {})", rhs, lhs);
    auto const split = std::format("{} (not {}) (not {})", text, leq, geq);

    auto steps = alethe_step(name + ".1", std::format("(or {})", split), "la_disequality");
    steps += alethe_step(name + ".2", split, std::format("or :premises ({}.1)", name));
    for (bool const is_leq : {true, false}) {
        std::string literals;
        std::string factors;
        for (auto const & [literal, ratio, is_inequality] : premises) {
            auto const factor = is_leq ? -ratio : ratio;
            if (is_inequality and is_negative(factor)) { continue; } // It implies the other direction
            literals += literal + ' ';
            factors += to_alethe(factor) + ' ';
        }
        steps += alethe_step(name + (is_leq ? ".3" : ".4"), literals + (is_leq ? leq : geq),
                             std::format("la_generic :args ({}1.0)", factors));
    }
    std::string clause;
    for (NegatedAtom const & premise : premises) { clause += premise.literal + ' '; }
    steps += alethe_step(name, clause + text, std::format("resolution :premises ({0}.2 {0}.3 {0}.4)", name));
    return steps;
}

Rational AletheArithmetic::constant(term_t const atom) const {
    auto const args = tm.get_args(atom);
    return constant_of(tm, original_terms.normal_form(args[1])) - constant_of(tm, original_terms.normal_form(args[0]));
}

Rational AletheArithmetic::ratio(term_t const atom, term_t const other) const {
    term_t const normal_form = original_terms.normal_form(atom);
    term_t const variable = variable_of(tm, monomials_of(tm, tm.get_args(normal_form)[0]).back());
    return coefficient(atom, variable) / coefficient(other, variable);
}

Rational AletheArithmetic::coefficient(term_t const atom, term_t const variable) const {
    Rational result{0};
    Rational sign{1};
    for (term_t const side : tm.get_args(atom)) {
        term_t const normal_form = original_terms.normal_form(side);
        for (term_t const monomial : monomials_of(tm, normal_form)) {
            if (variable_of(tm, monomial) != variable) { continue; }
            result += tm.is_arithmetic_product(monomial) ? sign * tm.coeff_of_product(monomial) : sign;
        }
        sign = -sign;
    }
    VERIFY(not is_zero(result));
    return result;
}

} // namespace samet::frontend::smt
