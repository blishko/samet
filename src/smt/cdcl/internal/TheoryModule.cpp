#include "TheoryModule.hpp"

#include <smt/arithmetic/Facade.hpp>
#include <terms/TermManager.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

namespace samet::smt::cdcl::internal {

using namespace terms;
struct TheoryModule::Impl {
    explicit Impl(TermManager & tm) : tm(tm), arithmetic_solver(std::make_unique<arithmetic::Facade>(tm)) {}
    void declare_atom(term_t, sat::Literal);
    void new_variable(term_t);
    void assert_literal(sat::Literal);
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
    Result check_satisfiability();
private:
    TermManager & tm;
    std::vector<term_t> variables;
    std::unique_ptr<arithmetic::Facade> arithmetic_solver;
};

void TheoryModule::Impl::new_variable(term_t const t) {
    VERIFY(tm.get_kind(t) == Kind::UNINTERPRETED_TERM);
    variables.push_back(t);
}

void TheoryModule::Impl::declare_atom(term_t const t, sat::Literal const l) {
    switch (tm.get_kind(t)) {
        case Kind::ARITH_GE_ATOM:
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM:
            arithmetic_solver->declare_atom(t, l);
            return;
        default:
            TODO;
    }
}

void TheoryModule::Impl::assert_literal(sat::Literal const l) {
    arithmetic_solver->activate_literal(l);
}

void TheoryModule::Impl::make_checkpoint() {
    arithmetic_solver->make_checkpoint();
}

void TheoryModule::Impl::backtrack_to_last_checkpoint() {
    arithmetic_solver->backtrack_to_last_checkpoint();
}

Result TheoryModule::Impl::check_satisfiability() {
    return arithmetic_solver->check_satisfiability();
}

TheoryModule::TheoryModule(TermManager & tm) : pimpl(std::make_unique<Impl>(tm)) {}

TheoryModule::~TheoryModule() = default;

void TheoryModule::declare_atom(terms::term_t t, sat::Literal l) {
    pimpl->declare_atom(t, l);
}

void TheoryModule::new_variable(terms::term_t t) {
    pimpl->new_variable(t);
}

void TheoryModule::assert_literal(sat::Literal const l) {
    pimpl->assert_literal(l);
}

void TheoryModule::make_checkpoint() {
    pimpl->make_checkpoint();
}

void TheoryModule::backtrack_to_last_checkpoint() {
    pimpl->backtrack_to_last_checkpoint();
}

Result TheoryModule::check_satisfiability() {
    return pimpl->check_satisfiability();
}

} // namespace