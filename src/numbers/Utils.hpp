#ifndef SAMET_UTILS_HPP
#define SAMET_UTILS_HPP

#include <utils/Macros.hpp>

#include <numeric>

namespace samet {

inline void reduce_by_gcd(int64_t & a, int64_t & b) {
    VERIFY(b > 0);
    bool const a_is_negative = a < 0;
    auto to_unsigned = [](int64_t const x) -> uint64_t {
        return x == std::numeric_limits<int64_t>::min() ? static_cast<uint64_t>(INT64_MAX) + 1ull : static_cast<uint64_t>(std::abs(x));
    };
    uint64_t abs_a = to_unsigned(a);
    uint64_t abs_b = to_unsigned(b);
    uint64_t const gcd = std::gcd(abs_a, abs_b);
    abs_a /= gcd;
    abs_b /= gcd;
    VERIFY(abs_a <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()));
    VERIFY(abs_b <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()));
    a = static_cast<int64_t>(abs_a);
    if (a_is_negative) { a = -a; }
    b = static_cast<int64_t>(abs_b);
}
} // namespace samet

#endif //SAMET_UTILS_HPP
