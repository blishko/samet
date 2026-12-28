#include "Model.hpp"

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <utility>
#include <vector>

namespace samet::smt {

using namespace samet::terms;

namespace {
bool is_value_of_type(TermManager const & tm, term_t const value, type_t const type) {
    auto const kind = tm.get_kind(value);
    return (kind == Kind::CONSTANT_TERM or kind == Kind::ARITH_CONSTANT) and tm.get_type(value) == type;
}
} // namespace

term_t default_value(TermManager & tm, type_t const type) {
    if (type == type_t::bool_type()) {
        return tm.get_false_term();
    } else if (type == type_t::real_type()) {
        return tm.mk_rational_constant(0);
    } else {
        TODO;
    }
}

Model::Model(TermManager & tm, Values variable_values, UnknownVariableTreatment const unknown_variable_treatment)
    : tm(tm), values(std::move(variable_values)), unknown_variable_treatment(unknown_variable_treatment) {
    for (auto const & [var, value] : values) {
        VERIFY(not is_negated(var) and tm.is_uninterpreted_constant(var));
        VERIFY(is_value_of_type(tm, value, tm.get_type(var)));
    }
}

std::optional<term_t> Model::known_value(term_t const term) const {
    auto const it = values.find(positive_term(term));
    if (it == values.end()) { return std::nullopt; }
    return is_negated(term) ? opposite_term(it->second) : it->second;
}

std::optional<term_t> Model::evaluate(term_t const root) {
    std::vector<term_t> to_evaluate{positive_term(root)};
    std::vector<term_t> args;
    while (not to_evaluate.empty()) {
        term_t const term = to_evaluate.back();
        if (known_value(term)) {
            to_evaluate.pop_back();
            continue;
        }
        args.clear();
        for (term_t const arg : tm.get_args(term)) {
            if (auto const value = known_value(arg)) {
                args.push_back(*value);
            } else {
                to_evaluate.push_back(positive_term(arg));
            }
        }
        if (to_evaluate.back() != term) { continue; }
        term_t value = term; // A constant is its own value
        if (tm.is_uninterpreted(term)) {
            if (unknown_variable_treatment == UnknownVariableTreatment::REJECT) { return std::nullopt; }
            value = default_value(tm, tm.get_type(term));
        } else if (not args.empty()) {
            value = tm.mk_term(tm.get_kind(term), args);
        }
        VERIFY(is_value_of_type(tm, value, tm.get_type(term)));
        values.emplace(term, value);
    }
    auto const root_value = known_value(root);
    VERIFY(root_value.has_value());
    return root_value;
}

} // namespace samet::smt
