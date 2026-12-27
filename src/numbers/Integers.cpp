#include "Integers.hpp"

#include <numbers/Utils.hpp>

#include <cassert>
#include <format>
#include <numeric>
#include <string>


namespace samet {
std::strong_ordering operator<=>(Integer const & lhs, Integer const & rhs) {
    using Small = Integer::Small;
    using Large = LargeIntegerRef;
    bool const lhs_is_negative = lhs.is_negative();
    bool const rhs_is_negative = rhs.is_negative();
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

bool will_overflow_mul(int64_t const a, int64_t const b) {
    int64_t res;
    return __builtin_mul_overflow(a, b, &res);
}
} // namespace

Integer & Integer::operator+=(Integer const & other) {
    Integer & lhs = *this;
    Integer const & rhs = other;
    bool const is_lhs_small = std::holds_alternative<Small>(lhs.rep);
    bool const is_rhs_small = std::holds_alternative<Small>(rhs.rep);
    if (is_lhs_small and is_rhs_small) {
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
    if (is_lhs_small) {
        int64_t const a = std::get<Small>(lhs.rep).value;
        VERIFY(not is_rhs_small);
        lhs = rhs;
        auto & lhs_large = std::get<LargeIntegerRef>(lhs.rep);
        lhs_large += a;
    } else {
        auto & lhs_large = std::get<LargeIntegerRef>(lhs.rep);
        if (is_rhs_small) {
            lhs_large += std::get<Small>(rhs.rep).value;
        } else {
            lhs_large += std::get<LargeIntegerRef>(rhs.rep);
        }
    }
    auto const & lhs_large = std::get<LargeIntegerRef>(lhs.rep);
    if (lhs_large.fits_small()) {
        int64_t const v = lhs_large.to_small();
        lhs.rep = Small{v};
    }
    return lhs;
}

Integer Integer::operator+(Integer const & rhs) const {
    Integer res = *this;
    res += rhs;
    return res;
}

Integer Integer::operator-(Integer const & rhs) const {
    Integer res = *this;
    res -= rhs;
    return res;
}

Integer Integer::operator-() const {
    Integer res = *this;
    res.negate();
    return res;
}

Integer & Integer::operator-=(Integer const & rhs) {
    Integer neg = -rhs;
    *this += neg;
    return *this;
}

Integer & Integer::operator*=(Integer const & rhs) {
    if (is_zero()) { return *this; }
    auto & lhs = *this;
    if (std::holds_alternative<Small>(lhs.rep) and std::holds_alternative<Small>(rhs.rep)) {
        int64_t a = std::get<Small>(lhs.rep).value;
        int64_t b = std::get<Small>(rhs.rep).value;
        if (will_overflow_mul(a, b)) {
            lhs.force_large();
            std::get<LargeIntegerRef>(lhs.rep) *= b;
        } else {
            std::get<Small>(lhs.rep).value = a * b;
        }
        return lhs;
    }
    lhs.force_large();
    auto & lhs_large = std::get<LargeIntegerRef>(lhs.rep);

    if (std::holds_alternative<Small>(rhs.rep)) {
        lhs_large *= std::get<Small>(rhs.rep).value;
    } else {
        lhs_large *= std::get<LargeIntegerRef>(rhs.rep);
    }

    if (lhs_large.fits_small()) {
        int64_t const v = lhs_large.to_small();
        lhs.rep = Small{v};
    }
    return lhs;
}

Integer Integer::operator*(Integer const & rhs) const {
    Integer res = *this;
    res *= rhs;
    return res;
}

Integer & Integer::operator>>=(std::uint64_t const shift) {
    VERIFY(shift <= std::numeric_limits<int64_t>::max());
    if (std::holds_alternative<Small>(rep)) {
        std::get<Small>(rep).value >>= static_cast<int64_t>(shift);
        return *this;
    }
    std::get<LargeIntegerRef>(rep) >>= shift;
    if (std::get<LargeIntegerRef>(rep).fits_small()) {
        rep = Small{std::get<LargeIntegerRef>(rep).to_small()};
    }
    return *this;
}

Integer & Integer::operator<<=(std::uint64_t const shift) {
    if (shift == 0 or is_zero()) { return *this; }
    if (std::holds_alternative<Small>(rep) and shift < 63) {
        int64_t const v = std::get<Small>(rep).value;
        uint64_t abs_v = absolute_value(v);
        if (abs_v <= (static_cast<uint64_t>(-1) >> (shift + 1))) {
            abs_v <<= shift;
            VERIFY(abs_v <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()));
            std::get<Small>(rep).value = v < 0 ? -static_cast<int64_t>(abs_v) : static_cast<int64_t>(abs_v);
            return *this;
        }
    }
    force_large();
    std::get<LargeIntegerRef>(rep) <<= shift;
    return *this;
}

Integer Integer::operator<<(std::uint64_t const shift) const {
    auto res = *this;
    res <<= shift;
    return res;
}

Integer Integer::operator>>(std::uint64_t const shift) const {
    auto res = *this;
    res >>= shift;
    return res;
}

void Integer::force_large() {
    if (std::holds_alternative<LargeIntegerRef>(rep)) { return; }
    Small const & small = std::get<Small>(rep);
    rep = LargeIntegerRef::make(small.value);
}

void Integer::force_small_if_fits() {
    if (auto const * large = std::get_if<LargeIntegerRef>(&rep)) {
        if (large->fits_small()) {
            rep = Small{large->to_small()};
        }
    }
}

Integer::Small const * Integer::try_as_small() const {
    return std::get_if<Small>(&rep);
}

Integer::Small * Integer::try_as_small() {
    return std::get_if<Small>(&rep);
}

bool Integer::is_zero() const {
    return std::holds_alternative<Small>(rep) and std::get<Small>(rep).value == 0;
}

bool Integer::is_one() const {
    return std::holds_alternative<Small>(rep) and std::get<Small>(rep).value == 1;
}

bool Integer::is_minus_one() const {
    return std::holds_alternative<Small>(rep) and std::get<Small>(rep).value == -1;
}

bool Integer::is_even() const {
    return std::visit([](auto const & v) -> bool {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Small>) {
            return (v.value & 1) == 0;
        } else {
            return v.is_even();
        }
    }, rep);
}

int Integer::sign() const {
    if (is_zero()) { return 0; }
    if (auto * small = try_as_small()) {
        if (small->value > 0) { return 1; }
        assert(small->value < 0);
        return -1;
    }
    assert(std::holds_alternative<LargeIntegerRef>(rep));
    return std::get<LargeIntegerRef>(rep).sign();
}

bool Integer::is_positive() const {
    return sign() > 0;
}

bool Integer::is_negative() const {
    return sign() < 0;
}

void Integer::negate() {
    if (Small * small = try_as_small()) {
        if (small->value != std::numeric_limits<decltype(small->value)>::min()) {
            small->value = -small->value;
            return;
        }
    }
    force_large();
    auto & large = std::get<LargeIntegerRef>(rep);
    large.negate();
    force_small_if_fits(); // 2^63 becomes the minimum of int64_t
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

namespace {
// The number of decimal digits that are read or printed at once
constexpr size_t chunk_size = 18;
constexpr int64_t chunk_scale = 1'000'000'000'000'000'000; // 10^chunk_size
} // namespace

std::string Integer::pp() const {
    if (std::holds_alternative<Small>(rep)) {
        auto val = std::get<Small>(rep).value;
        return std::to_string(val);
    }
    auto rest = std::get<LargeIntegerRef>(rep);
    std::string digits;
    while (not rest.fits_small()) {
        digits = std::format("{:0{}}", rest.divide(chunk_scale), chunk_size) + digits;
    }
    return std::to_string(rest.to_small()) + digits;
}

Integer Integer::parse(std::string_view const sv) {
    if (sv.empty()) {
        throw std::invalid_argument("empty integer string");
    }

    bool negative = false;
    size_t pos = 0;

    if (sv[pos] == '+') {
        ++pos;
    } else if (sv[pos] == '-') {
        negative = true;
        ++pos;
    }

    if (pos == sv.size()) {
        throw std::invalid_argument("sign without digits");
    }

    // Read the digits in chunks that fit into int64_t, whose maximum has 19 digits. Only the first chunk can be
    // shorter, or even empty, and the result is still zero when it is read, so all chunks are scaled the same way.
    Integer result{0};
    size_t chunk_start = pos;
    size_t chunk_end = pos + (sv.size() - pos) % chunk_size;
    while (chunk_start < sv.size()) {
        int64_t chunk = 0;
        for (char const c : sv.substr(chunk_start, chunk_end - chunk_start)) {
            chunk = chunk * 10 + (c - '0');
        }
        result *= Integer(chunk_scale);
        result += Integer(chunk);
        chunk_start = chunk_end;
        chunk_end += chunk_size;
    }

    if (negative) {
        result.negate();
    }
    return result;
}

void Integer::exact_divide(uint64_t const divisor) {
    if (divisor == 1) { return; }
    std::visit([&](auto & v) -> void {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Small>) {
            std::int64_t const val = v.value;
            bool const negative = (val < 0);
            uint64_t const abs_val = absolute_value(val);
            uint64_t const q = abs_val / divisor;
            uint64_t const r = abs_val % divisor;
            VERIFY(r == 0);
            VERIFY(q <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max()));
            int64_t const signed_q = negative ? -static_cast<int64_t>(q) : static_cast<int64_t>(q);
            v.value = signed_q;
        } else {
            uint64_t const r = v.divide(divisor);
            VERIFY(r == 0);
            if (v.fits_small()) {
                rep = Small{v.to_small()};
            }
        }
    }, rep);
}

void Integer::exact_divide(Integer const & divisor) {
    if (auto const small_divisor = divisor.try_as_small()) {
        VERIFY(small_divisor->value > 0);
        exact_divide(static_cast<std::uint64_t>(small_divisor->value));
        return;
    }
    VERIFY(divisor.is_positive());
    bool const dividend_negative = this->is_negative();
    Integer quotient{0};
    Integer remainder = abs(*this);
    std::uint64_t const divisor_bit_length = bit_length(divisor);
    while (remainder >= divisor) {
        std::uint64_t shift = bit_length(remainder) - divisor_bit_length;
        Integer S = divisor << shift;
        if (S > remainder) {
            --shift;
            S >>= 1;
        }
        remainder -= S;
        quotient.set_bit(shift);
    }
    VERIFY(remainder.is_zero());
    if (dividend_negative) {
        quotient.negate();
    }
    *this = std::move(quotient);
    this->force_small_if_fits();
}

void Integer::set_bit(uint64_t const bit_index) {
    VERIFY(not is_negative());
    if (bit_index < 63) {
        if (auto const small = this->try_as_small()) {
            VERIFY((small->value & (static_cast<int64_t>(1) << bit_index)) == 0);
            small->value |= (static_cast<int64_t>(1) << bit_index);
            return;
        }
    }
    force_large();
    std::get<LargeIntegerRef>(rep).set_bit(bit_index);
    VERIFY(not std::get<LargeIntegerRef>(rep).fits_small());
}

Integer gcd(Integer const & a, Integer const & b) {
    if (a.is_zero()) return abs(b);
    if (b.is_zero()) return abs(a);
    if (auto const small_a = a.try_as_small()) {
        if (auto const small_b = b.try_as_small()) {
            return Integer(std::gcd(small_a->value, small_b->value));
        }
    }
    std::uint64_t shift = 0;
    auto c = abs(a);
    auto d = abs(b);
    while (c.is_even() and d.is_even()) {
        c >>= 1;
        d >>= 1;
        VERIFY(shift < std::numeric_limits<uint64_t>::max());
        ++shift;
    }

    while (c.is_even()) {
        c >>= 1;
    }

    do {
        while (d.is_even()) {
            d >>= 1;
        }

        if (c > d) {
            std::swap(c, d);
        }

        d -= c;

    } while (not d.is_zero());

    c <<= shift;
    c.force_small_if_fits();
    return c;
}

Integer abs(Integer const & a) {
    if (a.sign() >= 0) { return a; }
    return -a;
}

void reduce_by_gcd(Integer & a, Integer & b) {
    if (auto const small_a = a.try_as_small()) {
        int64_t & small_a_val = small_a->value;
        if (auto const small_b = b.try_as_small()) {
            int64_t & small_b_val = small_b->value;
            reduce_by_gcd(small_a_val, small_b_val);
            return;
        }
    }
    VERIFY(b.sign() > 0);
    Integer const _gcd = gcd(a, b);
    VERIFY(_gcd.is_positive());
    a.exact_divide(_gcd);
    b.exact_divide(_gcd);
}

std::uint64_t bit_length(Integer const & i) {
    if (auto const small_i = i.try_as_small()) {
        return bit_length(absolute_value(small_i->value));
    }
    return std::get<LargeIntegerRef>(i.rep).bit_length();
}

} // namespace samet
