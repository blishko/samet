#include "TestFramework.hpp"

#include <numbers/Integers.hpp>

#include <cstdint>
#include <limits>

using namespace samet;

TEST(Integers_Comparison_GT) {
    ASSERT_FALSE(Integer{10} > Integer{20});
    ASSERT_FALSE(Integer{0} > Integer{20});
    ASSERT_TRUE(Integer{0} > Integer{-10});
    ASSERT_TRUE(Integer{5} > Integer{-10});
    ASSERT_FALSE(Integer{5} > Integer{5});
}

TEST(Integers_Comparison_GEQ) {
    ASSERT_FALSE(Integer{10} >= Integer{20});
    ASSERT_FALSE(Integer{0} >= Integer{20});
    ASSERT_TRUE(Integer{0} >= Integer{-10});
    ASSERT_TRUE(Integer{5} >= Integer{-10});
    ASSERT_TRUE(Integer{5} >= Integer{5});
}

TEST(Integers_Comparison_EQ) {
    ASSERT_FALSE(Integer{10} == Integer{20});
    ASSERT_FALSE(Integer{0} == Integer{20});
    ASSERT_FALSE(Integer{0} == Integer{-10});
    ASSERT_TRUE(Integer{5} == Integer{5});
    ASSERT_TRUE(Integer{0} == Integer{0});
    ASSERT_TRUE(Integer{-1} == Integer{-1});
}

TEST(Integers_Addition) {
    Integer zero{0};
    Integer one{1};
    Integer ten{10};
    Integer twenty{20};
    Integer minus_ten{-10};
    Integer max_int64{std::numeric_limits<int64_t>::max()};
    Integer min_int64{std::numeric_limits<int64_t>::min()};
    ASSERT_EQ(ten + ten, twenty);
    ASSERT_NEQ(ten + ten, ten);
    ASSERT_EQ(ten + zero, ten);
    ASSERT_EQ(ten + minus_ten, zero);
    ASSERT_NEQ(minus_ten + minus_ten, zero);
    ASSERT_EQ(max_int64 + min_int64 + one, zero);
}

TEST(Integers_Multiplication) {
    Integer const small_representation{1000000000000000000};
    Integer const large_representation = small_representation * Integer{100};
    Integer const i2a = large_representation * Integer{64};
    Integer const i2b = small_representation * Integer{6400};
    EXPECT_EQ(i2a, i2b);
}

TEST(Integers_Negate_Int64Min) {
    Integer value = Integer{std::numeric_limits<int64_t>::max()} + Integer{1};
    value.negate();
    EXPECT_EQ(value, Integer{std::numeric_limits<int64_t>::min()});
    value.negate();
    EXPECT_EQ(value, Integer{std::numeric_limits<int64_t>::max()} + Integer{1});
}
