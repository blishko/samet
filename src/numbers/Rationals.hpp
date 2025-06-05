#ifndef SAMET_RATIONALS_HPP
#define SAMET_RATIONALS_HPP

#include "Integers.hpp"

#include <cassert>

namespace samet {
class Rational {
public:
    inline Rational(Integer numerator, Integer denominator) : numerator(std::move(numerator)), denominator(std::move(denominator)) {
        assert(denominator > Integer{0});
        normalize();
    }

    Rational(int64_t numerator, int64_t denominator);

    inline bool operator==(Rational const & other) const {
        return this->numerator == other.numerator and this->denominator == other.denominator;
    }
private:
    void normalize();

    Integer numerator;
    Integer denominator;
};
} // samet
#endif // SAMET_RATIONALS_HPP
