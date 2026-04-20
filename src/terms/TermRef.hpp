
#ifndef SAMET_TERMREF_HPP
#define SAMET_TERMREF_HPP

#include <terms/TermTypes.hpp>

#include <string>

namespace samet::terms {

class TermManager;

/**
 * A wrapper for a term handle that knows the owning term manager.
 */
class TermRef {
public:
    TermRef(TermManager & tm, term_t const t) : tm(tm), t(t) {}
    std::string pp();

    [[nodiscard]] TermManager & manager() const { return tm; }
    [[nodiscard]] term_t term() const { return t; }

private:
    TermManager & tm;
    term_t t;
};
}

#endif //SAMET_TERMREF_HPP
