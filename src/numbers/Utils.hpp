#ifndef SAMET_UTILS_HPP
#define SAMET_UTILS_HPP

#include <utils/Macros.hpp>

#include <bit>
#include <numeric>

namespace samet {

inline uint64_t absolute_value(int64_t const v) {
    return v == std::numeric_limits<int64_t>::min() ? (static_cast<uint64_t>(1) << 63) : static_cast<uint64_t>(std::abs(v));
}

inline std::uint64_t bit_length(uint64_t const v) {
    return 64u - std::countl_zero(v);
}

inline void reduce_by_gcd(int64_t & a, int64_t & b) {
    VERIFY(b > 0);
    bool const a_is_negative = a < 0;
    uint64_t abs_a = absolute_value(a);
    uint64_t abs_b = absolute_value(b);
    uint64_t const gcd = std::gcd(abs_a, abs_b);
    abs_a /= gcd;
    abs_b /= gcd;

    if (abs_a <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
        a = static_cast<int64_t>(abs_a);
        if (a_is_negative) { a = -a; }
    } else {
        VERIFY(abs_a == static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + static_cast<uint64_t>(1));
        VERIFY(a_is_negative);
        a = std::numeric_limits<int64_t>::min();
    }
    VERIFY(abs_b <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()));
    b = static_cast<int64_t>(abs_b);
}
} // namespace samet

#endif //SAMET_UTILS_HPP
