#include "Assignment.hpp"

#include <algorithm>

namespace samet::sat::internal {
void Assignment::new_var() {
    this->assignment.push_back(Value::NONE);
}

std::size_t Assignment::var_count() const {
    return assignment.size();
}

bool Assignment::has_value(Literal l) const {
    assert(l.var().index < var_count());
    return assignment[l.var().index] != Value::NONE;
}

bool Assignment::is_true(Literal l) const {
    assert(l.var().index < var_count());
    auto const value = assignment[l.var().index];
    return (value == Value::TRUE and not l.is_negated()) or (value == Value::FALSE and l.is_negated());
}

bool Assignment::is_false(Literal l) const {
    assert(l.var().index < var_count());
    auto const value = assignment[l.var().index];
    return (value == Value::TRUE and l.is_negated()) or (value == Value::FALSE and not l.is_negated());
}

void Assignment::set(Literal l) {
    assert(l.var().index < var_count());
    assignment[l.var().index] = l.is_negated() ? Value::FALSE : Value::TRUE;
}

void Assignment::unset(Literal l) {
    assert(l.var().index < var_count());
    assignment[l.var().index] = Value::NONE;
}

std::optional<Variable> Assignment::get_unassigned() const {
    auto it = std::find(assignment.begin(), assignment.end(), Value::NONE);
    return it == assignment.end() ? std::nullopt : std::optional(Variable{static_cast<index_t>(it - assignment.begin())});
}







}