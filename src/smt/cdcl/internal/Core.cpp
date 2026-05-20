#include "Core.hpp"

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

namespace samet::smt::cdcl::internal {

Result Core::check_sat(std::vector<term_t> const & formulae) {
    internalizer->internalize(formulae);
    for (term_t const fla : formulae) {
        boolean_module->assert_clause(sat::Clause{{boolean_module->get_sat_literal(fla)}});
    }
    return boolean_module->check_sat();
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

} // namespace