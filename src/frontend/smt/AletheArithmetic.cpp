#include <frontend/smt/AletheArithmetic.hpp>

#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <format>
#include <span>
#include <string>

namespace samet::frontend::smt {

using namespace samet::terms;

namespace {
std::span<term_t const> monomials_of(TermManager const & tm, term_t const & term) {
    return tm.is_arithmetic_polynomial(term) ? tm.get_args(term) : std::span{&term, 1};
}

term_t variable_of(TermManager const & tm, term_t const monomial) {
    return tm.is_arithmetic_product(monomial) ? tm.var_of_product(monomial) : monomial;
}
} // namespace

std::string AletheArithmetic::equality_steps(std::string const & name, std::span<term_t const> const clause,
                                             term_t const equality) const {
    auto const args = tm.get_args(equality);
    auto const lhs = term_writer.text(args[0]);
    auto const rhs = args.size() == 2 ? term_writer.text(args[1]) : to_alethe(Rational{0});
    auto const leq = std::format("(<= {} {})", lhs, rhs);
    auto const geq = std::format("(<= {} {})", rhs, lhs);
    auto const split = std::format("{} (not {}) (not {})", term_writer.text(equality), leq, geq);

    auto steps = alethe_step(name + ".1", std::format("(or {})", split), "la_disequality");
    steps += alethe_step(name + ".2", split, std::format("or :premises ({}.1)", name));
    for (bool const is_leq : {true, false}) {
        std::string literals;
        std::string factors;
        for (term_t const literal : clause) {
            if (literal == equality) { continue; }
            VERIFY(is_negated(literal));
            term_t const atom = opposite_term(literal);
            auto const factor = is_leq ? -ratio(equality, atom) : ratio(equality, atom);
            bool const is_inequality = tm.get_kind(atom) == Kind::ARITH_GE_ATOM;
            if (is_inequality and is_negative(factor)) { continue; } // It implies the other direction
            literals += term_writer.text(literal) + ' ';
            factors += to_alethe(factor) + ' ';
        }
        steps += alethe_step(name + (is_leq ? ".3" : ".4"), literals + (is_leq ? leq : geq),
                             std::format("la_generic :args ({}1.0)", factors));
    }
    steps += alethe_step(name, term_writer.text(clause), std::format("resolution :premises ({0}.2 {0}.3 {0}.4)", name));
    return steps;
}

Rational AletheArithmetic::ratio(term_t const atom, term_t const other) const {
    term_t const variable = variable_of(tm, monomials_of(tm, tm.get_args(atom)[0]).back());
    return coefficient(atom, variable) / coefficient(other, variable);
}

Rational AletheArithmetic::coefficient(term_t const atom, term_t const variable) const {
    Rational result{0};
    Rational sign{1};
    for (term_t const side : tm.get_args(atom)) {
        for (term_t const monomial : monomials_of(tm, side)) {
            if (variable_of(tm, monomial) != variable) { continue; }
            result += tm.is_arithmetic_product(monomial) ? sign * tm.coeff_of_product(monomial) : sign;
        }
        sign = -sign;
    }
    VERIFY(not is_zero(result));
    return result;
}

} // namespace samet::frontend::smt
