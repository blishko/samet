#ifndef LARGEINTEGERREF_HPP
#define LARGEINTEGERREF_HPP

#include <vector>

namespace samet {
class LargeInteger;

class LargeIntegerRef {
public:
    static LargeIntegerRef make();
    static LargeIntegerRef make(int64_t);
    ~LargeIntegerRef();

    bool is_negative() const;
    bool fits_small() const;
    int compare_abs(LargeIntegerRef const & other) const;
    uint64_t hash() const;


    LargeIntegerRef & operator+=(int64_t);
    LargeIntegerRef & operator+=(LargeIntegerRef const &);

    LargeIntegerRef(LargeIntegerRef && other)  noexcept : value(other.value) {
        other.value = nullptr;
    }

    LargeIntegerRef(LargeIntegerRef const &);;

    LargeIntegerRef & operator=(LargeIntegerRef && other)  noexcept {
        std::swap(value, other.value);
        return *this;
    }

    LargeIntegerRef & operator=(LargeIntegerRef const &) = delete;

private:
    explicit LargeIntegerRef(LargeInteger *);
    LargeInteger * value;
};
} // namespace samet
#endif //LARGEINTEGERREF_HPP
