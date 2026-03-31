#include "TheoryModule.hpp"

#include <terms/TermManager.hpp>

#include <utils/Todo.hpp>

namespace samet::smt::cdcl::internal {

using namespace terms;
struct TheoryModule::Impl {
    explicit Impl(TermManager & tm) : tm(tm) {}
    void declare_atom(terms::term_t, sat::Literal);
    void new_variable(terms::term_t);
private:
    TermManager & tm;
    std::vector<term_t> variables;
};

void TheoryModule::Impl::new_variable(term_t const t) {
    assert(tm.get_kind(t) == Kind::UNINTERPRETED_TERM);
    variables.push_back(t);
}

void TheoryModule::Impl::declare_atom(term_t, sat::Literal) {
    TODO;
}

TheoryModule::TheoryModule(TermManager & tm) : pimpl(std::make_unique<Impl>(tm)) {}

TheoryModule::~TheoryModule() = default;

void TheoryModule::declare_atom(terms::term_t t, sat::Literal l) {
    pimpl->declare_atom(t, l);
}

void TheoryModule::new_variable(terms::term_t t) {
    pimpl->new_variable(t);
}
} // namespace