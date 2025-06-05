#include "TestFramework.hpp"

#include <numbers/Rationals.hpp>

using namespace samet;

REGISTER_TEST(Test_Rationals_Comparison_EQ) {
    ASSERT_TRUE(Rational(0,5) == Rational(0,1));
    ASSERT_TRUE(Rational(1,2) == Rational(1,2));
    ASSERT_TRUE(Rational(2,4) == Rational(1,2));
    ASSERT_FALSE(Rational(1,2) == Rational(1,3));
}