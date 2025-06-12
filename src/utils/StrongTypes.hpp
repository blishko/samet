#ifndef STRONGTYPES_HPP
#define STRONGTYPES_HPP

#include <utility>

namespace samet {

template <typename T, typename Derived>
struct StrongType {
    T value;

    explicit constexpr StrongType(T const & v) : value(v) {}
    explicit constexpr StrongType(T && v) : value(std::move(v)) {}
};
} // namespace samet

#endif //STRONGTYPES_HPP
