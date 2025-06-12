#include "Solver.hpp"

#include <sat/internal/Context.hpp>

namespace samet::sat {

struct ExternalSolver::Impl {
public:
    Result check(std::vector<Clause> const & clauses);
private:
    internal::Context context;
};

Result ExternalSolver::Impl::check(std::vector<Clause> const & clauses) {
    for (auto const & clause : clauses) {
        auto const res = context.add_original_clause(clause);
        if (res == Result::UNSAT) { return Result::UNSAT; }
    }
    return context.check();
}


ExternalSolver::ExternalSolver() : pimpl(std::make_unique<Impl>()) {}

ExternalSolver::~ExternalSolver() = default;

Result ExternalSolver::check(std::vector<Clause> const & clauses) {
    return pimpl->check(clauses);
}

}

