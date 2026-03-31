#ifndef SAMET_THEORYMODULE_HPP
#define SAMET_THEORYMODULE_HPP

#include <sat/Types.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <memory>

namespace samet::smt::cdcl::internal {
class TheoryModule {
public:
    TheoryModule(terms::TermManager & tm);
    ~TheoryModule();
    void declare_atom(terms::term_t, sat::Literal);
    void new_variable(terms::term_t);
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace


#endif // SAMET_THEORYMODULE_HPP
