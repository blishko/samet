#include "TestFramework.hpp"

#include <numbers/Rationals.hpp>

using namespace samet;

TEST(Rationals_Comparison_EQ) {
    ASSERT_TRUE(Rational(0,5) == Rational(0,1));
    ASSERT_TRUE(Rational(1,2) == Rational(1,2));
    ASSERT_TRUE(Rational(2,4) == Rational(1,2));
    ASSERT_FALSE(Rational(1,2) == Rational(1,3));
}

TEST(Rationals_Normalization) {
    Integer num1{28};
    Integer den1{29};
    Rational r1 {num1, den1};
    Integer multiplier{3333333333333333333};
    Rational r2 = {num1 * multiplier, den1 * multiplier};
    ASSERT_EQ(r1, r2);
}