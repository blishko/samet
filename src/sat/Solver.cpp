#include "Solver.hpp"

#include <sat/Formatting.hpp>
#include <sat/internal/Context.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <format>
#include <stdexcept>

namespace samet::sat {

namespace {
void validate_model(std::vector<Clause> const & clauses, std::vector<Literal> const & model) {
    auto const is_true = [&](Literal const l) {
        VERIFY(l.var().index < model.size());
        return model[l.var().index] == l;
    };
    for (auto const & clause : clauses) {
        if (std::ranges::none_of(clause, is_true)) {
            throw std::logic_error(std::format("The model does not satisfy the clause {}", clause));
        }
    }
}
} // namespace

struct ExternalSolver::Impl {
public:
    explicit Impl(SolverOptions const options) : options(options) {}
    Result check(std::vector<Clause> const & clauses);
    [[nodiscard]] std::optional<std::vector<Literal>> get_model() const;
    void connect_external_propagator(ExternalPropagator *);
    void connect_proof_listener(ProofListener & listener) { context.connect_proof_listener(listener); }
    [[nodiscard]] Statistics const & statistics() const { return context.statistics(); }
private:
    SolverOptions options;
    Result last_answer = Result::UNKNOWN;
    internal::Context context;
};

Result ExternalSolver::Impl::check(std::vector<Clause> const & clauses) {
    for (auto const & clause : clauses) {
        auto const res = context.add_original_clause(clause);
        if (res == Result::UNSAT) { return last_answer = Result::UNSAT; }
    }
    last_answer = context.check();
    if (last_answer == Result::SAT and options.validate_model) { validate_model(clauses, get_model().value()); }
    return last_answer;
}

std::optional<std::vector<Literal>> ExternalSolver::Impl::get_model() const {
    if (last_answer != Result::SAT) { return std::nullopt; }
    std::vector<Literal> model;
    model.reserve(context.var_count());
    for (index_t i = 0; i < context.var_count(); ++i) {
        Literal const positive{Variable{i}};
        Literal const lit = context.is_true(positive) ? positive : ~positive;
        VERIFY(context.is_true(lit));
        model.push_back(lit);
    }
    return model;
}

void ExternalSolver::Impl::connect_external_propagator(ExternalPropagator * p) {
    return context.connect_external_propagator(p);
}

ExternalSolver::ExternalSolver(SolverOptions const options) : pimpl(std::make_unique<Impl>(options)) {}

ExternalSolver::~ExternalSolver() = default;

Result ExternalSolver::check(std::vector<Clause> const & clauses) {
    return pimpl->check(clauses);
}

std::optional<std::vector<Literal>> ExternalSolver::get_model() const {
    return pimpl->get_model();
}

void ExternalSolver::connect_external_propagator(ExternalPropagator * p) {
    return pimpl->connect_external_propagator(p);
}

void ExternalSolver::connect_proof_listener(ProofListener & listener) {
    pimpl->connect_proof_listener(listener);
}

ExternalSolver::Statistics const & ExternalSolver::statistics() const {
    return pimpl->statistics();
}

}

