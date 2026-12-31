#include <frontend/smt/AletheWriter.hpp>

#include <frontend/smt/Printing.hpp>
#include <numbers/Rationals.hpp>
#include <terms/TermTypes.hpp>
#include <terms/TermVisitor.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace samet::frontend::smt {

using namespace samet::terms;
using samet::smt::Proof;

namespace {
/// The texts of the elements, separated by spaces
std::string join(auto const & elements, auto const & to_text) {
    std::string result;
    for (auto const & element : elements) {
        if (not result.empty()) { result += ' '; }
        result += to_text(element);
    }
    return result;
}

/// Alethe has its own notation for the coefficients of la_generic
std::string to_coefficient(Rational const & value) {
    return value.den().is_one() ? std::format("{}.0", value.num().pp())
                                : std::format("{}/{}", value.num().pp(), value.den().pp());
}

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

/// Defines a name for each visited composite term
class TermPrinterConfig : public DefaultVisitorConfig {
public:
    TermPrinterConfig(std::ostream & output, TermManager const & tm, FunctionTable const & functions)
        : output(output), tm(tm) {
        for (auto const & [name, function] : functions) {
            VERIFY(not name.starts_with('@')); // As the names of the terms
            symbols.emplace(function.symbol_term, name);
        }
    }

    void visit(term_t) override;

    /// How to write visited terms in a step
    [[nodiscard]] std::string text(term_t) const;
    [[nodiscard]] std::string text(std::span<term_t const>) const;
private:
    std::ostream & output;
    TermManager const & tm;
    std::unordered_map<term_t, std::string> symbols;
};

void TermPrinterConfig::visit(term_t const term) {
    auto const args = tm.get_args(term);
    if (args.empty()) { return; }
    auto const kind = tm.get_kind(term);
    auto definition = std::format("{} {}", operator_of(kind), text(args));
    if (kind == Kind::ARITH_GE_ATOM or kind == Kind::ARITH_EQ_ATOM) { definition += ' ' + to_smtlib(Rational{0}); }
    output << std::format("(define-fun {} () {} ({}))\n", text(positive_term(term)), to_smtlib(tm.get_type(term)),
                          definition);
}

std::string TermPrinterConfig::text(term_t const term) const {
    if (is_negated(term)) { return std::format("(not {})", text(opposite_term(term))); }
    switch (tm.get_kind(term)) {
        case Kind::CONSTANT_TERM:
        case Kind::ARITH_CONSTANT:
            return to_smtlib(tm, term);
        case Kind::UNINTERPRETED_TERM:
            return std::format("|{}|", symbols.at(term));
        default:
            return std::format("@{}", index_of(term));
    }
}

std::string TermPrinterConfig::text(std::span<term_t const> const terms) const {
    return join(terms, [this](term_t const term) { return text(term); });
}

using TermPrinter = Visitor<TermPrinterConfig>;

class AletheWriter {
public:
    AletheWriter(std::ostream & output, TermManager const & tm, FunctionTable const & functions)
        : output(output), tm(tm), config(output, tm, functions), term_printer(tm, config) {}

    void write(Proof const &);
private:
    using Clause = std::vector<term_t>;

    /// The text of the rule includes its premises and arguments
    void write_step(std::string_view name, std::string_view literals, std::string_view rule);
    void write_input_clause(std::string const & name, Proof::InputClause const &);

    // These write a clause that is true by the meaning of the term
    void write_definition(std::string const & name, Clause const &, term_t);
    void write_or_definition(std::string const & name, Clause const &, term_t or_term);
    void write_equality_definition(std::string const & name, Clause const &, term_t equality_term);
    void write_ite_definition(std::string const & name, Clause const &, term_t ite);

    [[nodiscard]] std::string text(term_t const term) const { return config.text(term); }
    [[nodiscard]] std::string text(std::span<term_t const> const terms) const { return config.text(terms); }

    /// The factor q such that the atom is q * (lhs - rhs) >= 0, for an rhs without the last variable of lhs
    [[nodiscard]] Rational factor_of(term_t atom, term_t lhs) const;

    std::ostream & output;
    TermManager const & tm;
    TermPrinterConfig config;
    TermPrinter term_printer;
};

/// The literal of a binary clause that is not the given one
term_t other_literal(std::vector<term_t> const & clause, term_t const literal) {
    VERIFY(clause.size() == 2 and std::ranges::contains(clause, literal));
    return clause[0] == literal ? clause[1] : clause[0];
}

std::string step_name(std::size_t const index) {
    return std::format("t{}", index);
}

void AletheWriter::write(Proof const & proof) {
    for (std::size_t i = 0; i < proof.steps.size(); ++i) {
        term_printer.visit(std::visit([](auto const & step) { return std::span{step.clause}; }, proof.steps[i]));
        if (auto const * const input = std::get_if<Proof::InputClause>(&proof.steps[i])) {
            write_input_clause(step_name(i), *input);
            continue;
        }
        auto const & [clause, antecedents] = std::get<Proof::ResolutionStep>(proof.steps[i]);
        VERIFY(antecedents.size() >= 2); // Required by Alethe
        write_step(step_name(i), text(clause), std::format("resolution :premises ({})", join(antecedents, step_name)));
    }
}

void AletheWriter::write_step(std::string_view const name, std::string_view const literals,
                              std::string_view const rule) {
    output << std::format("(step {} (cl {}) :rule {})\n", name, literals, rule);
}

void AletheWriter::write_input_clause(std::string const & name, Proof::InputClause const & input) {
    if (std::holds_alternative<Proof::Assertion>(input.origin)) {
        write_step(name, text(input.clause), "hole");
    } else if (auto const * const farkas = std::get_if<Proof::Farkas>(&input.origin)) {
        write_step(name, text(input.clause),
                   std::format("la_generic :args ({})", join(farkas->coefficients, to_coefficient)));
    } else {
        write_definition(name, input.clause, std::get<Proof::Definition>(input.origin).term);
    }
}

void AletheWriter::write_definition(std::string const & name, Clause const & clause, term_t const term) {
    switch (tm.get_kind(term)) {
        case Kind::CONSTANT_TERM:
            VERIFY(term == tm.get_true_term());
            write_step(name, text(clause), "true");
            return;
        case Kind::OR_TERM:
            write_or_definition(name, clause, term);
            return;
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM:
            write_equality_definition(name, clause, term);
            return;
        case Kind::ITE_TERM:
            write_ite_definition(name, clause, term);
            return;
        default:
            SHOULD_BE_UNREACHABLE;
    }
}

void AletheWriter::write_or_definition(std::string const & name, Clause const & clause, term_t const or_term) {
    auto const args = tm.get_args(or_term);
    if (std::ranges::contains(clause, opposite_term(or_term))) {
        write_step(name, std::format("(not {}) {}", text(or_term), text(args)), "or_pos");
        return;
    }
    auto const arg = std::ranges::find(args, opposite_term(other_literal(clause, or_term)));
    VERIFY(arg != args.end());
    // For a negated argument, the rule needs both negations, which resolution removes
    write_step(name, std::format("{} (not {})", text(or_term), text(*arg)),
               std::format("or_neg :args ({})", arg - args.begin()));
}

void AletheWriter::write_equality_definition(std::string const & name, Clause const & clause,
                                             term_t const equality_term) {
    auto const args = tm.get_args(equality_term);
    auto const equality = text(equality_term);
    if (std::ranges::contains(clause, opposite_term(equality_term))) {
        term_t const atom = other_literal(clause, opposite_term(equality_term));
        write_step(name, std::format("(not {}) {}", equality, text(atom)),
                   std::format("la_generic :args ({} 1.0)", to_coefficient(factor_of(atom, args[0]))));
        return;
    }
    auto const lhs = text(args[0]);
    auto const rhs = args.size() == 2 ? text(args[1]) : to_smtlib(Rational{0});
    auto const leq = std::format("(<= {} {})", lhs, rhs);
    auto const geq = std::format("(<= {} {})", rhs, lhs);
    auto const split = std::format("{} (not {}) (not {})", equality, leq, geq);
    write_step(name + ".1", std::format("(or {})", split), "la_disequality");
    write_step(name + ".2", split, std::format("or :premises ({}.1)", name));
    for (term_t const literal : clause) {
        if (literal == equality_term) { continue; }
        auto const factor = factor_of(opposite_term(literal), args[0]);
        bool const is_leq = is_negative(factor);
        write_step(name + (is_leq ? ".3" : ".4"), std::format("{} {}", text(literal), is_leq ? leq : geq),
                   std::format("la_generic :args (1.0 {})", to_coefficient(abs(factor))));
    }
    write_step(name, text(clause), std::format("resolution :premises ({0}.2 {0}.3 {0}.4)", name));
}

void AletheWriter::write_ite_definition(std::string const & name, Clause const & clause, term_t const ite) {
    auto const args = tm.get_args(ite);
    term_t const condition = args[0];
    bool const is_then_branch = std::ranges::contains(clause, opposite_term(condition));
    term_t const condition_literal = is_then_branch ? opposite_term(condition) : condition;
    term_t const atom = other_literal(clause, condition_literal);

    auto const then_equality = std::format("(= {} {})", text(ite), text(args[1]));
    auto const else_equality = std::format("(= {} {})", text(ite), text(args[2]));
    auto const & branch_equality = is_then_branch ? then_equality : else_equality;
    auto const branches = std::format("(ite {} {} {})", text(condition), then_equality, else_equality);
    // The rule ite_intro needs a formula that contains the ite
    auto const formula = std::format("(= {0} {0})", text(ite));
    auto const conjunction = std::format("(and {} {})", formula, branches);

    write_step(name + ".1", std::format("(= {} {})", formula, conjunction), "ite_intro");
    write_step(name + ".2", std::format("(not {}) {}", formula, conjunction),
               std::format("equiv1 :premises ({}.1)", name));
    write_step(name + ".3", formula, "eq_reflexive");
    write_step(name + ".4", std::format("(not {}) {}", conjunction, branches), "and_pos :args (1)");
    write_step(name + ".5", std::format("(not {}) {} {}", branches, text(condition_literal), branch_equality),
               is_then_branch ? "ite_pos2" : "ite_pos1");
    write_step(name + ".6", std::format("(not {}) {}", branch_equality, text(atom)),
               std::format("la_generic :args ({} 1.0)", to_coefficient(factor_of(atom, ite))));
    write_step(name, text(clause), std::format("resolution :premises ({0}.6 {0}.5 {0}.4 {0}.2 {0}.3)", name));
}

Rational AletheWriter::factor_of(term_t const atom, term_t const lhs) const {
    VERIFY(not is_negated(atom) and tm.get_kind(atom) == Kind::ARITH_GE_ATOM);
    auto const variable_of = [&](term_t const monomial) {
        return tm.is_arithmetic_product(monomial) ? tm.var_of_product(monomial) : monomial;
    };
    auto const coefficient_of = [&](term_t const monomial) {
        return tm.is_arithmetic_product(monomial) ? tm.coeff_of_product(monomial) : Rational{1};
    };
    auto const monomials_of = [&](term_t const & term) {
        return tm.is_arithmetic_polynomial(term) ? tm.get_args(term) : std::span{&term, 1};
    };
    term_t const last = monomials_of(lhs).back();
    auto const monomials = monomials_of(tm.get_args(atom)[0]);
    auto const same_variable = std::ranges::find(monomials, variable_of(last), variable_of);
    VERIFY(same_variable != monomials.end());
    return coefficient_of(*same_variable) / coefficient_of(last);
}
} // namespace

void write_alethe(std::ostream & output, TermManager const & tm, FunctionTable const & functions, Proof const & proof) {
    output << "(\n";
    AletheWriter{output, tm, functions}.write(proof);
    output << ")\n";
}

} // namespace samet::frontend::smt
