#include "Core.hpp"

#include <terms/TermVisitor.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <cstddef>
#include <utility>

namespace samet::smt::cdcl::internal {

namespace {
class VariableCollector : public DefaultVisitorConfig {
public:
    explicit VariableCollector(TermManager const & tm) : tm(tm) {}
    void visit(term_t const term) override {
        if (tm.is_uninterpreted_constant(term)) { variables.push_back(positive_term(term)); }
    }
    [[nodiscard]] std::vector<term_t> const & get_variables() const { return variables; }
private:
    TermManager const & tm;
    std::vector<term_t> variables;
};
} // namespace

Result Core::check_sat(std::vector<term_t> const & formulae) {
    auto true_literal = boolean_module->new_bool_term(tm.get_true_term());
    assert_clause(sat::Clause{{true_literal}}, Proof::Definition{tm.get_true_term()});
    given_formulae = formulae;
    // A proof starts from the given formulas, because it does not contain the steps of the preprocessor yet
    auto [rewritten, applied_substitutions] =
        proof_store ? preprocessing::Preprocessor::Result{.formulae = formulae, .substitutions = {}}
                    : preprocessing::Preprocessor(tm).rewrite(formulae);
    substitutions = std::move(applied_substitutions);
    internalizer->internalize(rewritten);
    for (std::size_t i = 0; i < rewritten.size(); ++i) {
        if (rewritten[i] == tm.get_true_term()) { continue; }
        assert_clause(sat::Clause{{boolean_module->get_sat_literal(rewritten[i])}}, Proof::Assertion{i});
    }
    return boolean_module->check_sat();
}

void Core::assert_clause(sat::Clause const & clause, Proof::ClauseOrigin origin) {
    boolean_module->assert_clause(clause);
    if (proof_store) { proof_store->add_input_clause(clause, std::move(origin)); }
}

std::optional<Model> Core::get_model(Model::UnknownVariableTreatment const unknown_variable_treatment) const {
    auto boolean_values = boolean_module->get_variable_values(tm);
    if (not boolean_values) { return std::nullopt; }
    auto theory_values = theory_module->get_variable_values();
    VERIFY(theory_values.has_value());
    Model::Values values = substitutions;
    values.merge(*boolean_values);
    values.merge(*theory_values);
    VERIFY(boolean_values->empty() and theory_values->empty()); // No variable has two values
    // Preprocessing can remove variables without replacing them; they can have any value
    VariableCollector collector(tm);
    Visitor(tm, collector).visit(given_formulae);
    for (term_t const var : collector.get_variables()) {
        values.try_emplace(var, default_value(tm, tm.get_type(var)));
    }
    return Model{tm, std::move(values), unknown_variable_treatment};
}

std::optional<Proof> Core::get_proof() const {
    if (not proof_store) { return std::nullopt; }
    return proof_store->get_proof([&](sat::Literal const l) { return boolean_module->get_term(l); });
}

std::vector<Statistic> Core::statistics() const {
    std::vector<Statistic> statistics;
    boolean_module->collect_statistics(statistics);
    theory_module->collect_statistics(statistics);
    return statistics;
}

void Core::InternalizerAdapter::assert_defining_clause_for(term_t const t, sat::Clause const & clause) {
    core.assert_clause(clause, Proof::Definition{positive_term(t)});
}

sat::Literal Core::InternalizerAdapter::notify_new_theory_atom(term_t const t) {
    auto & tm = core.tm;
    VERIFY(tm.has_bool_type(t));
    auto const lit = core.boolean_module->get_or_create_sat_literal(t);
    term_t const pt = terms::positive_term(t);
    VERIFY((t == pt) == (not lit.is_negated()));
    if (not core.theory_module->is_declared(lit.var())) {
        core.theory_module->declare_atom(pt, lit.var());
    }
    auto const kind = tm.get_kind(t);
    if (kind == Kind::ARITH_EQ_ATOM or kind == Kind::ARITH_BINARY_EQ_ATOM) {
        auto const [leq, geq] = [&] -> std::pair<term_t, term_t> {
            if (kind == Kind::ARITH_EQ_ATOM) {
                auto const zero = tm.mk_rational_constant(0);
                auto const arg = tm.get_args(t)[0];
                return {tm.mk_arithmetic_leq(arg, zero), tm.mk_arithmetic_geq(arg, zero)};
            } else {
                VERIFY(kind == Kind::ARITH_BINARY_EQ_ATOM);
                auto const lhs = tm.get_args(t)[0];
                auto const rhs = tm.get_args(t)[1];
                return {tm.mk_arithmetic_leq(lhs, rhs), tm.mk_arithmetic_geq(lhs, rhs)};
            }
        }();
        sat::Literal const leq_literal = core.boolean_module->get_or_create_sat_literal(leq);
        sat::Literal const geq_literal = core.boolean_module->get_or_create_sat_literal(geq);
        VERIFY(not leq_literal.is_negated() and not geq_literal.is_negated());
        if (not core.theory_module->is_declared(leq_literal.var())) {
            core.theory_module->declare_atom(positive_term(leq), leq_literal.var());
        }
        if (not core.theory_module->is_declared(geq_literal.var())) {
            core.theory_module->declare_atom(positive_term(geq), geq_literal.var());
        }
        sat::Literal const positive_lit = sat::Literal{lit.var()};
        assert_defining_clause_for(t, sat::Clause{{~positive_lit, leq_literal}});
        assert_defining_clause_for(t, sat::Clause{{~positive_lit, geq_literal}});
        assert_defining_clause_for(t, sat::Clause{{positive_lit, ~leq_literal, ~geq_literal}});
    }
    return lit;
}

sat::Literal Core::InternalizerAdapter::get_sat_literal(term_t const t) {
    return core.boolean_module->get_sat_literal(t);
}

sat::Literal Core::InternalizerAdapter::notify_new_complex_bool_term(term_t const t) {
    return core.boolean_module->new_bool_term(t);
}

void Core::InternalizerAdapter::notify_new_variable(term_t const t) {
    if (core.tm.has_bool_type(t)) {
        core.boolean_module->new_bool_term(t);
    } else {
        core.theory_module->new_variable(t);
    }
}

void Core::InternalizerAdapter::notify_new_ite(term_t const t) {
    auto & tm = core.tm;
    if (tm.has_bool_type(t)) {
        TODO;
    } else {
        auto const & args = tm.get_args(t);
        VERIFY(args.size() == 3);
        term_t const condition = args[0];
        VERIFY(tm.has_bool_type(condition));
        VERIFY(tm.get_kind(condition) != Kind::CONSTANT_TERM);
        term_t const true_value = args[1];
        term_t const false_value = args[2];
        term_t const true_branch_leq = tm.mk_arithmetic_leq(t, true_value);
        term_t const true_branch_geq = tm.mk_arithmetic_geq(t, true_value);
        term_t const false_branch_leq = tm.mk_arithmetic_leq(t, false_value);
        term_t const false_branch_geq = tm.mk_arithmetic_geq(t, false_value);
        sat::Literal true_branch_leq_literal = notify_new_theory_atom(true_branch_leq);
        sat::Literal true_branch_geq_literal = notify_new_theory_atom(true_branch_geq);
        sat::Literal false_branch_leq_literal = notify_new_theory_atom(false_branch_leq);
        sat::Literal false_branch_geq_literal = notify_new_theory_atom(false_branch_geq);
        sat::Literal condition_literal = get_sat_literal(condition);
        // c -> true_branch
        assert_defining_clause_for(t, sat::Clause{{~condition_literal, true_branch_leq_literal}});
        assert_defining_clause_for(t, sat::Clause{{~condition_literal, true_branch_geq_literal}});
        // ~c-> false_branch
        assert_defining_clause_for(t, sat::Clause{{condition_literal, false_branch_leq_literal}});
        assert_defining_clause_for(t, sat::Clause{{condition_literal, false_branch_geq_literal}});
        // TODO: Allow SAT solver to set dependency/preference relation between variables
        //       We want to say that the condition variable should be decided before any of the branch variables
    }
}

} // namespace