#include "LargeIntegerRef.hpp"

#include "LargeIntegers.hpp"

namespace samet {

LargeIntegerRef::LargeIntegerRef(LargeInteger * value) : value{value} {}

LargeIntegerRef LargeIntegerRef::make() {
    return LargeIntegerRef{LargeInteger::make()};
}

LargeIntegerRef LargeIntegerRef::make(int64_t const small_value) {
    return LargeIntegerRef{LargeInteger::make(small_value)};
}

 LargeIntegerRef::LargeIntegerRef(LargeIntegerRef const & other) : value(other.value->copy()) {}

LargeIntegerRef & LargeIntegerRef::operator+=(int64_t const small_value) {
    *value += small_value;
    return *this;
}

LargeIntegerRef & LargeIntegerRef::operator+=(LargeIntegerRef const & rhs) {
    *value += *rhs.value;
    return *this;
}

LargeIntegerRef::~LargeIntegerRef() {
    if (value != nullptr) { LargeInteger::release(value); }
}

bool LargeIntegerRef::is_negative() const {
    return value->is_negative();
}

bool LargeIntegerRef::fits_small() const {
    return value->fits_small();
}

int LargeIntegerRef::compare_abs(LargeIntegerRef const & other) const {
    return value->compare_abs(*other.value);
}

uint64_t LargeIntegerRef::hash() const {
    return value->hash();
}


} // namespace samet
