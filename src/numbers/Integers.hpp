#ifndef SAMET_INTEGERS_HPP
#define SAMET_INTEGERS_HPP

#include "LargeIntegerRef.hpp"

#include <compare>
#include <cstdint>
#include <variant>
#include <vector>

namespace samet {

class Integer {
public:
    explicit Integer(int64_t const value) : rep{Small{value}} {}
    Integer() : Integer(0) {}

    // Arithmetic operations
    Integer & operator+=(Integer const &);
    Integer & operator-=(Integer const &);
    Integer & operator*=(Integer const &);
    Integer operator+(Integer const &) const;
    Integer operator*(Integer const &) const;

    // Comparison
    friend std::strong_ordering operator<=>(Integer const & lhs, Integer const & rhs);
    friend bool operator==(Integer const & lhs, Integer const & rhs) {
        return lhs <=> rhs == std::strong_ordering::equal;
    }

    // helpers
    [[nodiscard]] bool isZero() const;
    [[nodiscard]] bool isOne() const;

    uint64_t hash() const;

private:
    void force_large();

    /// Internal representation
    struct Small {
        int64_t value;
    };

    std::variant<Small, LargeIntegerRef> rep;
};
} // namespace samet

#endif // SAMET_INTEGERS_HPP
