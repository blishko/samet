#ifndef CLAUSEDATABASE_HPP
#define CLAUSEDATABASE_HPP

#include "ClauseAllocator.hpp"

namespace samet::sat::internal::clauses {
class Database {
public:
    void add_input_clause(ClauseRef ref) { input_clauses.push_back(ref); }
    void add_learnt_clause(ClauseRef ref) { learnt_clauses.push_back(ref); }
private:
    std::vector<ClauseRef> input_clauses;
    std::vector<ClauseRef> learnt_clauses;
};
} // namespace samet

#endif //CLAUSEDATABASE_HPP
