#include "Solver.hpp"

#include <sat/Formatting.hpp>
#include <sat/internal/Context.hpp>

#include <algorithm>
#include <format>
#include <stdexcept>

namespace samet::sat {

struct ExternalSolver::Impl {
public:
    explicit Impl(SolverOptions const options) : options(options) {}
    Result check(std::vector<Clause> const & clauses);
    void connect_external_propagator(ExternalPropagator *);
    [[nodiscard]] Statistics const & statistics() const { return context.statistics(); }
private:
    void validate_model(std::vector<Clause> const & clauses) const;

    SolverOptions options;
    internal::Context context;
};

Result ExternalSolver::Impl::check(std::vector<Clause> const & clauses) {
    for (auto const & clause : clauses) {
        auto const res = context.add_original_clause(clause);
        if (res == Result::UNSAT) { return Result::UNSAT; }
    }
    auto const res = context.check();
    if (res == Result::SAT and options.validate_model) { validate_model(clauses); }
    return res;
}

void ExternalSolver::Impl::validate_model(std::vector<Clause> const & clauses) const {
    for (auto const & clause : clauses) {
        if (std::ranges::none_of(clause, [this](Literal const l) { return context.is_true(l); })) {
            throw std::logic_error(std::format("The model does not satisfy the clause {}", clause));
        }
    }
}

void ExternalSolver::Impl::connect_external_propagator(ExternalPropagator * p) {
    return context.connect_external_propagator(p);
}

ExternalSolver::ExternalSolver(SolverOptions const options) : pimpl(std::make_unique<Impl>(options)) {}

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

