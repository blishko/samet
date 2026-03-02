#ifndef SAMET_DELTA_HPP
#define SAMET_DELTA_HPP

#include <numbers/Rationals.hpp>

namespace samet::smt::arithmetic {

/**
 * Helper to track values in the domain Q_\delta, defined in https://yices.csl.sri.com/papers/sri-csl-06-01.pdf
 * Values are pairs of rationals where the first component is a normal rational value, the second component is
 * a coefficient for the symbolic infinitesimal \delta.
 */
class Delta {
public:
    Delta() : _r(0), _d(0) {}
    explicit Delta(Rational r) : _r(std::move(r)), _d(0) {}
    Delta(Rational r, Rational d) : _r(std::move(r)), _d(std::move(d)) {}
    friend std::strong_ordering operator<=>(const Delta &, const Delta &) = default; // Compares first r, if equal, compares d

    [[nodiscard]] Rational const & r() const { return _r;}
    [[nodiscard]] Rational const & d() const { return _d;}

    Delta & operator+=(Delta const & other);
private:
    Rational _r;
    Rational _d;
};

Delta operator+(Delta const & lhs, Delta const & rhs);
Delta operator-(Delta const & lhs, Delta const & rhs);
Delta operator*(Rational const & r, Delta const & d);
Delta operator/(Delta const & d, Rational const & r);

}

#endif // SAMET_DELTA_HPP
