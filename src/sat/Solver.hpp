#ifndef SOLVER_HPP
#define SOLVER_HPP

#include "Types.hpp"
#include "ExternalPropagator.hpp"
#include "ProofListener.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace samet::sat {
struct SolverOptions {
    bool validate_model = false; // After SAT, check that the model satisfies the clauses
};

class ExternalSolver {
public:
    /// Counters of the work done by the solver. For a given input and build, they are deterministic.
    struct Statistics {
        std::uint64_t decisions = 0;
        std::uint64_t propagations = 0; // Literals processed by unit propagation
        std::uint64_t conflicts = 0;
        std::uint64_t learnt_literals = 0; // Literals in the clauses learnt from conflicts
        std::uint64_t external_clauses = 0; // Clauses received from the external propagator
        std::uint64_t external_propagations = 0; // Literals assigned as propagated by the external propagator

        /// Calls f(name, value) for each counter
        template<typename F> void for_each(F && f) const {
            f("decisions", decisions);
            f("propagations", propagations);
            f("conflicts", conflicts);
            f("learnt-literals", learnt_literals);
            f("external-clauses", external_clauses);
            f("external-propagations", external_propagations);
        }
        bool operator==(Statistics const &) const = default;
    };

    explicit ExternalSolver(SolverOptions = {});
    ~ExternalSolver();
    /// Throws std::logic_error if validation finds an invalid model
    Result check(std::vector<Clause> const & clauses);
    /// The true literal of each variable, in the order of the variables; nothing unless the last answer was SAT
    [[nodiscard]] std::optional<std::vector<Literal>> get_model() const;
    void connect_external_propagator(ExternalPropagator *);
    /// Adds a listener to the proof. Precondition: the solver has no clauses yet.
    void connect_proof_listener(ProofListener &);
    [[nodiscard]] Statistics const & statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace samet::sat

#endif //SOLVER_HPP
