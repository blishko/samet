#include "TestFramework.hpp"

#include <numbers/Integers.hpp>

#include <cstdint>
#include <limits>
#include <string>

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

TEST(Integers_Parse) {
    EXPECT_EQ(Integer::parse("0"), Integer{0});
    EXPECT_EQ(Integer::parse("-0"), Integer{0});
    EXPECT_EQ(Integer::parse("+42"), Integer{42});
    EXPECT_EQ(Integer::parse("-000123"), Integer{-123});
    EXPECT_EQ(Integer::parse("999999999999999999"), Integer{999'999'999'999'999'999});
    EXPECT_EQ(Integer::parse("9223372036854775807"), Integer{std::numeric_limits<int64_t>::max()});
    EXPECT_EQ(Integer::parse("-9223372036854775808"), Integer{std::numeric_limits<int64_t>::min()});
}

TEST(Integers_Parse_DoesNotFitInt64) {
    Integer const expected = Integer{1234567890} * Integer{10'000'000'000} + Integer{1234567890};
    EXPECT_EQ(Integer::parse("12345678901234567890"), expected);
    EXPECT_EQ(Integer::parse("-12345678901234567890"), -expected);
    EXPECT_EQ(Integer::parse("0012345678901234567890"), expected);
    Integer const ten_to_ten{10'000'000'000};
    EXPECT_EQ(Integer::parse("1" + std::string(35, '0')), ten_to_ten * ten_to_ten * ten_to_ten * Integer{100'000});
    EXPECT_EQ(Integer::parse("1" + std::string(40, '0')), ten_to_ten * ten_to_ten * ten_to_ten * ten_to_ten);
}

TEST(Integers_PrintedValueParsesBack) {
    // Around powers of ten, most digits are zeros or nines
    for (int zeros = 0; zeros <= 60; ++zeros) {
        Integer const power = Integer::parse("1" + std::string(zeros, '0'));
        for (int const offset : {-1, 0, 1}) {
            Integer const value = power + Integer{offset};
            EXPECT_EQ(Integer::parse(value.pp()), value);
            EXPECT_EQ(Integer::parse((-value).pp()), -value);
        }
    }
}
