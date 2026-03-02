#include "LargeIntegers.hpp"

#include <utils/Todo.hpp>

#include <cassert>
#include <stack>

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
    assert(value);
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

void LargeInteger::set(int64_t const value) {
    limbs.clear();
    this->negative = (value < 0);
    if (value == 0) { return; }
    uint64_t const absolute_value = value == std::numeric_limits<int64_t>::min()
                                        ? (static_cast<uint64_t>(1) << 63)
                                        : static_cast<uint64_t>(value < 0 ? -value : value);
    limbs.push_back(absolute_value);
}

LargeInteger & LargeInteger::operator+=(int64_t const rhs) {
    if (rhs == 0) { return *this; }

    bool const rhs_negative = rhs < 0;
    uint64_t const abs_rhs = rhs == INT64_MIN ? static_cast<uint64_t>(1) << 63 : (rhs_negative ? -rhs : rhs);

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
    TODO;
}

LargeInteger & LargeInteger::operator*=(int64_t rhs) {
    TODO;
}

LargeInteger & LargeInteger::operator*=(LargeInteger const & rhs) {
    TODO;
}

bool LargeInteger::fits_small() const {
    TODO;
}

int64_t LargeInteger::to_small() const {
    TODO;
}

bool LargeInteger::is_zero() const {
    return limbs.empty() and not negative;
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
