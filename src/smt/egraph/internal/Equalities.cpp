#include "Equalities.hpp"

#include <cassert>

namespace samet::smt::egraph {

std::optional<EqualityRecord> Equalities::get_next_to_propagate() {
    assert(propagation_pointer <= stack_of_equalities.size());
    if (propagation_pointer == stack_of_equalities.size()) { return std::nullopt; }
    return stack_of_equalities[propagation_pointer++];
}


} // namespace
