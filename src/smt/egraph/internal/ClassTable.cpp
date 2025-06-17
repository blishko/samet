#include "ClassTable.hpp"

#include <utils/Macros.hpp>

#include <cassert>

namespace samet::smt::egraph {

bool ClassTable::is_valid(eclass_t const c) const {
    assert(roots.size() == parents.size());
    return c.value < roots.size();
}


eclass_t ClassTable::create_class_for_new_term(eterm_t const t) {
    eclass_t const c{static_cast<eclass_t::value_type>(roots.size())};
    roots.push_back(positive_occurrence(t));
    parents.emplace_back();
    return c;
}

UseVector const & ClassTable::get_parents(eclass_t const c) const {
    assert(is_valid(c));
    return parents[c.value];
}

UseVector & ClassTable::get_parents(eclass_t const c) {
    assert(is_valid(c));
    return parents[c.value];
}

void ClassTable::remove_except(eterm_t t, eclass_t c) {
    TODO;
}


} // namespace