#ifndef LARGEINTEGERREF_HPP
#define LARGEINTEGERREF_HPP

#include <cstdint>
#include <vector>

namespace samet {
class LargeInteger;

class LargeIntegerRef {
public:
    static LargeIntegerRef make();
    static LargeIntegerRef make(int64_t);
    ~LargeIntegerRef();

    [[nodiscard]] bool is_even() const;
    [[nodiscard]] bool is_negative() const;
    [[nodiscard]] bool fits_small() const;
    [[nodiscard]] int64_t to_small() const;
    [[nodiscard]] int compare_abs(LargeIntegerRef const & other) const;
    [[nodiscard]] int sign() const;
    [[nodiscard]] uint64_t hash() const;
    [[nodiscard]] uint64_t bit_length() const;

    LargeIntegerRef & operator+=(int64_t);
    LargeIntegerRef & operator+=(LargeIntegerRef const &);

    LargeIntegerRef & operator*=(int64_t);
    LargeIntegerRef & operator*=(LargeIntegerRef const &);

    LargeIntegerRef & operator>>=(uint64_t);
    LargeIntegerRef & operator<<=(uint64_t);

    /// Rounds toward zero and returns the remainder of the absolute value
    uint64_t divide(uint64_t);
    void set_bit(uint64_t);

    LargeIntegerRef(LargeIntegerRef && other)  noexcept : value(other.value) {
        other.value = nullptr;
    }

    LargeIntegerRef(LargeIntegerRef const &);

    LargeIntegerRef & operator=(LargeIntegerRef && other)  noexcept {
        std::swap(value, other.value);
        return *this;
    }

    LargeIntegerRef & operator=(LargeIntegerRef const &);

    void negate();

private:
    explicit LargeIntegerRef(LargeInteger *);
    LargeInteger * value;
};
} // namespace samet
#endif //LARGEINTEGERREF_HPP
