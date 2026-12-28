#ifndef SAMET_PREPROCESSOR_HPP
#define SAMET_PREPROCESSOR_HPP

#include <terms/TermManager.hpp>

#include <unordered_map>
#include <vector>

namespace samet::smt::preprocessing {

class Preprocessor {
public:
    explicit Preprocessor(terms::TermManager & tm) : tm(tm) {}

    using Substitutions = std::unordered_map<terms::term_t, terms::term_t>;
    struct Result {
        std::vector<terms::term_t> formulae;
        Substitutions substitutions; // From variables to the constants that replaced them
    };
    [[nodiscard]] Result rewrite(std::vector<terms::term_t>);
private:
    terms::TermManager & tm;
};

} // namespace samet::smt::preprocessing

#endif //SAMET_PREPROCESSOR_HPP
