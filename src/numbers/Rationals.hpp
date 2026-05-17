#ifndef SAMET_RATIONALS_HPP
#define SAMET_RATIONALS_HPP

#include "Integers.hpp"

#include <cassert>
#include <string>

namespace samet {
class Rational {
public:
    inline Rational(Integer numerator, Integer denominator) : numerator(std::move(numerator)), denominator(std::move(denominator)) {
        assert(denominator > Integer{0});
        normalize();
    }

    explicit Rational(Integer numerator) : numerator(std::move(numerator)), denominator(Integer{1}) {}

    Rational(int64_t numerator, int64_t denominator);
    explicit Rational(int64_t const numerator) : Rational(numerator, 1) {}
    Rational() : Rational(0) {}

    static Rational parse(std::string_view);

    friend std::strong_ordering operator<=>(Rational const &, Rational const &);

    inline bool operator==(Rational const & other) const {
        return this->numerator == other.numerator and this->denominator == other.denominator;
    }

    [[nodiscard]] Integer const & num() const { return numerator; }
    [[nodiscard]] Integer const & den() const { return denominator; }

    [[nodiscard]] int sign() const;

    Rational & operator+=(Rational const &);
    Rational & operator-=(Rational const &);
    Rational & operator*=(Rational const &);
    Rational & operator/=(Rational const &);

    void negate();
    [[nodiscard]] Rational inverse() const;

    static uint64_t hash(Rational const & rational);

    std::string pp() const;
private:
    void normalize();

    Integer numerator;
    Integer denominator;
};

Rational operator+(Rational const & lhs, Rational const & rhs);
Rational operator-(Rational const & lhs, Rational const & rhs);
Rational operator*(Rational const & lhs, Rational const & rhs);
Rational operator/(Rational const & lhs, Rational const & rhs);

Rational operator-(Rational const & r);

bool is_positive(Rational const &);
bool is_negative(Rational const &);
bool is_zero(Rational const &);
bool is_one(Rational const &);
} // samet
#endif // SAMET_RATIONALS_HPP
