#include "Solver.hpp"

#include <sat/internal/Context.hpp>

namespace samet::sat {

struct ExternalSolver::Impl {
public:
    Result check(std::vector<Clause> const & clauses);
    void connect_external_propagator(ExternalPropagator *);
    [[nodiscard]] Statistics const & statistics() const { return context.statistics(); }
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

void ExternalSolver::Impl::connect_external_propagator(ExternalPropagator * p) {
    return context.connect_external_propagator(p);
}

ExternalSolver::ExternalSolver() : pimpl(std::make_unique<Impl>()) {}

ExternalSolver::~ExternalSolver() = default;

Result ExternalSolver::check(std::vector<Clause> const & clauses) {
    return pimpl->check(clauses);
}

void ExternalSolver::connect_external_propagator(ExternalPropagator * p) {
    return pimpl->connect_external_propagator(p);
}

ExternalSolver::Statistics const & ExternalSolver::statistics() const {
    return pimpl->statistics();
}

}

