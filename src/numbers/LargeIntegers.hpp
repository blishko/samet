#ifndef SAMET_LARGEINTEGERS_HPP
#define SAMET_LARGEINTEGERS_HPP

#include <cstdint>
#include <vector>

namespace samet {

class LargeInteger {
public:
    [[nodiscard]] bool fits_small() const;
    [[nodiscard]] int compare_abs(LargeInteger const & other) const;
    LargeInteger & operator+=(LargeInteger const & rhs);
    LargeInteger & operator+=(int64_t rhs);

    [[nodiscard]] bool is_negative() const { return negative; }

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

    uint64_t hash() const;

private:
    bool negative = false;
    std::vector<uint64_t> limbs; // least-significant first
};
} // namespace samet

#endif // SAMET_LARGEINTEGERS_HPP
