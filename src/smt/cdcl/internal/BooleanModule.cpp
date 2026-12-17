#include "BooleanModule.hpp"

#include <utils/Macros.hpp>

#include <utility>

namespace samet::smt::cdcl::internal {

using namespace terms;

namespace {
Result as_smt_result(sat::Result const res) {
    switch (res) {
        case sat::Result::SAT:
            return Result::SAT;
        case sat::Result::UNSAT:
            return Result::UNSAT;
        case sat::Result::UNKNOWN:
            return Result::UNKNOWN;
        case sat::Result::ERROR:
            return Result::ERROR;
    }
    std::unreachable();
}
}

void BooleanModule::assert_clause(sat::Clause const & clause) {
    clauses.push_back(clause);
}

sat::Literal BooleanModule::get_sat_literal(term_t const t) {
    term_t const pt = positive_term(t);
    auto const it = term_to_sat_var.find(pt);
    VERIFY(it != term_to_sat_var.end());
    sat::Variable const var = it->second;
    sat::Literal const l = {var, t == pt ? sat::Sign::POSITIVE : sat::Sign::NEGATIVE};
    return l;
}

sat::Literal BooleanModule::new_bool_term(term_t const t) {
    term_t const pt = positive_term(t);
    assert(not term_to_sat_var.contains(pt));
    sat::Variable var {.index = next_free_var_index++};
    auto [_, inserted] = term_to_sat_var.insert({pt, var});
    VERIFY(inserted);
    sat::Literal const l = {var, t == pt ? sat::Sign::POSITIVE : sat::Sign::NEGATIVE};
    return l;
}

sat::Literal BooleanModule::get_or_create_sat_literal(term_t const t) {
    term_t const pt = positive_term(t);
    sat::Variable var {.index = next_free_var_index};
    auto [it, inserted] = term_to_sat_var.insert({pt, var});
    if (inserted) {
        ++next_free_var_index;
    } else {
        var = it->second;
    }
    sat::Literal const l = {var, t == pt ? sat::Sign::POSITIVE : sat::Sign::NEGATIVE};
    return l;
}

Result BooleanModule::check_sat() {
    auto const res = solver.check(clauses);
    return as_smt_result(res);
}

void BooleanModule::set_sat_hook(sat::ExternalPropagator * hook) {
    solver.connect_external_propagator(hook);
}

void BooleanModule::collect_statistics(std::vector<Statistic> & out) const {
    collect(out, "sat", solver.statistics());
}

} // namespace