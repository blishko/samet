#ifndef SAMET_LARGEINTEGERS_HPP
#define SAMET_LARGEINTEGERS_HPP

#include <cstdint>
#include <deque>
#include <stack>
#include <vector>

namespace samet {

class LargeInteger {
public:
    bool fits_small() const;
    int compare_abs(LargeInteger const & other) const;
    LargeInteger & operator+=(LargeInteger const & rhs);
    LargeInteger & operator+=(int64_t rhs);

    bool is_negative() const { return negative; }

    void set(int64_t value);

    static LargeInteger * make();
    static LargeInteger * make(int64_t);
    static void release(LargeInteger *);

private:
    bool negative = false;
    std::vector<uint64_t> limbs; // least-significant first
};
} // namespace samet

#endif // SAMET_LARGEINTEGERS_HPP
