#include "TestFramework.hpp"

#include <smt/arithmetic/Simplex.hpp>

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
