#ifndef SAMET_FACADE_HPP
#define SAMET_FACADE_HPP

#include <sat/Types.hpp>
#include <terms/TermTypes.hpp>
#include <terms/TermManager.hpp>

#include <memory>

namespace samet::smt::arithmetic {
class Facade {
public:
    Facade(terms::TermManager &);
    ~Facade();
    void declare_atom(terms::term_t t, sat::Literal l);
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace





#endif //SAMET_FACADE_HPP
