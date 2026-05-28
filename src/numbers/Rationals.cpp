#include "Rationals.hpp"

#include <numbers/Utils.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <cassert>
#include <numeric>


namespace samet {

Rational::Rational(Integer numerator, Integer denominator) : numerator(std::move(numerator)), denominator(std::move(denominator)) {
    VERIFY(this->denominator.is_positive());
    normalize();
}

Rational::Rational(int64_t numerator, int64_t denominator) {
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
    reduce_by_gcd(numerator, denominator);
    this->numerator = Integer(numerator);
    this->denominator = Integer(denominator);
}

void Rational::normalize() {
    if (denominator.is_one()) { return; }
    if (numerator.is_zero()) {
        denominator = Integer(1);
        return;
    }
    if (denominator.is_negative()) {
        denominator.negate();
        numerator.negate();
    }
    reduce_by_gcd(numerator, denominator);
}

uint64_t Rational::hash(Rational const & rational) {
    uint64_t const h1 = rational.numerator.hash();
    uint64_t const h2 = rational.denominator.hash();

    // Combine hashes — similar to boost::hash_combine
    return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2));
}

std::strong_ordering operator<=>(Rational const & lhs, Rational const & rhs) {
    auto const denominator_cmp = lhs.denominator <=> rhs.denominator;
    if (denominator_cmp == 0) {
        return lhs.numerator <=> rhs.numerator;
    }
    return (lhs.numerator * rhs.denominator) <=> (rhs.numerator * lhs.denominator);
}

Rational operator+(Rational const & lhs, Rational const & rhs) {
    Rational res = lhs;
    res += rhs;
    return res;
}

Rational operator-(Rational const & lhs, Rational const & rhs) {
    Rational res = lhs;
    res -= rhs;
    return res;
}

Rational operator*(Rational const & lhs, Rational const & rhs) {
    Rational res = lhs;
    res *= rhs;
    return res;
}

Rational operator/(Rational const & lhs, Rational const & rhs) {
    Rational res = lhs;
    res /= rhs;
    return res;
}

Rational operator-(Rational const & r) {
    Rational res = r;
    res.negate();
    return res;
}

Rational & Rational::operator+=(Rational const & rhs) {
    auto & lhs = *this;
    lhs.numerator = (lhs.numerator * rhs.denominator) + (lhs.denominator * rhs.numerator);
    lhs.denominator *= rhs.denominator;
    normalize();
    return *this;
}

Rational & Rational::operator-=(Rational const & rhs) {
    auto & lhs = *this;
    lhs.numerator = (lhs.numerator * rhs.denominator) - (lhs.denominator * rhs.numerator);
    lhs.denominator *= rhs.denominator;
    normalize();
    return *this;
}

Rational & Rational::operator*=(Rational const & rhs) {
    auto & lhs = *this;
    lhs.numerator *= rhs.numerator;
    lhs.denominator *= rhs.denominator;
    normalize();
    return *this;
}

Rational & Rational::operator/=(Rational const & rhs) {
    auto & lhs = *this;
    lhs.numerator *= rhs.denominator;
    lhs.denominator *= rhs.numerator;
    normalize();
    return *this;
}

void Rational::negate() {
    numerator.negate();
}

Rational Rational::inverse() const {
    assert(denominator.sign() > 0);
    auto const num_sign = numerator.sign();
    assert(num_sign != 0);
    if (num_sign > 0) {
        return Rational{denominator, numerator};
    }
    assert(num_sign < 0);
    return Rational{-denominator, -numerator};
}

int Rational::sign() const {
    assert(denominator.sign() > 0);
    return numerator.sign();
}

bool is_zero(Rational const & r) {
    return r.num().is_zero();
}

bool is_one(Rational const & r) {
    return r.num().is_one() and r.den().is_one();
}

bool is_minus_one(Rational const & r) {
    return r.den().is_one() and r.num().is_minus_one();
}

bool is_positive(Rational const & r) {
    return r.sign() > 0;
}

bool is_negative(Rational const & r) {
    return r.sign() < 0;
}

Rational abs(Rational const & r) {
    return {abs(r.num()), r.den()};
}

std::string Rational::pp() const {
    if (denominator.is_one()) {
        return numerator.pp();
    }
    TODO;
}

Rational Rational::parse(std::string_view const sv) {
    if (sv.empty()) {
        throw std::invalid_argument("Cannot parse rational number from empty string");
    }

    auto dot_position = sv.find('.');
    if (dot_position == std::string_view::npos) {
        Integer n = Integer::parse(sv);
        return {std::move(n), Integer(1)};
    }
    bool const is_negative = sv[0] == '-';

    std::string_view const int_part  = sv.substr(0, dot_position);
    std::string_view const frac_part = sv.substr(dot_position + 1);
    if (frac_part.empty()) {
        throw std::invalid_argument("Missing fractional digits");
    }
    Integer denominator{10};
    for (size_t i = 1; i < frac_part.size(); ++i) {
        denominator *= Integer(10);
    }
    Integer numerator = Integer::parse(int_part);
    if (is_negative) { numerator.negate(); }
    numerator *= denominator;
    numerator += Integer::parse(frac_part);
    if (is_negative) { numerator.negate(); }
    return {std::move(numerator), std::move(denominator)};
}

} // namespace samet

