#ifndef SAMET_PREPROCESSOR_HPP
#define SAMET_PREPROCESSOR_HPP

#include <terms/TermManager.hpp>

namespace samet::smt::preprocessing {

class Preprocessor {
public:
    explicit Preprocessor(terms::TermManager & tm) : tm(tm) {}

    std::vector<terms::term_t> rewrite(std::vector<terms::term_t> const &);
private:
    terms::TermManager & tm;
};

} // namespace samet::smt::preprocessing

#endif //SAMET_PREPROCESSOR_HPP
