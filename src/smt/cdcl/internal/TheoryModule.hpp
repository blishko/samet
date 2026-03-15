#ifndef SAMET_THEORYMODULE_HPP
#define SAMET_THEORYMODULE_HPP

#include <sat/Types.hpp>
#include <terms/TermTypes.hpp>

namespace samet::smt::cdcl::internal {
class TheoryModule {
public:
    void declare_atom(terms::term_t, sat::Literal);
};
} // namespace


#endif // SAMET_THEORYMODULE_HPP
