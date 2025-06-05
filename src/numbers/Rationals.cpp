#include "Rationals.hpp"

#include <cassert>
#include <numeric>

#define UNIMPLEMENTED throw std::logic_error("Not implemented yet!")

namespace samet {

Rational::Rational(int64_t const numerator, int64_t const denominator) {
    assert(denominator > 0);
    if (denominator == 1) {
        this->numerator = Integer(numerator);
        this->denominator = Integer(denominator);
        return;
    }
    if (numerator == 0) {
        this->numerator = Integer(0);
        this->denominator = Integer(1);
        return;
    }
    auto to_unsigned = [](int64_t const x) -> uint64_t {
        return x == std::numeric_limits<int64_t>::min() ? static_cast<uint64_t>(INT64_MAX) + 1ull : static_cast<uint64_t>(std::abs(x));
    };
    uint64_t abs_num = to_unsigned(numerator);
    uint64_t abs_den = to_unsigned(denominator);
    uint64_t const gcd = std::gcd(abs_num, abs_den);
    abs_num /= gcd;
    abs_den /= gcd;
    this->numerator = Integer(abs_num);
    this->denominator = Integer(abs_den);
}

void Rational::normalize() {
    if (denominator.isOne()) { return; }
    if (numerator.isZero()) {
        denominator = Integer(1);
        return;
    }
    UNIMPLEMENTED;
}
}

