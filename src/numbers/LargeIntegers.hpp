#ifndef SAMET_LARGEINTEGERS_HPP
#define SAMET_LARGEINTEGERS_HPP

#include <cstdint>
#include <vector>

namespace samet {

class LargeInteger {
public:
    [[nodiscard]] bool fits_small() const;
    [[nodiscard]] int64_t to_small() const;
    [[nodiscard]] int compare_abs(LargeInteger const & other) const;
    [[nodiscard]] int sign() const;
    [[nodiscard]] uint64_t bit_length() const;
    LargeInteger & operator+=(LargeInteger const & rhs);
    LargeInteger & operator+=(int64_t rhs);
    LargeInteger & operator*=(LargeInteger const & rhs);
    LargeInteger & operator*=(int64_t rhs);

    LargeInteger & operator>>=(uint64_t);
    LargeInteger & operator<<=(uint64_t);

    /// Rounds toward zero and returns the remainder of the absolute value
    uint64_t divide(uint64_t);
    void set_bit(uint64_t);

    [[nodiscard]] bool is_negative() const { return negative; }
    [[nodiscard]] bool is_zero() const;
    [[nodiscard]] bool is_even() const;

    void set(int64_t value);

    static LargeInteger * make();
    static LargeInteger * make(int64_t);
    static void release(LargeInteger *);

    LargeInteger() = default;
    LargeInteger(LargeInteger const &) = delete;
    LargeInteger(LargeInteger &&) = delete;
    LargeInteger & operator=(LargeInteger const &) = delete;
    LargeInteger & operator=(LargeInteger &&) = delete;

    [[nodiscard]] LargeInteger * copy() const;

    [[nodiscard]] uint64_t hash() const;
    void negate();

private:
    void reset_to_zero();

    bool negative = false;
    std::vector<uint64_t> limbs; // least-significant first
};
} // namespace samet

#endif // SAMET_LARGEINTEGERS_HPP
