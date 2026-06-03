#ifndef CLAUSEDATABASE_HPP
#define CLAUSEDATABASE_HPP

#include "ClauseAllocator.hpp"

namespace samet::sat::internal::clauses {
enum struct ClauseTag {ORIGINAL, LEARNT};

class Database {
public:
    void add_clause(ClauseRef const ref, ClauseTag const tag) {
        switch (tag) {
            case ClauseTag::ORIGINAL:
                input_clauses.push_back(ref);
                break;
            case ClauseTag::LEARNT:
                learnt_clauses.push_back(ref);
                break;
        }
    }

    template<typename Pred>
    void delete_clauses(Pred p) {
        std::erase_if(learnt_clauses, p);
        std::erase_if(input_clauses, p);
    }
private:
    std::vector<ClauseRef> input_clauses;
    std::vector<ClauseRef> learnt_clauses;
};
} // namespace samet

#endif //CLAUSEDATABASE_HPP
