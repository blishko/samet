#include "TestFramework.hpp"

#include <smt/arithmetic/Simplex.hpp>

#include <cstdint>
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
