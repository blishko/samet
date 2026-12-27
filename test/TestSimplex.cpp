#include "TestFramework.hpp"

#include <smt/arithmetic/Bound.hpp>
#include <smt/arithmetic/Simplex.hpp>

#include <cstdint>
#include <random>
#include <utility>
#include <vector>

using namespace samet;
using namespace samet::smt::arithmetic;

TEST(SMT_Simplex_Basic_Satisfiable) {
    auto const one = Rational(1,1);
    auto const two = Rational(2,1);
    // 1 < x + 2y < 2 is satisfiable
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{one, x}, {two, y}}});
    simplex.add_strict_lower_bound(sum, one);
    simplex.add_strict_upper_bound(sum, two);
    auto const res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::SATISFIABLE);
}

TEST(SMT_Simplex_Basic_Unsatisfiable) {
    // x >= -1
    // y > 0
    // x + y <= -1
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    auto const neg_one = Rational(-1,1);
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{one, x}, {one, y}}});
    simplex.add_nonstrict_lower_bound(x, neg_one);
    simplex.add_strict_lower_bound(y, zero);
    simplex.add_nonstrict_upper_bound(sum, neg_one);
    auto const res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::UNSATISFIABLE);
}

TEST(SMT_Simplex_Basic_Backtracking) {
    // x >= -1
    // y > 0
    // x + y <= -1
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    auto const neg_one = Rational(-1,1);
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{one, x}, {one, y}}});
    simplex.add_nonstrict_lower_bound(x, neg_one);
    simplex.add_strict_lower_bound(y, zero);
    simplex.make_checkpoint();
    auto res1 = simplex.check_satisfiability();
    ASSERT_EQ(res1, Simplex::Result::SATISFIABLE);
    simplex.make_checkpoint();
    simplex.add_nonstrict_upper_bound(sum, neg_one);
    auto const res2 = simplex.check_satisfiability();
    ASSERT_EQ(res2, Simplex::Result::UNSATISFIABLE);
    simplex.back_track_to_last_checkpoint();
    auto res3 = simplex.check_satisfiability();
    ASSERT_EQ(res3, Simplex::Result::SATISFIABLE);
}

TEST(SMT_Simplex_Statistics_Pivot) {
    // x >= 0, y >= 0, x + y >= 1 is satisfiable, but not by the initial values x = y = 0
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{one, x}, {one, y}}});
    simplex.add_nonstrict_lower_bound(x, zero);
    simplex.add_nonstrict_lower_bound(y, zero);
    simplex.add_nonstrict_lower_bound(sum, one);
    ASSERT_EQ(simplex.check_satisfiability(), Simplex::Result::SATISFIABLE);
    auto const & stats = simplex.statistics();
    EXPECT_TRUE(stats.checks > 0);
    EXPECT_TRUE(stats.pivots > 0); // The value of the sum can only be changed through a pivot
}

TEST(SMT_Simplex_Statistics_BoundConflict) {
    // x >= 1 and x <= 0 are in conflict on their own
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    Simplex simplex;
    auto const x = simplex.declare_var();
    simplex.add_nonstrict_lower_bound(x, one);
    simplex.add_nonstrict_upper_bound(x, zero);
    ASSERT_EQ(simplex.check_satisfiability(), Simplex::Result::UNSATISFIABLE);
    EXPECT_TRUE(simplex.statistics().conflicts > 0);
}

TEST(SMT_Simplex_Statistics_RowConflict) {
    // x >= -1, y > 0, x + y <= -1 is unsatisfiable, but no two bounds are in conflict on their own
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    auto const neg_one = Rational(-1,1);
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{one, x}, {one, y}}});
    simplex.add_nonstrict_lower_bound(x, neg_one);
    simplex.add_strict_lower_bound(y, zero);
    simplex.add_nonstrict_upper_bound(sum, neg_one);
    ASSERT_EQ(simplex.check_satisfiability(), Simplex::Result::UNSATISFIABLE);
    EXPECT_TRUE(simplex.statistics().conflicts > 0);
}

TEST(SMT_Simplex_Regression_UpdateCheckPointValueOnActivatedQuasibasicHandle) {
    auto const zero = Rational(0,1);
    auto const one = Rational(1,1);
    auto const neg_one = Rational(-1,1);
    Simplex simplex;
    auto const r = simplex.declare_var();
    auto const i = simplex.declare_var();
    auto const r_plus_i = simplex.declare_polynomial(Polynomial<Handle>{{{one, r}, {one, i}}});
    simplex.add_strict_upper_bound(r, zero);
    simplex.add_nonstrict_lower_bound(r_plus_i, zero);
    auto res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::SATISFIABLE);
    simplex.make_checkpoint();
    simplex.add_nonstrict_upper_bound(r, neg_one);
    res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::SATISFIABLE);
    simplex.make_checkpoint();
    simplex.add_nonstrict_upper_bound(i, zero);
    res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::UNSATISFIABLE);
    simplex.back_track_to_last_checkpoint();
    simplex.back_track_to_last_checkpoint();
    simplex.add_nonstrict_upper_bound(i, zero);
    res = simplex.check_satisfiability();
    ASSERT_EQ(res, Simplex::Result::UNSATISFIABLE);
}

TEST(SMT_Simplex_Regression_Cycling) {
    // Unsatisfiable bounds on which the sparsest pivoting rule cycles, so Bland's rule must take over.
    Simplex simplex;
    auto const var = [&] { return simplex.declare_var(); };
    auto const poly = [&](std::vector<Polynomial<Handle>::Term> terms) {
        return simplex.declare_polynomial(Polynomial<Handle>{std::move(terms)});
    };
    auto const q = [](std::int64_t const num, std::int64_t const den = 1) { return Rational(num, den); };
    auto const x0 = var();
    auto const x1 = var();
    auto const x2 = var();
    auto const x3 = var();
    auto const p0 = poly({{q(1), x0}, {q(-1), x1}, {q(-1), x3}});
    auto const p1 = poly({{q(1), x0}, {q(1), x3}});
    auto const x4 = var();
    auto const p2 = poly({{q(1), x0}, {q(-1), x1}, {q(-3, 2), x3}, {q(1), x4}});
    auto const p3 = poly({{q(-5, 4), x0}, {q(2), x1}, {q(2), x3}, {q(-1), x4}, {q(-1, 2), x2}});
    auto const p4 = poly({{q(1), x0}, {q(-1, 2), x3}, {q(1), x4}, {q(-1), x2}});
    simplex.add_nonstrict_lower_bound(x0, q(0));
    simplex.add_nonstrict_lower_bound(x1, q(2));
    simplex.add_nonstrict_upper_bound(x3, q(0));
    simplex.add_nonstrict_lower_bound(p1, q(0));
    simplex.add_nonstrict_lower_bound(x4, q(0));
    simplex.add_nonstrict_upper_bound(p2, q(0));
    simplex.add_nonstrict_lower_bound(p0, q(0));
    simplex.add_nonstrict_upper_bound(x2, q(0));
    simplex.add_nonstrict_upper_bound(p3, q(0));
    simplex.add_nonstrict_lower_bound(p4, q(-1));
    ASSERT_EQ(simplex.check_satisfiability(), Simplex::Result::UNSATISFIABLE);
}

TEST(SMT_Simplex_Model_StrictBounds) {
    // 0 < x < y and x + y < 1/1000
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const difference = simplex.declare_polynomial(Polynomial<Handle>{{{Rational(1), x}, {Rational(-1), y}}});
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{Rational(1), x}, {Rational(1), y}}});
    simplex.add_strict_lower_bound(x, Rational(0));
    simplex.add_strict_upper_bound(difference, Rational(0));
    simplex.add_strict_upper_bound(sum, Rational(1, 1000));
    auto const res = simplex.check_satisfiability();
    auto const model = simplex.get_model();
    ASSERT_EQ(res, Simplex::Result::SATISFIABLE);
    ASSERT_TRUE(model.has_value());
    ASSERT_EQ(model->size(), 4u);
    auto const & x_value = (*model)[x.id()];
    auto const & y_value = (*model)[y.id()];
    EXPECT_TRUE(Rational(0) < x_value);
    EXPECT_TRUE(x_value < y_value);
    EXPECT_TRUE(x_value + y_value < Rational(1, 1000));
}

TEST(SMT_Simplex_Model_VariablesWithoutBounds) {
    // Only x + y has bounds. The first check makes x or y depend on it, and x + 3y depends on both.
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{Rational(1), x}, {Rational(1), y}}});
    auto const other = simplex.declare_polynomial(Polynomial<Handle>{{{Rational(1), x}, {Rational(3), y}}});
    simplex.add_nonstrict_lower_bound(sum, Rational(1));
    auto const res1 = simplex.check_satisfiability();
    simplex.add_nonstrict_lower_bound(sum, Rational(2));
    auto const res2 = simplex.check_satisfiability();
    auto const model = simplex.get_model();
    ASSERT_EQ(res1, Simplex::Result::SATISFIABLE);
    ASSERT_EQ(res2, Simplex::Result::SATISFIABLE);
    ASSERT_TRUE(model.has_value());
    ASSERT_EQ(model->size(), 4u);
    auto const & x_value = (*model)[x.id()];
    auto const & y_value = (*model)[y.id()];
    EXPECT_TRUE(x_value + y_value >= Rational(2));
    EXPECT_TRUE((*model)[sum.id()] == x_value + y_value);
    EXPECT_TRUE((*model)[other.id()] == x_value + Rational(3) * y_value);
}

TEST(SMT_Simplex_Model_ViolatedBound) {
    // No values satisfy x >= 0, y >= 0 and x + y <= -1
    Simplex simplex;
    auto const x = simplex.declare_var();
    auto const y = simplex.declare_var();
    auto const sum = simplex.declare_polynomial(Polynomial<Handle>{{{Rational(1), x}, {Rational(1), y}}});
    simplex.add_nonstrict_lower_bound(x, Rational(0));
    simplex.add_nonstrict_lower_bound(y, Rational(0));
    auto const res1 = simplex.check_satisfiability();
    simplex.make_checkpoint();
    simplex.add_nonstrict_upper_bound(sum, Rational(-1));
    auto const model_before_check = simplex.get_model();
    auto const res2 = simplex.check_satisfiability();
    auto const model_after_check = simplex.get_model();
    simplex.back_track_to_last_checkpoint();
    auto const model_after_backtracking = simplex.get_model();
    ASSERT_EQ(res1, Simplex::Result::SATISFIABLE);
    ASSERT_EQ(res2, Simplex::Result::UNSATISFIABLE);
    EXPECT_FALSE(model_before_check.has_value());
    EXPECT_FALSE(model_after_check.has_value());
    EXPECT_TRUE(model_after_backtracking.has_value());
}

TEST(SMT_Simplex_Model_RandomBounds) {
    std::mt19937 rng{1};
    auto const random_between = [&](int const min, int const max) {
        return std::uniform_int_distribution{min, max}(rng);
    };
    for (int problem = 0; problem < 300; ++problem) {
        Simplex simplex;
        std::vector<Handle> handles;
        for (int i = 0; i < 4; ++i) { handles.push_back(simplex.declare_var()); }
        std::vector<std::pair<Handle, Polynomial<Handle>>> polynomials;
        for (int i = 0; i < 4; ++i) {
            Polynomial<Handle> poly;
            for (Handle const h : handles) {
                int const coeff = random_between(-2, 2);
                if (coeff != 0) { poly.add_term(h, Rational(coeff)); }
            }
            handles.push_back(simplex.declare_polynomial(poly));
            polynomials.emplace_back(handles.back(), poly);
        }
        std::vector<OwnedBound> bounds; // One for each checkpoint
        for (int step = 0; step < 20; ++step) {
            simplex.make_checkpoint();
            auto const handle = handles[random_between(0, static_cast<int>(handles.size()) - 1)];
            Bound const bound{random_between(0, 1) == 0 ? BoundType::LOWER : BoundType::UPPER,
                              random_between(0, 1) == 0 ? BoundStrictness::STRICT : BoundStrictness::NONSTRICT,
                              Rational{random_between(-4, 4), random_between(1, 3)}};
            simplex.add_bound(handle, bound);
            bounds.push_back({handle, bound});
            auto const res = simplex.check_satisfiability();
            auto model = simplex.get_model();
            ASSERT_EQ(model.has_value(), res == Simplex::Result::SATISFIABLE);
            if (not model) {
                simplex.back_track_to_last_checkpoint();
                bounds.pop_back();
                model = simplex.get_model();
                ASSERT_TRUE(model.has_value());
            }
            ASSERT_EQ(model->size(), handles.size());
            for (auto const & [handle, poly] : polynomials) {
                Rational value;
                for (auto const & [coeff, var] : poly) { value += coeff * (*model)[var.id()]; }
                ASSERT_TRUE((*model)[handle.id()] == value);
            }
            for (auto const & [handle, bound] : bounds) {
                auto const & value = (*model)[handle.id()];
                bool const is_satisfied =
                    value == bound.value ? not bound.is_strict() : (value > bound.value) == bound.is_lower();
                ASSERT_TRUE(is_satisfied);
            }
        }
    }
}
