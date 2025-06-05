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
    LargeIntegerRef & operator+=(int64_t);
    LargeIntegerRef & operator+=(LargeIntegerRef const &);

private:
    explicit LargeIntegerRef(LargeInteger *);
    LargeInteger * value;
};
} // namespace samet
#endif //LARGEINTEGERREF_HPP
