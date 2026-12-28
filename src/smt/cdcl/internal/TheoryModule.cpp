#include "TheoryModule.hpp"

#include <smt/arithmetic/Facade.hpp>
#include <terms/TermManager.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <unordered_set>

namespace samet::smt::cdcl::internal {

using namespace terms;
struct TheoryModule::Impl {
    explicit Impl(TermManager & tm) : tm(tm), arithmetic_solver(std::make_unique<arithmetic::Facade>(tm)) {}
    void declare_atom(term_t, sat::Variable);
    bool is_declared(sat::Variable) const;
    void new_variable(term_t);
    void assert_literal(sat::Literal);
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
    Result check_satisfiability();
    PartialConflictCheckResult partial_satisfiability_check();
    TheoryModule::Conflict get_conflict();
    std::optional<sat::Literal> decide_polarity(sat::Variable);
    std::optional<sat::Literal> propagate() { return arithmetic_solver->propagate(); }
    [[nodiscard]] std::vector<sat::Literal> explain(sat::Literal const l) const { return arithmetic_solver->explain(l); }
    [[nodiscard]] std::optional<Model::Values> get_variable_values() const {
        return arithmetic_solver->get_variable_values();
    }
    void collect_statistics(std::vector<Statistic> & out) const { arithmetic_solver->collect_statistics(out); }
private:
    TermManager & tm;
    std::vector<term_t> variables;
    std::unique_ptr<arithmetic::Facade> arithmetic_solver;
    std::unordered_set<sat::Variable> declared;
};

void TheoryModule::Impl::new_variable(term_t const t) {
    VERIFY(tm.get_kind(t) == Kind::UNINTERPRETED_TERM);
    variables.push_back(t);
}

bool TheoryModule::Impl::is_declared(sat::Variable const v) const {
    return declared.contains(v);
}

void TheoryModule::Impl::declare_atom(term_t const t, sat::Variable const v) {
    VERIFY(not is_negated(t));
    VERIFY(not declared.contains(v));
    switch (tm.get_kind(t)) {
        case Kind::ARITH_GE_ATOM:
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM:
            arithmetic_solver->declare_atom(t, v);
            break;
        default:
            TODO;
    }
    declared.insert(v);
}

void TheoryModule::Impl::assert_literal(sat::Literal const l) {
    if (not declared.contains(l.var())) { return; }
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

PartialConflictCheckResult TheoryModule::Impl::partial_satisfiability_check() {
    return arithmetic_solver->partial_satisfiability_check();
}

TheoryModule::Conflict TheoryModule::Impl::get_conflict() {
    return arithmetic_solver->get_conflict();
}

std::optional<sat::Literal> TheoryModule::Impl::decide_polarity(sat::Variable const v) {
    if (not declared.contains(v)) { return std::nullopt; }
    return arithmetic_solver->decide_polarity(v);
}

TheoryModule::TheoryModule(TermManager & tm) : pimpl(std::make_unique<Impl>(tm)) {}

TheoryModule::~TheoryModule() = default;

void TheoryModule::declare_atom(term_t const t, sat::Variable const v) {
    VERIFY(not is_negated(t));
    pimpl->declare_atom(t, v);
}

void TheoryModule::new_variable(const term_t t) {
    pimpl->new_variable(t);
}

bool TheoryModule::is_declared(sat::Variable const v) const {
    return pimpl->is_declared(v);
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

PartialConflictCheckResult TheoryModule::partial_satisfiability_check() {
    return pimpl->partial_satisfiability_check();
}

std::optional<sat::Literal> TheoryModule::decide_polarity(sat::Variable const v) {
    return pimpl->decide_polarity(v);
}

TheoryModule::Conflict TheoryModule::get_conflict() {
    return pimpl->get_conflict();
}

std::optional<sat::Literal> TheoryModule::propagate() {
    return pimpl->propagate();
}

std::vector<sat::Literal> TheoryModule::explain(sat::Literal const l) const {
    return pimpl->explain(l);
}

std::optional<Model::Values> TheoryModule::get_variable_values() const {
    return pimpl->get_variable_values();
}

void TheoryModule::collect_statistics(std::vector<Statistic> & out) const {
    pimpl->collect_statistics(out);
}

} // namespace