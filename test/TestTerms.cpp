#include "TestFramework.hpp"

#include <terms/TermManager.hpp>
#include <terms/TermVisitor.hpp>
#include <smt/cdcl/internal/Preprocessor.hpp> // TODO: Move to separate module

#include <cstddef>
#include <vector>

using namespace samet;
using namespace samet::terms;

TEST(Terms_SanityCheck) {
    EXPECT_TRUE(true);
    EXPECT_FALSE(false);
}

TEST(Terms_ReuseTerms) {
    TermManager manager;
    auto bool_type = type_t::bool_type();
    term_t a = manager.mk_uninterpreted_constant(bool_type);
    term_t b = manager.mk_uninterpreted_constant(bool_type);
    EXPECT_NEQ(a,b);
    term_t or1 = manager.mk_binary_or(a,b);
    term_t or2 = manager.mk_binary_or(a,b);
    EXPECT_EQ(or1, or2);
}

TEST(Terms_FunctionTypes) {
    TermManager manager;
    type_t tau = manager.mk_new_type("T");
    type_t const sigma = manager.get_function_type(tau, {tau});
    EXPECT_NEQ(tau, sigma);
    term_t const f = manager.mk_uninterpreted_constant(sigma);
    EXPECT_EQ(manager.get_type(f), sigma);
    type_t const second_sigma = manager.get_function_type(tau, {tau});
    EXPECT_EQ(sigma, second_sigma);
}

TEST(Terms_TypesAreDistinct) {
    TermManager manager;
    std::vector<type_t> const types{
        type_t::bool_type(),
        type_t::real_type(),
        manager.mk_new_type("S"),
        manager.mk_new_type("T"),
        manager.get_function_type(type_t::bool_type(), {type_t::real_type()}),
        manager.get_function_type(type_t::real_type(), {type_t::real_type()}),
    };
    for (std::size_t i = 0; i < types.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            EXPECT_NEQ(types[i], types[j]);
        }
    }
}

TEST(Terms_Arithmetic_Division) {
    TermManager manager;
    auto const two = manager.mk_rational_constant(2);
    auto const four = manager.mk_rational_constant(4);
    auto const div = manager.mk_divides(two, four);
    ASSERT_TRUE(manager.is_arithmetic_constant(div));
    auto const val = manager.arithmetic_constant_value(div);
    auto const half = Rational{1,2};
    ASSERT_EQ(val, half);
}

TEST(Terms_Arithmetic_Equality) {
    TermManager manager;
    auto const one = manager.mk_rational_constant(1);
    auto const x = manager.mk_uninterpreted_constant(type_t::real_type());
    auto const eq1 = manager.mk_arithmetic_eq(x, one);
    auto const eq2 = manager.mk_arithmetic_eq(one, x);
    ASSERT_EQ(eq1, eq2);
}

TEST(Terms_Arithmetic_Inequality) {
    TermManager manager;
    auto const zero = manager.mk_rational_constant(0);
    auto const four = manager.mk_rational_constant(4);
    auto const five = manager.mk_rational_constant(5);
    auto const twenty = manager.mk_rational_constant(20);
    auto const x = manager.mk_uninterpreted_constant(type_t::real_type());
    auto const poly = manager.mk_arithmetic_plus(twenty, manager.mk_arithmetic_times(x, five));
    auto const geq1 = manager.mk_arithmetic_geq(poly, zero);
    auto const geq2 = manager.mk_arithmetic_geq(manager.mk_arithmetic_plus(x, four), zero);
    EXPECT_EQ(geq1, geq2);
    auto const gt1 = manager.mk_arithmetic_gt(poly, zero);
    auto const gt2 = manager.mk_arithmetic_gt(manager.mk_arithmetic_plus(x, four), zero);
    EXPECT_EQ(gt1, gt2);
    auto const leq1 = manager.mk_arithmetic_leq(poly, zero);
    auto const leq2 = manager.mk_arithmetic_leq(manager.mk_arithmetic_plus(x, four), zero);
    EXPECT_EQ(leq1, leq2);
    auto const lt1 = manager.mk_arithmetic_lt(poly, zero);
    auto const lt2 = manager.mk_arithmetic_lt(manager.mk_arithmetic_plus(x, four), zero);
    EXPECT_EQ(lt1, lt2);
}

TEST(Terms_Ite_BasicChecks) {
    TermManager manager;
    term_t const x = manager.mk_uninterpreted_constant(type_t::real_type());
    term_t const y = manager.mk_uninterpreted_constant(type_t::real_type());
    EXPECT_EQ(manager.mk_ite(manager.get_true_term(), x, y), x);
    EXPECT_EQ(manager.mk_ite(manager.get_false_term(), x, y), y);
    term_t const b = manager.mk_boolean_uninterpreted_constant();
    term_t ite = manager.mk_ite(b, x, y);
    EXPECT_TRUE(manager.is_ite(ite));
}

TEST(Terms_Ite_SameConditionInBranch) {
    TermManager manager;
    auto const x = manager.mk_uninterpreted_constant(type_t::real_type());
    auto const y = manager.mk_uninterpreted_constant(type_t::real_type());
    auto const z = manager.mk_uninterpreted_constant(type_t::real_type());
    auto const b = manager.mk_uninterpreted_constant(type_t::bool_type());

    auto const x_or_y = manager.mk_ite(b, x, y);
    auto const x_or_z = manager.mk_ite(b, x, z);
    auto const z_or_y = manager.mk_ite(b, z, y);
    EXPECT_EQ(manager.mk_ite(b, x_or_y, z), x_or_z);
    EXPECT_EQ(manager.mk_ite(b, z, x_or_y), z_or_y);
    EXPECT_EQ(manager.mk_ite(opposite_term(b), x_or_y, z), manager.mk_ite(b, z, y));
    EXPECT_EQ(manager.mk_ite(b, x_or_y, y), x_or_y);
    EXPECT_EQ(manager.mk_ite(b, x_or_z, x), x);
}

////////////////////////////////////////////////////////////////////////////////////////////////
///                                 Rewriting
////////////////////////////////////////////////////////////////////////////////////////////////


TEST(Terms_Rewriting_NestedConjunctionRewritten) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const nested = tm.mk_binary_and(tm.mk_binary_and(a, b), c);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({nested}).formulae;
    ASSERT_EQ(result.size(), 1);
    term_t const v1 = result[0];
    auto triple = std::vector{a,b,c};
    term_t const v2 = tm.mk_and(triple);
    EXPECT_EQ(v1, v2);
}

TEST(Terms_Rewriting_NestedDisjunctionRewritten) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const nested = tm.mk_binary_or(tm.mk_binary_or(a, b), c);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({nested}).formulae;
    ASSERT_EQ(result.size(), 1);
    term_t const v1 = result[0];
    auto triple = std::vector{a,b,c};
    term_t const v2 = tm.mk_or(triple);
    EXPECT_EQ(v1, v2);
}

TEST(Terms_Rewriting_InterleavedJunctionsUnchanged_ConjunctionAtTop) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const interleaved = tm.mk_binary_and(tm.mk_binary_or(a, b), c);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({interleaved}).formulae;
    ASSERT_EQ(result.size(), 1);
    EXPECT_EQ(result[0], interleaved);
}

TEST(Terms_Rewriting_InterleavedJunctionsUnchanged_DisjunctionAtTop) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const interleaved = tm.mk_binary_or(tm.mk_binary_and(a, b), c);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({interleaved}).formulae;
    ASSERT_EQ(result.size(), 1);
    EXPECT_EQ(result[0], interleaved);
}

TEST(Terms_Rewriting_TwoLevelsOfNestedDisjunctionsRewritten) {
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const c = tm.mk_boolean_uninterpreted_constant();
    term_t const d = tm.mk_boolean_uninterpreted_constant();
    term_t const nested = tm.mk_binary_or(tm.mk_binary_or(tm.mk_binary_or(a, b), c), d);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({nested}).formulae;
    ASSERT_EQ(result.size(), 1);
    term_t const v1 = result[0];
    auto quadruple = std::vector{a,b,c,d};
    term_t const v2 = tm.mk_or(quadruple);
    EXPECT_EQ(v1, v2);
}

TEST(Terms_Rewriting_ConstantPropagation) {
    TermManager tm;
    auto const real_type = type_t::real_type();
    term_t const x = tm.mk_uninterpreted_constant(real_type);
    term_t const y = tm.mk_uninterpreted_constant(real_type);
    term_t const zero = tm.mk_rational_constant(0);
    term_t const x_is_zero = tm.mk_arithmetic_eq(x, zero);
    term_t const x_is_y = tm.mk_arithmetic_eq(x,y);
    term_t fla = tm.mk_binary_and(x_is_zero, x_is_y);
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({fla}).formulae;
    ASSERT_EQ(result.size(), 1);
    term_t const rewritten = result[0];
    EXPECT_NEQ(fla, rewritten);
}

TEST(Terms_Rewriting_SubtermWithBothSigns) {
    TermManager tm;
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const five = tm.mk_rational_constant(5);
    auto const a = tm.mk_boolean_uninterpreted_constant();
    auto const b = tm.mk_boolean_uninterpreted_constant();
    auto const formula_with = [&](term_t const atom) {
        return tm.mk_binary_and(tm.mk_binary_or(atom, a), tm.mk_binary_or(opposite_term(atom), b));
    };
    auto const x_is_five = tm.mk_arithmetic_eq(x, five);
    auto const formula = formula_with(tm.mk_arithmetic_geq(y, x));
    auto const result = smt::preprocessing::Preprocessor(tm).rewrite({x_is_five, formula}).formulae;
    ASSERT_EQ(result.size(), 2);
    EXPECT_EQ(result[1], formula_with(tm.mk_arithmetic_geq(y, five)));
}

TEST(Terms_Rewriting_TermSharedByFormulae) {
    TermManager tm;
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const five = tm.mk_rational_constant(5);
    auto const a = tm.mk_boolean_uninterpreted_constant();
    auto const x_is_five = tm.mk_arithmetic_eq(x, five);
    auto const shared = tm.mk_arithmetic_geq(y, x);
    auto const result = smt::preprocessing::Preprocessor(tm)
                            .rewrite({x_is_five, tm.mk_binary_or(shared, a), shared, opposite_term(shared)})
                            .formulae;
    auto const expected = tm.mk_arithmetic_geq(y, five);
    ASSERT_EQ(result.size(), 4);
    EXPECT_EQ(result[1], tm.mk_binary_or(expected, a));
    EXPECT_EQ(result[2], expected);
    EXPECT_EQ(result[3], opposite_term(expected));
}

TEST(Terms_Rewriting_DisjunctionCollapsesToNegatedTerm) {
    TermManager tm;
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const five = tm.mk_rational_constant(5);
    auto const six = tm.mk_rational_constant(6);
    auto const a = tm.mk_boolean_uninterpreted_constant();
    auto const x_is_five = tm.mk_arithmetic_eq(x, five);
    // The first disjunct is false for x = 5
    auto const disjunction = tm.mk_binary_or(tm.mk_arithmetic_geq(x, six), opposite_term(a));
    auto const result =
        smt::preprocessing::Preprocessor(tm).rewrite({x_is_five, disjunction, opposite_term(disjunction)}).formulae;
    ASSERT_EQ(result.size(), 3);
    EXPECT_EQ(result[1], opposite_term(a));
    EXPECT_EQ(result[2], a);
}

TEST(Terms_VisitorVisitsEachTermOnce) {
    struct Collector : DefaultVisitorConfig {
        void visit(term_t const term) override { visited.push_back(term); }
        std::vector<term_t> visited;
    };
    TermManager tm;
    term_t const a = tm.mk_boolean_uninterpreted_constant();
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    term_t const disjunction = tm.mk_binary_or(a, b);
    Collector collector;
    Visitor visitor(tm, collector);
    visitor.visit(disjunction);
    visitor.visit(disjunction);
    visitor.visit(opposite_term(disjunction));
    visitor.visit(a);
    ASSERT_EQ(collector.visited.size(), 3);
    EXPECT_EQ(collector.visited.back(), disjunction); // After its arguments
}

TEST(Terms_Preprocessor_ReturnsSubstitutions) {
    TermManager tm;
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const five = tm.mk_rational_constant(5);
    auto const result =
        smt::preprocessing::Preprocessor(tm).rewrite({tm.mk_arithmetic_eq(x, five), tm.mk_arithmetic_geq(y, x)});
    smt::preprocessing::Preprocessor::Substitutions const expected{{x, five}};
    EXPECT_TRUE(result.substitutions == expected);
}
