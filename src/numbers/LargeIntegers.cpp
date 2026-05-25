#include "LargeIntegers.hpp"

#include <numbers/Utils.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <cassert>
#include <stack>

#if defined(__SIZEOF_INT128__)
#else
    static_assert(false, "No support for 128-bit integer types");
#endif

namespace samet {

class Pool {
    std::stack<LargeInteger, std::deque<LargeInteger>> store; // deque ensures stability of pointers
    std::stack<LargeInteger *, std::vector<LargeInteger *>> pool;

public:
    LargeInteger * get();
    void release(LargeInteger *);
};

static thread_local Pool pool;

LargeInteger * Pool::get() {
    LargeInteger * p;
    if (not pool.empty()) {
        p = pool.top();
        pool.pop();
    } else {
        p = &store.emplace();
    }
    return p;
}

void Pool::release(LargeInteger * p) {
    pool.push(p);
}


LargeInteger * LargeInteger::make() {
    return pool.get();
}

LargeInteger * LargeInteger::make(int64_t small_value) {
    auto value = pool.get();
    value->set(small_value);
    return value;
}

LargeInteger * LargeInteger::copy() const {
    auto const clone = LargeInteger::make();
    clone->negative = this->negative;
    clone->limbs = this->limbs;
    return clone;
}


void LargeInteger::release(LargeInteger * value) {
    VERIFY(value);
    pool.release(value);
}

int LargeInteger::compare_abs(LargeInteger const & rhs) const {
    auto const & lhs = *this;
    auto const & a = lhs.limbs;
    auto const & b = rhs.limbs;

    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;

    for (size_t i = a.size(); i-- > 0;) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    return 0;
}

int LargeInteger::sign() const {
    if (limbs.empty()) { return 0; }
    if (negative) { return -1; }
    return 1;
}

uint64_t LargeInteger::bit_length() const {
    if (limbs.empty()) { return 0; }
    return 64u * (limbs.size() - 1) + ::samet::bit_length(limbs.back());
}

void LargeInteger::set(int64_t const value) {
    limbs.clear();
    this->negative = (value < 0);
    if (value == 0) { return; }
    uint64_t const abs_val = absolute_value(value);
    limbs.push_back(abs_val);
}

void LargeInteger::reset_to_zero() {
    limbs.clear();
    negative = false;
}

LargeInteger & LargeInteger::operator+=(int64_t const rhs) {
    if (rhs == 0) { return *this; }

    bool const rhs_negative = rhs < 0;
    uint64_t const abs_rhs = absolute_value(rhs);

    if (limbs.empty()) {
        assert(abs_rhs != 0);
        limbs.push_back(abs_rhs);
        negative = rhs_negative;
        return *this;
    }

    // same sign -> just add magnitude
    if (negative == rhs_negative) {
        uint64_t carry = abs_rhs;
        size_t i = 0;
        while (carry and i < limbs.size()) {
            uint64_t const sum = limbs[i] + carry;
            carry = (sum < limbs[i]) ? 1 : 0;
            limbs[i] = sum;
            ++i;
        }
        if (carry) limbs.push_back(carry);
        return *this;
    }

    // different sign, same magnitude
    if (limbs.size() == 1 and limbs[0] == abs_rhs) {
        limbs.clear();
        negative = false;
        return *this;
    }

    bool const lhs_larger = limbs.size() > 1 or (limbs.size() == 1 and limbs[0] > abs_rhs);
    if (lhs_larger) {
        uint64_t borrow = abs_rhs;
        size_t i = 0;
        while (borrow and i < limbs.size()) {
            uint64_t const current_limb = limbs[i];
            if (current_limb >= borrow) {
                limbs[i] = current_limb - borrow;
                borrow = 0;
            } else {
                limbs[i] = std::numeric_limits<uint64_t>::max() - (borrow - current_limb - 1);
                borrow = 1;
            }
            ++i;
        }

        // Trim leading zeros
        while (not limbs.empty() and limbs.back() == 0) {
            limbs.pop_back();
        }
        return *this;

    } else // value of this < abs_rhs
    {
        assert(limbs.size() == 1 and limbs[0] < abs_rhs);
        limbs[0] = abs_rhs - limbs[0];
        negative = rhs_negative;
        return *this;
    }
}

LargeInteger & LargeInteger::operator+=(LargeInteger const & rhs) {
    VERIFY(not this->is_zero());
    VERIFY(not rhs.is_zero());
    // TODO: Try to unify these branches
    if (negative == rhs.negative) { // Same sign -> addition
        if (rhs.limbs.size() > limbs.size())
            limbs.resize(rhs.limbs.size(), 0);
        __uint128_t carry = 0;

        for (size_t i = 0; i < rhs.limbs.size(); ++i) {
            __uint128_t const cur = static_cast<__uint128_t>(limbs[i]) + static_cast<__uint128_t>(rhs.limbs[i]) + carry;
            limbs[i] = static_cast<uint64_t>(cur);
            carry = cur >> 64;
        }

        for (size_t i = rhs.limbs.size(); carry && i < limbs.size(); ++i) {
            __uint128_t const cur = static_cast<__uint128_t>(limbs[i]) + carry;
            limbs[i] = static_cast<uint64_t>(cur);
            carry = cur >> 64;
        }

        if (carry) { limbs.push_back(static_cast<uint64_t>(carry)); }
        return *this;
    } else { // different signs -> subtraction
        auto const cmp = compare_abs(rhs);
        if (cmp == 0) {
            reset_to_zero();
            return *this;
        }
        auto const & lhs = *this;
        auto [bigger, smaller, result_negative] = [&]() -> std::tuple<LargeInteger const *, LargeInteger const *, bool> {
            return cmp > 0 ? std::make_tuple(&lhs, &rhs, lhs.negative) : std::make_tuple(&rhs, &lhs, rhs.negative);
        }();
        std::vector<uint64_t> res = bigger->limbs;
        uint64_t borrow = 0; // can only be 0 or 1
        for (size_t i = 0; i < res.size(); ++i) {
            auto const a_i = res[i];
            auto const b_i = i < smaller->limbs.size() ? smaller->limbs[i] : 0;
            res[i] = a_i - b_i - borrow;
            borrow = (a_i < b_i) or (a_i == b_i and borrow);
        }
        VERIFY(borrow == 0);
        limbs = std::move(res);
        negative = result_negative;
        while (not limbs.empty() and limbs.back() == 0) { limbs.pop_back(); }

        if (limbs.empty())
            negative = false;
        }
        return *this;
}

LargeInteger & LargeInteger::operator*=(int64_t const rhs) {
    if (rhs == 0 or is_zero()) {
        reset_to_zero();
        return *this;
    }

    bool const rhs_negative = rhs < 0;

    uint64_t const factor = absolute_value(rhs);
    __uint128_t carry = 0;

    for (uint64_t & limb : limbs) {
        __uint128_t const prod = static_cast<__uint128_t>(limb) * factor + carry;
        limb = static_cast<uint64_t>(prod); // Lower 64-bits
        carry = prod >> 64; // Upper 64-bits
    }

    if (carry != 0) {
        limbs.push_back(static_cast<uint64_t>(carry));
    }

    negative ^= rhs_negative;
    VERIFY(not limbs.empty() and limbs.back() != 0);

    return *this;
}

LargeInteger & LargeInteger::operator*=(LargeInteger const & rhs) {
    VERIFY(not this->is_zero());
    VERIFY(not rhs.is_zero());
    VERIFY(limbs.back() != 0);
    VERIFY(rhs.limbs.back() != 0);
    auto const max_limb_count = limbs.size() + rhs.limbs.size();
    decltype(this->limbs) res_limbs(max_limb_count, 0);
    VERIFY(res_limbs.size() == max_limb_count);
    for (size_t i = 0; i < limbs.size(); ++i) {
        __uint128_t carry = 0;
        for (size_t j = 0; j < rhs.limbs.size(); ++j) {
            __uint128_t cur = static_cast<__uint128_t>(limbs[i]) * static_cast<__uint128_t>(rhs.limbs[j])
                + res_limbs[i + j]
                + carry;

            res_limbs[i + j] = static_cast<uint64_t>(cur);
            carry = cur >> 64;
        }
        res_limbs[i + rhs.limbs.size()] += static_cast<uint64_t>(carry);
    }
    limbs = std::move(res_limbs);
    negative ^= rhs.negative;
    while (not limbs.empty() and limbs.back() == 0) { limbs.pop_back(); }
    if (limbs.empty()) {
        negative = false;
    }
    return *this;
}

LargeInteger & LargeInteger::operator>>=(std::uint64_t const shift) {
    std::uint64_t const limb_shift = shift / 64;
    std::uint64_t const bit_shift = shift % 64;
    if (limb_shift >= limbs.size()) {
        reset_to_zero();
        return *this;
    }
    if (limb_shift > 0) {
        using diff_t = decltype(limbs)::difference_type;
        VERIFY(limb_shift <= std::numeric_limits<diff_t>::max());
        limbs.erase(limbs.begin(), limbs.begin() + static_cast<diff_t>(limb_shift));
    }
    if (bit_shift == 0) {
        if (limbs.empty()) { negative = false; }
        return *this;
    }
    std::uint64_t const complement_shift = static_cast<std::uint64_t>(64) - bit_shift;
    for (size_t i = 0; i + 1 < limbs.size(); ++i) {
        limbs[i] = (limbs[i] >> bit_shift) |
                   (limbs[i + 1] << complement_shift);
    }
    limbs.back() >>= bit_shift;
    if (limbs.back() == 0) { limbs.pop_back(); }
    if (limbs.empty()) {
        negative = false;
        return *this;
    }
    VERIFY(limbs.back() != 0);
    return *this;
}

LargeInteger & LargeInteger::operator<<=(std::uint64_t const shift) {
    if (is_zero() or shift == 0) { return *this; }

    uint64_t const limb_shift = shift / 64;
    uint64_t const bit_shift  = shift % 64;
    if (limb_shift > 0) {
        limbs.insert(limbs.begin(), limb_shift, 0);
    }
    if (bit_shift == 0) { return *this; }
    const uint64_t inv_shift = 64 - bit_shift;
    uint64_t carry = 0;
    for (auto & limb : limbs) {
        uint64_t const new_carry = limb >> inv_shift;
        limb = (limb << bit_shift) | carry;
        carry = new_carry;
    }
    if (carry != 0) {
        limbs.push_back(carry);
    }
    VERIFY(not limbs.empty());
    VERIFY(limbs.back() != 0);
    return *this;
}

void LargeInteger::exact_divide(std::uint64_t const divisor) {
    VERIFY(divisor != 0);
    VERIFY(not limbs.empty());

    std::uint64_t rem = 0;
    for (size_t i = limbs.size(); i-- > 0;) {
        __uint128_t const cur = (static_cast<__uint128_t>(rem) << 64) | limbs[i];
        auto const q = static_cast<uint64_t>(cur / divisor);
        rem = static_cast<uint64_t>(cur % divisor);
        limbs[i] = q;
    }
    VERIFY(rem == 0);
    while (not limbs.empty() and limbs.back() == 0) { limbs.pop_back(); }
    if (limbs.empty()) { negative = false; }
}

void LargeInteger::set_bit(uint64_t const bit_index) {
    std::size_t const limb_index = bit_index / 64;
    std::size_t const offset = bit_index % 64;
    while (limbs.size() <= limb_index) { limbs.push_back(0); }
    auto & limb = limbs[limb_index];
    VERIFY((limb & (1ULL << offset)) == 0);
    limb |= (1ULL << offset);
}

bool LargeInteger::fits_small() const {
    if (limbs.empty()) { return true; }
    if (limbs.size() > 1) { return false; }
    uint64_t const x = limbs[0];
    if (not negative) {
        return x <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
    }

    // negative case: allow up to INT64_MIN magnitude
    return x <= static_cast<uint64_t>(1) + static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
}

int64_t LargeInteger::to_small() const {
    if (limbs.empty()) { return 0; }
    VERIFY(limbs.size() == 1);
    uint64_t const x = limbs[0];
    if (not negative) {
        return static_cast<int64_t>(x);
    }
    // Handle INT64_MIN
    if (x == static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + 1) {
        return std::numeric_limits<int64_t>::min();
    }
    return -static_cast<int64_t>(x);
}

bool LargeInteger::is_zero() const {
    return limbs.empty() and not negative;
}

bool LargeInteger::is_even() const {
    return limbs.empty() or (limbs[0] & 1) == 0;
}

void LargeInteger::negate() {
    if (not is_zero()) { negative = not negative; }
}

uint64_t LargeInteger::hash() const {
    std::size_t h = std::hash<bool>()(negative);
    for (auto const & limb : limbs) {
        h ^= std::hash<uint64_t>()(limb) + 0x9e3779b9 + (h << 6) + (h >> 2); // boost-like combine
    }
    return h;
}


} // namespace samet
