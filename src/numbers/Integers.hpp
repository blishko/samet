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
    static Integer parse(std::string_view);
    explicit Integer(int64_t const value) : rep{Small{value}} {}
    Integer() : Integer(0) {}

    // Arithmetic operations
    Integer & operator+=(Integer const &);
    Integer & operator-=(Integer const &);
    Integer & operator*=(Integer const &);
    Integer operator-() const;
    Integer operator+(Integer const &) const;
    Integer operator-(Integer const &) const;
    Integer operator*(Integer const &) const;

    void negate();

    // Comparison
    friend std::strong_ordering operator<=>(Integer const & lhs, Integer const & rhs);
    friend bool operator==(Integer const & lhs, Integer const & rhs) {
        return lhs <=> rhs == std::strong_ordering::equal;
    }

    // helpers
    [[nodiscard]] bool is_zero() const;
    [[nodiscard]] bool is_one() const;

    [[nodiscard]] int sign() const;
    [[nodiscard]] bool is_negative() const;
    [[nodiscard]] bool is_positive() const;

    uint64_t hash() const;

    std::string pp() const;

    // friends
    friend Integer gcd(Integer const & a, Integer const & b);
    friend Integer abs(Integer const & a);
    friend void reduce_by_gcd(Integer & a, Integer & b);

private:
    void force_large();

    /// Internal representation
    struct Small {
        int64_t value;
    };

    [[nodiscard]] Small const * try_as_small() const;
    [[nodiscard]] Small * try_as_small();

    std::variant<Small, LargeIntegerRef> rep;
};

Integer gcd(Integer const & a, Integer const & b);
Integer abs(Integer const & a);
void reduce_by_gcd(Integer & a, Integer & b);
} // namespace samet

#endif // SAMET_INTEGERS_HPP
