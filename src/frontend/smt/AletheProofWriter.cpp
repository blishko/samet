#include <frontend/smt/AletheProofWriter.hpp>

#include <frontend/smt/AletheArithmetic.hpp>
#include <frontend/smt/AletheNormalForms.hpp>
#include <frontend/smt/AlethePrinting.hpp>
#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace samet::frontend::smt {

using namespace samet::terms;
using samet::smt::Proof;

namespace {
class AletheProofWriter {
public:
    AletheProofWriter(std::ostream & output, TermManager const & tm, FunctionTable const & functions,
                      OriginalTerms const & original_terms)
        : output(output), tm(tm), original_terms(original_terms), term_writer(output, tm, functions, original_terms),
          arithmetic(term_writer, tm, original_terms) {}

    void write(Proof const &);
private:
    using Clause = std::vector<term_t>;

    void write_step(std::string_view name, std::string_view literals, std::string_view rule);
    void write_assertions(Proof const &);
    void write_input_clause(std::string const & name, Proof::InputClause const &);

    // These write a clause that is true by the meaning of the term
    void write_definition(std::string const & name, Clause const &, term_t);
    void write_or_definition(std::string const & name, Clause const &, term_t or_term);
    void write_equality_definition(std::string const & name, Clause const &, term_t equality);
    void write_ite_definition(std::string const & name, Clause const &, term_t ite);

    [[nodiscard]] std::string text(term_t const term) const { return term_writer.text(term); }
    [[nodiscard]] std::string text(std::span<term_t const> const terms) const { return term_writer.text(terms); }

    std::ostream & output;
    TermManager const & tm;
    OriginalTerms const & original_terms;
    AletheTermWriter term_writer;
    AletheArithmetic arithmetic;
};

/// The literal of a binary clause that is not the given one
term_t other_literal(std::vector<term_t> const & clause, term_t const literal) {
    VERIFY(clause.size() == 2 and std::ranges::contains(clause, literal));
    return clause[0] == literal ? clause[1] : clause[0];
}

std::string step_name(std::size_t const index) {
    return std::format("t{}", index);
}

void AletheProofWriter::write(Proof const & proof) {
    write_assertions(proof);
    for (std::size_t i = 0; i < proof.steps.size(); ++i) {
        term_writer.define(std::visit([](auto const & step) { return std::span{step.clause}; }, proof.steps[i]));
        if (auto const * const input = std::get_if<Proof::InputClause>(&proof.steps[i])) {
            write_input_clause(step_name(i), *input);
            continue;
        }
        auto const & [clause, antecedents] = std::get<Proof::ResolutionStep>(proof.steps[i]);
        VERIFY(antecedents.size() >= 2); // Required by Alethe
        write_step(step_name(i), text(clause), std::format("resolution :premises ({})", join(antecedents, step_name)));
    }
}

void AletheProofWriter::write_step(std::string_view const name, std::string_view const literals,
                                   std::string_view const rule) {
    output << alethe_step(name, literals, rule);
}

/// Writes the assumptions, which Alethe requires at the beginning, and the steps for their normal forms
void AletheProofWriter::write_assertions(Proof const & proof) {
    std::vector<term_t> formulas; // Those that are not their own normal forms
    for (std::size_t i = 0; i < proof.steps.size(); ++i) {
        auto const * const input = std::get_if<Proof::InputClause>(&proof.steps[i]);
        auto const * const assertion = input ? std::get_if<Proof::Assertion>(&input->origin) : nullptr;
        if (not assertion) { continue; }
        term_t const original = original_terms.assertion(assertion->index);
        term_t const normal_form = original_terms.normal_form(original);
        auto const & clause = input->clause;
        VERIFY(normal_form == tm.get_false_term() ? clause.empty() : clause.size() == 1 and clause[0] == normal_form);
        term_writer.define(original);
        term_t const formula = original_terms.without_not(original);
        bool const is_normal_form = formula == normal_form;
        if (not is_normal_form) { formulas.push_back(formula); }
        output << std::format("(assume {}{} {})\n", step_name(i), is_normal_form ? "" : ".1", text(original));
    }
    write_normal_forms(output, term_writer, tm, original_terms, formulas);
}

void AletheProofWriter::write_input_clause(std::string const & name, Proof::InputClause const & input) {
    if (auto const * const assertion = std::get_if<Proof::Assertion>(&input.origin)) {
        term_t const original = original_terms.assertion(assertion->index);
        term_t const formula = original_terms.without_not(original);
        if (formula == original_terms.normal_form(original)) { return; } // The assumption already has this name
        write_step(name, text(input.clause),
                   std::format("resolution :premises ({} {}.1)", normal_form_step(formula), name));
    } else if (auto const * const farkas = std::get_if<Proof::Farkas>(&input.origin)) {
        write_step(name, text(input.clause),
                   std::format("la_generic :args ({})", join(farkas->coefficients, to_alethe)));
    } else {
        write_definition(name, input.clause, std::get<Proof::Definition>(input.origin).term);
    }
}

void AletheProofWriter::write_definition(std::string const & name, Clause const & clause, term_t const term) {
    switch (tm.get_kind(term)) {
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

void AletheProofWriter::write_or_definition(std::string const & name, Clause const & clause, term_t const or_term) {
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

void AletheProofWriter::write_equality_definition(std::string const & name, Clause const & clause,
                                                  term_t const equality) {
    if (std::ranges::contains(clause, opposite_term(equality))) {
        term_t const atom = other_literal(clause, opposite_term(equality));
        write_step(name, std::format("(not {}) {}", text(equality), text(atom)),
                   std::format("la_generic :args ({} 1.0)", to_alethe(arithmetic.ratio(atom, equality))));
        return;
    }
    std::vector<NegatedAtom> inequalities;
    for (term_t const literal : clause) {
        if (literal == equality) { continue; }
        inequalities.push_back({text(literal), arithmetic.ratio(equality, opposite_term(literal)), true});
    }
    output << arithmetic.equality_steps(name, arithmetic.to_equality(equality), inequalities);
}

void AletheProofWriter::write_ite_definition(std::string const & name, Clause const & clause, term_t const ite) {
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
               std::format("la_generic :args ({} 1.0)", to_alethe(arithmetic.coefficient(atom, ite))));
    write_step(name, text(clause), std::format("resolution :premises ({0}.6 {0}.5 {0}.4 {0}.2 {0}.3)", name));
}
} // namespace

void write_alethe(std::ostream & output, TermManager const & tm, FunctionTable const & functions,
                  OriginalTerms const & original_terms, Proof const & proof) {
    output << "(\n";
    AletheProofWriter{output, tm, functions, original_terms}.write(proof);
    output << ")\n";
}

} // namespace samet::frontend::smt
