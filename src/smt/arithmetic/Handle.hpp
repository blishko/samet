#ifndef SAMET_HANDLE_HPP
#define SAMET_HANDLE_HPP

#include <compare>
#include <cstdint>
#include <functional>
#include <limits>

#include <utils/Concepts.hpp>

namespace samet::smt::arithmetic {
class Handle {
public:
    using id_t = std::uint_fast32_t;
    explicit constexpr Handle(id_t const id) noexcept : _id(id) {}
    auto operator<=>(const Handle &) const = default;
    [[nodiscard]] id_t id() const noexcept { return _id; }
private:
    id_t _id{};
};
} // namespace

namespace samet {
template<>
struct Undef<smt::arithmetic::Handle> {
    static constexpr auto value = smt::arithmetic::Handle{std::numeric_limits<std::uint_fast32_t>::max()};
};
} // namespace samet

template<> struct std::hash<samet::smt::arithmetic::Handle> {
    size_t operator()(samet::smt::arithmetic::Handle const h) const noexcept { return std::hash<samet::smt::arithmetic::Handle::id_t>()(h.id()); }
};

#endif // SAMET_HANDLE_HPP
