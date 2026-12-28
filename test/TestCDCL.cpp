#include "TestFramework.hpp"

#include <smt/Model.hpp>
#include <smt/cdcl/CDCL.hpp>
#include <smt/cdcl/internal/BooleanModule.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

using namespace samet::smt::cdcl;

TEST(SMT_CDCL_Boolean_Distributivity_Law) {
    TermManager manager;
    auto const bool_type = type_t::bool_type();
    term_t const a = manager.mk_uninterpreted_constant(bool_type);
    term_t const b = manager.mk_uninterpreted_constant(bool_type);
    term_t const c = manager.mk_uninterpreted_constant(bool_type);
    term_t const b_or_c = manager.mk_binary_or(b, c);
    term_t const lhs = manager.mk_binary_and(a, b_or_c);
    term_t const a_and_b = manager.mk_binary_and(a, b);
    term_t const a_and_c = manager.mk_binary_and(a, c);
    term_t const rhs = manager.mk_binary_or(a_and_b, a_and_c);
    term_t distributivity_law = manager.mk_iff(lhs, rhs);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({manager.mk_not(distributivity_law)});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}

TEST(SMT_CDCL_LA_Monotonocity) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const x_plus_y = manager.mk_arithmetic_plus(x, y);
    term_t const x_ineq = manager.mk_arithmetic_gt(x, zero);
    term_t const y_ineq = manager.mk_arithmetic_gt(y, zero);
    term_t const x_plus_y_ineq = manager.mk_arithmetic_gt(x_plus_y, zero);
    term_t const claim = manager.mk_implies(manager.mk_binary_and(x_ineq, y_ineq), x_plus_y_ineq);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({manager.mk_not(claim)});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}

TEST(SMT_CDCL_Likely_Backtracks) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const d = tm.mk_boolean_uninterpreted_constant();
    term_t const claim1 = tm.mk_implies(a, b);
    term_t const claim2 = tm.mk_implies(b, c);
    term_t const claim3 = tm.mk_implies(c, d);
    term_t const claim4 = tm.mk_implies(c, tm.mk_not(d));
    CDCL cdcl(tm, {.validate_model = true});
    auto const res = cdcl.check_sat({claim1, claim2, claim3, claim4});
    EXPECT_EQ(samet::smt::Result::SAT, res);
}

TEST(SMT_CDCL_LA_Disequality) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const disequality = manager.mk_not(manager.mk_arithmetic_eq(x, zero));
    term_t const leq = manager.mk_arithmetic_leq(x, zero);
    term_t const geq = manager.mk_arithmetic_geq(x, zero);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({disequality, leq, geq});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}

TEST(SMT_CDCL_LA_ITE_Unsat) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const b = manager.mk_boolean_uninterpreted_constant();
    term_t const ite = manager.mk_ite(b, x, y);
    term_t const claim1 = manager.mk_arithmetic_leq(ite, zero);
    term_t const claim2 = manager.mk_arithmetic_gt(x, zero);
    term_t const claim3 = manager.mk_arithmetic_gt(y, zero);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({claim1, claim2, claim3});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}

TEST(SMT_CDCL_LA_ITE_SatForTrueBranch) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const b = manager.mk_boolean_uninterpreted_constant();
    term_t const ite = manager.mk_ite(b, x, y);
    term_t const claim1 = manager.mk_arithmetic_leq(ite, zero);
    term_t const claim2 = manager.mk_arithmetic_leq(x, zero);
    term_t const claim3 = manager.mk_arithmetic_gt(y, zero);
    CDCL cdcl(manager, {.validate_model = true});
    auto const res = cdcl.check_sat({claim1, claim2, claim3});
    EXPECT_EQ(samet::smt::Result::SAT, res);
}

TEST(SMT_CDCL_LA_ITE_SatForFalseBranch) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const b = manager.mk_boolean_uninterpreted_constant();
    term_t const ite = manager.mk_ite(b, x, y);
    term_t const claim1 = manager.mk_arithmetic_leq(ite, zero);
    term_t const claim2 = manager.mk_arithmetic_gt(x, zero);
    term_t const claim3 = manager.mk_arithmetic_leq(y, zero);
    CDCL cdcl(manager, {.validate_model = true});
    auto const res = cdcl.check_sat({claim1, claim2, claim3});
    EXPECT_EQ(samet::smt::Result::SAT, res);
}

namespace {
std::optional<std::uint64_t> statistic(CDCL const & cdcl, std::string_view const component,
                                       std::string_view const name) {
    auto const statistics = cdcl.statistics();
    auto const it = std::ranges::find_if(statistics, [&](auto const & statistic) {
        return statistic.component == component and statistic.name == name;
    });
    return it == statistics.end() ? std::nullopt : std::optional(it->value);
}
} // namespace

TEST(SMT_CDCL_Statistics) {
    // Checks that statistics of both the SAT solver and the arithmetic solver are collected
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const x_positive = manager.mk_arithmetic_gt(x, zero);
    term_t const y_positive = manager.mk_arithmetic_gt(y, zero);
    term_t const sum_not_positive = manager.mk_arithmetic_leq(manager.mk_arithmetic_plus(x, y), zero);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({x_positive, y_positive, sum_not_positive});
    ASSERT_EQ(samet::smt::Result::UNSAT, res);
    EXPECT_TRUE(statistic(cdcl, "sat", "propagations").value_or(0) > 0);
    EXPECT_TRUE(statistic(cdcl, "simplex", "checks").value_or(0) > 0);
}

namespace {
struct BoundsAndBooleans {
    TermManager tm;
    term_t const x = tm.mk_uninterpreted_constant(type_t::real_type());
    term_t const x_geq_3 = tm.mk_arithmetic_geq(x, tm.mk_rational_constant(3));
    term_t const x_geq_5 = tm.mk_arithmetic_geq(x, tm.mk_rational_constant(5));
    term_t const x_leq_4 = tm.mk_arithmetic_leq(x, tm.mk_rational_constant(4));
    term_t const p = tm.mk_boolean_uninterpreted_constant();
    term_t const q = tm.mk_boolean_uninterpreted_constant();
    term_t const r = tm.mk_boolean_uninterpreted_constant();
    term_t const s = tm.mk_boolean_uninterpreted_constant();
};
} // namespace

TEST(SMT_CDCL_LA_PropagatesImpliedBound) {
    // Before any decision, x >= 5 implies x >= 3, which no clause can assign yet, so the theory propagates it
    BoundsAndBooleans f;
    CDCL cdcl(f.tm, {.validate_model = true});
    ASSERT_EQ(samet::smt::Result::SAT, cdcl.check_sat({f.x_geq_5, f.tm.mk_implies(f.x_geq_3, f.r)}));
    EXPECT_TRUE(statistic(cdcl, "sat", "external-propagations").value_or(0) > 0);
}

TEST(SMT_CDCL_LA_ContradictoryBounds) {
    BoundsAndBooleans f;
    CDCL cdcl(f.tm);
    EXPECT_EQ(samet::smt::Result::UNSAT, cdcl.check_sat({f.x_geq_5, f.x_leq_4}));
}

TEST(SMT_CDCL_LA_ContradictoryBoundsUnderAssumption) {
    // p forces contradictory bounds, so q must hold
    BoundsAndBooleans f;
    std::vector<term_t> formulas = {f.tm.mk_binary_or(f.p, f.q), f.tm.mk_implies(f.p, f.x_geq_5),
                                    f.tm.mk_implies(f.p, f.x_leq_4)};
    auto const result = CDCL(f.tm, {.validate_model = true}).check_sat(formulas);
    EXPECT_EQ(samet::smt::Result::SAT, result);
    // As above, but q forces them too
    formulas.push_back(f.tm.mk_implies(f.q, f.x_geq_5));
    formulas.push_back(f.tm.mk_implies(f.q, f.x_leq_4));
    EXPECT_EQ(samet::smt::Result::UNSAT, CDCL(f.tm).check_sat(formulas));
}

TEST(SMT_CDCL_LA_ConflictDependsOnImpliedBound) {
    // p forces x >= 5, which implies x >= 3, which forces r and then both s and not s, so p must not hold
    BoundsAndBooleans f;
    auto & tm = f.tm;
    term_t const x_geq_3_and_r = tm.mk_binary_and(f.x_geq_3, f.r);
    std::vector<term_t> formulas = {tm.mk_implies(f.p, f.x_geq_5), tm.mk_implies(f.x_geq_3, f.r),
                                    tm.mk_implies(x_geq_3_and_r, f.s), tm.mk_implies(x_geq_3_and_r, tm.mk_not(f.s))};
    auto const result = CDCL(tm, {.validate_model = true}).check_sat(formulas);
    EXPECT_EQ(samet::smt::Result::SAT, result);
    // As above, but p or q and p or not q force p
    formulas.push_back(tm.mk_binary_or(f.p, f.q));
    formulas.push_back(tm.mk_binary_or(f.p, tm.mk_not(f.q)));
    EXPECT_EQ(samet::smt::Result::UNSAT, CDCL(tm).check_sat(formulas));
}

TEST(SMT_CDCL_LA_ConflictDependsOnChainOfImpliedBounds) {
    // p forces x >= 5, which implies x >= 4, x >= 3 and x >= 2; x >= 2 forces r and then both s and not s
    BoundsAndBooleans f;
    auto & tm = f.tm;
    term_t const x_geq_4 = tm.mk_arithmetic_geq(f.x, tm.mk_rational_constant(4));
    term_t const x_geq_2 = tm.mk_arithmetic_geq(f.x, tm.mk_rational_constant(2));
    term_t const x_geq_2_and_r = tm.mk_binary_and(x_geq_2, f.r);
    std::vector<term_t> formulas = {tm.mk_implies(f.p, f.x_geq_5), tm.mk_binary_or(x_geq_4, f.q),
                                    tm.mk_binary_or(f.x_geq_3, f.q), tm.mk_implies(x_geq_2, f.r),
                                    tm.mk_implies(x_geq_2_and_r, f.s), tm.mk_implies(x_geq_2_and_r, tm.mk_not(f.s))};
    auto const result = CDCL(tm, {.validate_model = true}).check_sat(formulas);
    EXPECT_EQ(samet::smt::Result::SAT, result);
    // As above, but p or q and p or not q force p
    formulas.push_back(tm.mk_binary_or(f.p, f.q));
    formulas.push_back(tm.mk_binary_or(f.p, tm.mk_not(f.q)));
    EXPECT_EQ(samet::smt::Result::UNSAT, CDCL(tm).check_sat(formulas));
}

TEST(SMT_BooleanModule_VariableValues) {
    TermManager tm;
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    internal::BooleanModule module;
    auto const b_literal = module.new_bool_term(b);
    auto const c_literal = module.new_bool_term(c);
    auto const or_literal = module.new_bool_term(tm.mk_binary_or(b, c));
    module.assert_clause(samet::sat::Clause{{~b_literal}});
    module.assert_clause(samet::sat::Clause{{c_literal}});
    module.assert_clause(samet::sat::Clause{{or_literal}});
    auto const result = module.check_sat();
    auto const values = module.get_variable_values(tm);
    samet::smt::Model::Values const expected{{b, tm.get_false_term()}, {c, tm.get_true_term()}};
    ASSERT_EQ(result, samet::smt::Result::SAT);
    ASSERT_TRUE(values.has_value());
    EXPECT_TRUE(*values == expected);
}

TEST(SMT_CDCL_ModelSatisfiesGivenFormulas) {
    TermManager tm;
    auto const real_type = type_t::real_type();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const x = tm.mk_uninterpreted_constant(real_type);
    term_t const y = tm.mk_uninterpreted_constant(real_type);
    term_t const zero = tm.mk_rational_constant(0);
    term_t const one = tm.mk_rational_constant(1);
    term_t const five = tm.mk_rational_constant(5);
    std::vector<std::vector<term_t>> const inputs{
        {tm.mk_binary_or(b, c), tm.mk_not(b)},
        {tm.mk_arithmetic_gt(x, zero), tm.mk_not(tm.mk_arithmetic_geq(x, one))},
        {tm.mk_not(tm.mk_arithmetic_eq(x, y)), tm.mk_arithmetic_eq(tm.mk_arithmetic_plus(x, y), one)},
        {tm.mk_arithmetic_geq(tm.mk_ite(b, x, y), five), tm.mk_arithmetic_leq(x, one)},
        {tm.mk_arithmetic_eq(tm.mk_ite(b, x, y), five), tm.mk_arithmetic_leq(x, one)},
        // Preprocessing replaces x and then removes the second formula with y
        {tm.mk_arithmetic_eq(x, five), tm.mk_binary_or(tm.mk_arithmetic_geq(x, one), tm.mk_arithmetic_geq(y, one))},
    };
    for (auto const & formulas : inputs) {
        CDCL cdcl(tm);
        auto const result = cdcl.check_sat(formulas);
        auto model = cdcl.get_model(samet::smt::Model::UnknownVariableTreatment::REJECT);
        ASSERT_EQ(result, samet::smt::Result::SAT);
        ASSERT_TRUE(model.has_value());
        for (term_t const formula : formulas) {
            auto const value = model->evaluate(formula);
            EXPECT_EQ(value, tm.get_true_term());
        }
    }
}

TEST(SMT_CDCL_ModelTreatsOtherVariablesAsUnknown) {
    TermManager tm;
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const other = tm.mk_boolean_uninterpreted_constant();
    CDCL cdcl(tm);
    auto const result = cdcl.check_sat({b});
    auto rejecting_model = cdcl.get_model(samet::smt::Model::UnknownVariableTreatment::REJECT);
    auto model_with_defaults = cdcl.get_model(samet::smt::Model::UnknownVariableTreatment::USE_DEFAULT);
    ASSERT_EQ(result, samet::smt::Result::SAT);
    ASSERT_TRUE(rejecting_model.has_value());
    ASSERT_TRUE(model_with_defaults.has_value());
    auto const no_value = rejecting_model->evaluate(other);
    auto const default_value = model_with_defaults->evaluate(other);
    EXPECT_FALSE(no_value.has_value());
    EXPECT_EQ(default_value, tm.get_false_term());
}

TEST(SMT_CDCL_NoModelForUnsat) {
    TermManager tm;
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    CDCL cdcl(tm);
    auto const result = cdcl.check_sat({b, tm.mk_not(b)});
    auto const model = cdcl.get_model(samet::smt::Model::UnknownVariableTreatment::USE_DEFAULT);
    EXPECT_EQ(result, samet::smt::Result::UNSAT);
    EXPECT_FALSE(model.has_value());
}
