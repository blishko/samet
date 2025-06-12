#ifndef SOLVER_HPP
#define SOLVER_HPP

#include "Types.hpp"

namespace samet::sat {
class ExternalSolver {
public:
    ExternalSolver();
    ~ExternalSolver();
    Result check(std::vector<Clause> const & clauses);
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace samet::sat

#endif //SOLVER_HPP
