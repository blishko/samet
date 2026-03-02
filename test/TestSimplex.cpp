#include "TestFramework.hpp"

#include <smt/arithmetic/Simplex.hpp>

using namespace samet;
using namespace samet::smt::arithmetic;

REGISTER_TEST(Test_Simplex_Basic_Satisfiable) {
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

REGISTER_TEST(Test_Simplex_Basic_Unsatisfiable) {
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