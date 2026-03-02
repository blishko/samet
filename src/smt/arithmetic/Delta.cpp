#include "Delta.hpp"

#include <utils/Todo.hpp>
namespace samet::smt::arithmetic {

Delta & Delta::operator+=(Delta const & other) {
    this->_r += other._r;
    this->_d += other._d;
    return *this;
}

Delta operator*(Rational const & r, Delta const & d) {
    return Delta(r * d.r(), r * d.d());
}

Delta operator/(Delta const & d, Rational const & r) {
    return Delta(d.r() / r, d.d() / r);
}

Delta operator-(Delta const & lhs, Delta const & rhs) {
    return Delta(lhs.r() - rhs.r(), lhs.d() - rhs.d());
}

Delta operator+(Delta const & lhs, Delta const & rhs) {
    return Delta(lhs.r() + rhs.r(), lhs.d() + rhs.d());
}

}

