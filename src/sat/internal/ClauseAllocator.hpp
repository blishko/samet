#ifndef CLAUSEALLOCATOR_HPP
#define CLAUSEALLOCATOR_HPP

#include <sat/Types.hpp>

#include <cassert>
#include <cstdint>

namespace samet::sat::internal::clauses {

struct ClauseRef {
    uint32_t offset;
    auto operator<=>(const ClauseRef &) const = default;
};

class Allocator {
public:
    ClauseRef allocate_clause(Clause clause) {
        uint32_t const index = clauses.size();
        clauses.push_back(std::move(clause));
        return ClauseRef{index};
    }

    void deallocate_clause(ClauseRef);

    [[nodiscard]] Clause & get(ClauseRef const cref) { assert(clauses.size() > cref.offset); return clauses[cref.offset]; }
    [[nodiscard]] Clause const & get(ClauseRef const cref) const { assert(clauses.size() > cref.offset); return clauses[cref.offset]; }
private:
    std::vector<Clause> clauses;
};

}

#endif //CLAUSEALLOCATOR_HPP
