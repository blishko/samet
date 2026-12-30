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

term_t BooleanModule::get_term(sat::Literal const l) const {
    VERIFY(l.var().index < sat_var_to_term.size());
    term_t const term = sat_var_to_term[l.var().index];
    return l.is_negated() ? opposite_term(term) : term;
}

sat::Literal BooleanModule::new_bool_term(term_t const t) {
    term_t const pt = positive_term(t);
    assert(not term_to_sat_var.contains(pt));
    sat::Variable var {.index = static_cast<sat::index_t>(sat_var_to_term.size())};
    auto [_, inserted] = term_to_sat_var.insert({pt, var});
    VERIFY(inserted);
    sat_var_to_term.push_back(pt);
    sat::Literal const l = {var, t == pt ? sat::Sign::POSITIVE : sat::Sign::NEGATIVE};
    return l;
}

sat::Literal BooleanModule::get_or_create_sat_literal(term_t const t) {
    term_t const pt = positive_term(t);
    sat::Variable var {.index = static_cast<sat::index_t>(sat_var_to_term.size())};
    auto [it, inserted] = term_to_sat_var.insert({pt, var});
    if (inserted) {
        sat_var_to_term.push_back(pt);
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

void BooleanModule::connect_proof_listener(sat::ProofListener & listener) {
    solver.connect_proof_listener(listener);
}

std::optional<Model::Values> BooleanModule::get_variable_values(TermManager const & tm) const {
    auto const sat_model = solver.get_model();
    if (not sat_model) { return std::nullopt; }
    Model::Values values;
    for (auto const & [term, var] : term_to_sat_var) {
        if (not tm.is_uninterpreted_constant(term)) { continue; } // A model needs only the values of variables
        VERIFY(var.index < sat_model->size());
        values.emplace(term, (*sat_model)[var.index].is_negated() ? tm.get_false_term() : tm.get_true_term());
    }
    return values;
}

void BooleanModule::collect_statistics(std::vector<Statistic> & out) const {
    collect(out, "sat", solver.statistics());
}

} // namespace