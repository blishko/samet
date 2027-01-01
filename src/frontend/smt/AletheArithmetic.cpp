#include <frontend/smt/AletheArithmetic.hpp>

#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <cstddef>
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

std::string AletheArithmetic::normal_form_steps(std::string const & name, term_t const formula) const {
    term_t const original = positive_term(formula);
    term_t const positive = original_terms.normal_form(original);
    term_t const normal_form = is_negated(formula) ? opposite_term(positive) : positive;
    VERIFY(normal_form != tm.get_true_term());
    std::vector<term_t> clause{opposite_term(formula)};
    if (normal_form != tm.get_false_term()) { clause.push_back(normal_form); }

    bool const is_equality = term_writer.text(tm.get_fnc_symbol(original)) == "=";
    term_t const derived_atom = is_negated(formula) ? original : normal_form;
    // la_generic cannot derive an equality
    if (is_equality and derived_atom != tm.get_false_term()) { return equality_steps(name, clause, derived_atom); }

    auto const constant_of_side = [&](std::size_t const i) {
        return constant_of(tm, original_terms.normal_form(tm.get_args(original)[i]));
    };
    // An equality that is false is 0 = d, and the rule needs a factor that makes the right-hand side positive
    auto const factor = is_equality ? constant_of_side(1) - constant_of_side(0) : Rational{1};
    VERIFY(not is_zero(factor));
    auto factors = to_alethe(factor);
    if (normal_form != tm.get_false_term()) { factors += ' ' + to_alethe(abs(ratio(original, positive))); }
    return alethe_step(name, term_writer.text(clause), std::format("la_generic :args ({})", factors));
}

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
