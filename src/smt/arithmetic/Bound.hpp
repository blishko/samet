
#ifndef SAMET_BOUND_HPP
#define SAMET_BOUND_HPP

#include <smt/arithmetic/Handle.hpp>

#include <numbers/Rationals.hpp>
#include <utils/Todo.hpp>

#include <format>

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

inline bool operator==(Bound const & b1, Bound const & b2) {
    return b1.type == b2.type and b1.strictness == b2.strictness and b1.value == b2.value;
}

struct OwnedBound {
    Handle handle;
    Bound b;
};

inline bool operator==(OwnedBound b1, OwnedBound b2) {
    return b1.handle == b2.handle and b1.b == b2.b;
}

} // namespace samet::smt::arithmetic

template <>
struct std::formatter<samet::smt::arithmetic::OwnedBound> {
    constexpr auto parse(std::format_parse_context& ctx) {
        return ctx.begin();
    }

    template <typename FormatContext>
    auto format(samet::smt::arithmetic::OwnedBound const & ob, FormatContext& ctx) const {
        return std::format_to(
            ctx.out(),
            "h{} {})",
            ob.handle,
            ob.b
        );
    }
};

template <>
struct std::formatter<samet::smt::arithmetic::Bound> {
    constexpr auto parse(std::format_parse_context & ctx) {
        return ctx.begin();
    }

    template <typename FormatContext>
    auto format(samet::smt::arithmetic::Bound const & b, FormatContext & ctx) const {
        auto op = [&] {
            if (b.is_lower()) {
                return b.is_strict() ? ">" : ">=";
            }
            return b.is_strict() ? "<" : "<=";
        }();
        return std::format_to(
            ctx.out(),
            "{} {})",
            op,
            b.value.pp()
        );
    }
};
#endif //SAMET_BOUND_HPP
