#ifndef EQUALITIES_HPP
#define EQUALITIES_HPP

#include <smt/egraph/Types.hpp>

#include <optional>
#include <vector>

namespace samet::smt::egraph {

struct EqualityRecord {
    occ_t lhs;
    occ_t rhs;
};

/**
 * Contains known equalities asserted to egraph.
 * Keeps track of equalities that still need to be processed.
 */
class Equalities {
public:
    void add(EqualityRecord record) { stack_of_equalities.push_back(std::move(record)); }
    std::optional<EqualityRecord> get_next_to_propagate();
private:
    std::vector<EqualityRecord> stack_of_equalities;
    std::size_t propagation_pointer = 0;
};
} // namespace

#endif //EQUALITIES_HPP
