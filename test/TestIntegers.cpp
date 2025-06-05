#include "TestFramework.hpp"

#include <numbers/Integers.hpp>

using namespace samet;

REGISTER_TEST(Test_Comparison_GT) {
    ASSERT_FALSE(Integer{10} > Integer{20});
    ASSERT_FALSE(Integer{0} > Integer{20});
    ASSERT_TRUE(Integer{0} > Integer{-10});
    ASSERT_TRUE(Integer{5} > Integer{-10});
    ASSERT_FALSE(Integer{5} > Integer{5});
}

REGISTER_TEST(Test_Comparison_GEQ) {
    ASSERT_FALSE(Integer{10} >= Integer{20});
    ASSERT_FALSE(Integer{0} >= Integer{20});
    ASSERT_TRUE(Integer{0} >= Integer{-10});
    ASSERT_TRUE(Integer{5} >= Integer{-10});
    ASSERT_TRUE(Integer{5} >= Integer{5});
}

REGISTER_TEST(Test_Comparison_EQ) {
    ASSERT_FALSE(Integer{10} == Integer{20});
    ASSERT_FALSE(Integer{0} == Integer{20});
    ASSERT_FALSE(Integer{0} == Integer{-10});
    ASSERT_TRUE(Integer{5} == Integer{5});
    ASSERT_TRUE(Integer{0} == Integer{0});
    ASSERT_TRUE(Integer{-1} == Integer{-1});
}