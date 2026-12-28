#include "Core.hpp"

#include <smt/cdcl/internal/Preprocessor.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

namespace samet::smt::cdcl::internal {

Result Core::check_sat(std::vector<term_t> const & formulae) {
    auto true_literal = boolean_module->new_bool_term(tm.get_true_term());
    boolean_module->assert_clause(sat::Clause{{true_literal}});
    auto rewritten = preprocessing::Preprocessor(tm).rewrite(formulae).formulae;
    internalizer->internalize(rewritten);
    for (term_t const fla : rewritten) {
        boolean_module->assert_clause(sat::Clause{{boolean_module->get_sat_literal(fla)}});
    }
    return boolean_module->check_sat();
}

std::vector<Statistic> Core::statistics() const {
    std::vector<Statistic> statistics;
    boolean_module->collect_statistics(statistics);
    theory_module->collect_statistics(statistics);
    return statistics;
}

void Core::InternalizerAdapter::assert_clause(sat::Clause const & clause) {
    core.boolean_module->assert_clause(clause);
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
        core.boolean_module->assert_clause(sat::Clause{{~positive_lit, leq_literal}});
        core.boolean_module->assert_clause(sat::Clause{{~positive_lit, geq_literal}});
        core.boolean_module->assert_clause(sat::Clause{{positive_lit, ~leq_literal, ~geq_literal}});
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
        assert_clause(sat::Clause{{~condition_literal, true_branch_leq_literal}});
        assert_clause(sat::Clause{{~condition_literal, true_branch_geq_literal}});
        // ~c-> false_branch
        assert_clause(sat::Clause{{condition_literal, false_branch_leq_literal}});
        assert_clause(sat::Clause{{condition_literal, false_branch_geq_literal}});
        // TODO: Allow SAT solver to set dependency/preference relation between variables
        //       We want to say that the condition variable should be decided before any of the branch variables
    }
}

} // namespace