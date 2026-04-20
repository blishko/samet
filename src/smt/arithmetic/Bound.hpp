
#ifndef SAMET_BOUND_HPP
#define SAMET_BOUND_HPP

#include <smt/arithmetic/Handle.hpp>

#include <numbers/Rationals.hpp>
#include <utils/Todo.hpp>

namespace samet::smt::arithmetic {

enum class BoundType : char {LOWER, UPPER};
enum class BoundStrictness : char {NONSTRICT, STRICT};

struct Bound {
    BoundType const type;
    BoundStrictness const strictness;
    Rational const value;
    [[nodiscard]] bool is_stronger_than(Bound const & other) const { TODO; };
    [[nodiscard]] bool is_strict() const { return strictness == BoundStrictness::STRICT; }
    [[nodiscard]] bool is_lower() const { return type == BoundType::LOWER; }
};

struct OwnedBound {
    Handle handle;
    Bound b;
};
} // namespace
#endif //SAMET_BOUND_HPP
