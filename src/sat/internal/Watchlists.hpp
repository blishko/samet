#ifndef WATCHLISTS_HPP
#define WATCHLISTS_HPP

#include "ClauseAllocator.hpp"

#include <algorithm>
#include <cassert>
#include <type_traits>

namespace samet::sat::internal {

struct Watch {
    clauses::ClauseRef clause_ref;
    Literal blocking_literal;
};

static_assert(std::is_aggregate_v<Watch>, "Watch must be an aggregate type");

class Watchlists {
public:
    void new_var() {
        watches.emplace_back();
        watches.emplace_back();
    }

    void watch(clauses::ClauseRef const clause_ref, Literal const first, Literal const second) {
        assert(watches.size() > std::max(first.index(), second.index()));
        watches[first.index()].emplace_back(Watch{clause_ref, second});
        watches[second.index()].emplace_back(Watch{clause_ref, first});
    }

    /// List of clauses watching for falsification of this literal
    /// This means they contain this literal
    std::vector<Watch> & watched_by(Literal const lit) {
        assert(watches.size() > lit.index());
        return watches[lit.index()];
    }
private:
    std::vector<std::vector<Watch>> watches;
};
}

#endif //WATCHLISTS_HPP
