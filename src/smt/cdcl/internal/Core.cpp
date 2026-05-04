#include "Core.hpp"

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

namespace samet::smt::cdcl::internal {

Result Core::check_sat(std::vector<term_t> const & formulae) {
    internalizer->internalize(formulae);
    for (term_t const fla : formulae) {
        boolean_module->assert_clause(sat::Clause{{boolean_module->get_sat_literal(fla)}});
    }
    return boolean_module->check_sat();
}

void Core::InternalizerAdapter::assert_clause(sat::Clause const & clause) {
    core.boolean_module->assert_clause(clause);
}

sat::Literal Core::InternalizerAdapter::notify_new_theory_atom(term_t const t) {
    assert(core.tm.has_bool_type(t));
    auto const lit = core.boolean_module->new_bool_term(t);
    term_t const pt = terms::positive_term(t);
    VERIFY((t == pt) == (not lit.is_negated()));
    core.theory_module->declare_atom(pt, lit.var());
    return lit;
}

sat::Literal Core::InternalizerAdapter::get_sat_literal(term_t const t) {
    return core.boolean_module->get_sat_literal(t);
}

sat::Literal Core::InternalizerAdapter::notify_new_complex_bool_term(term_t const t) {
    return core.boolean_module->new_bool_term(t);
}

void Core::InternalizerAdapter::notify_new_variable(term_t const t) {
    if (core.tm.has_bool_type(t)) {
        core.boolean_module->new_bool_term(t);
    } else {
        core.theory_module->new_variable(t);
    }
}

} // namespace