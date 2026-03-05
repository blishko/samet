#include "Integers.hpp"

#include <cassert>

#define UNIMPLEMENTED throw std::logic_error("Not implemented yet!")

namespace samet {
std::strong_ordering operator<=>(Integer const & lhs, Integer const & rhs) {
    using Small = Integer::Small;
    using Large = LargeIntegerRef;
    auto is_negative = [](Integer const & v) -> bool {
        if (std::holds_alternative<Small>(v.rep)) {
            return std::get<Small>(v.rep).value < 0;
        } else {
            return std::get<Large>(v.rep).is_negative();
        }
    };
    bool const lhs_is_negative = is_negative(lhs);
    bool const rhs_is_negative = is_negative(rhs);
    if (lhs_is_negative != rhs_is_negative) {
        return lhs_is_negative ? std::strong_ordering::less : std::strong_ordering::greater;
    }
    if (std::holds_alternative<Small>(lhs.rep) and std::holds_alternative<Small>(rhs.rep)) {
        return std::get<Small>(lhs.rep).value <=> std::get<Small>(rhs.rep).value;
    }

    if (std::holds_alternative<Small>(lhs.rep)) // same sign, lhs is small, rhs is big
    {
        assert(not std::get<Large>(rhs.rep).fits_small());
        assert(lhs_is_negative == rhs_is_negative);
        // both positive => small < large => lhs < rhs
        // both negative => large < small => rhs < lhs
        return lhs_is_negative ? std::strong_ordering::greater : std::strong_ordering::less;
    }
    if (std::holds_alternative<Small>(rhs.rep)) // same sign, rhs is small, lhs is big
    {
        assert(not std::get<Large>(lhs.rep).fits_small());
        assert(lhs_is_negative == rhs_is_negative);
        // both positive => small < large => rhs < lhs
        // both negative => large < small => lhs < rhs
        return lhs_is_negative ? std::strong_ordering::less : std::strong_ordering::greater;
    }
    // Both large, same sign
    int const cmp = std::get<Large>(lhs.rep).compare_abs(std::get<Large>(rhs.rep));
    if (cmp == 0) { return std::strong_ordering::equal; }
    if (lhs_is_negative) { return cmp < 0 ? std::strong_ordering::greater : std::strong_ordering::less; }
    return cmp < 0 ? std::strong_ordering::less : std::strong_ordering::greater;
}

namespace {
bool will_overflow_add(int64_t const a, int64_t const b) {
    if (b > 0 and a > std::numeric_limits<int64_t>::max() - b) return true;
    if (b < 0 and a < std::numeric_limits<int64_t>::min() - b) return true;
    return false;
}
} // namespace

Integer & Integer::operator+=(Integer const & other) {
    Integer & lhs = *this;
    Integer const & rhs = other;
    if (std::holds_alternative<Small>(lhs.rep) and std::holds_alternative<Small>(rhs.rep)) {
        int64_t const a = std::get<Small>(lhs.rep).value;
        int64_t const b = std::get<Small>(rhs.rep).value;
        if (will_overflow_add(a, b)) {
            lhs.force_large();
            std::get<LargeIntegerRef>(lhs.rep) += b;
        } else {
            std::get<Small>(lhs.rep).value = a + b;
        }
        return lhs;
    }
    lhs.force_large();
    LargeIntegerRef & lhs_large = std::get<LargeIntegerRef>(lhs.rep);
    if (std::holds_alternative<Small>(rhs.rep)) {
        lhs_large += std::get<Small>(rhs.rep).value;
    } else {
        lhs_large += std::get<LargeIntegerRef>(rhs.rep);
    }
    if (lhs_large.fits_small()) { UNIMPLEMENTED; }
    return lhs;
}

Integer Integer::operator+(Integer const & rhs) const {
    Integer res = *this;
    res += rhs;
    return res;
}

Integer & Integer::operator*=(Integer const & other) {
    UNIMPLEMENTED;
}

Integer Integer::operator*(Integer const & rhs) const {
    Integer res = *this;
    res *= rhs;
    return res;
}

void Integer::force_large() {
    if (std::holds_alternative<LargeIntegerRef>(rep)) { return; }
    Small const & small = std::get<Small>(rep);
    rep = LargeIntegerRef::make(small.value);
}

bool Integer::isZero() const {
    return std::holds_alternative<Small>(rep) and std::get<Small>(rep).value == 0;
}

bool Integer::isOne() const {
    return std::holds_alternative<Small>(rep) and std::get<Small>(rep).value == 1;
}

uint64_t Integer::hash() const {
    // Example for simple limb-based hash
    if (std::holds_alternative<Small>(rep)) {
        return std::hash<int64_t>()(std::get<Small>(rep).value);
    } else {
        auto const & large = std::get<LargeIntegerRef>(rep);
        return large.hash();
    }
}


} // namespace samet
