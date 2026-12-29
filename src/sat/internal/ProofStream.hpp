#ifndef SAMET_PROOFSTREAM_HPP
#define SAMET_PROOFSTREAM_HPP

#include "ClauseAllocator.hpp"

#include <sat/ProofListener.hpp>
#include <sat/Types.hpp>

#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace samet::sat::internal {

class Context;

/// Numbers the steps of the proof and sends them to the listeners. Without listeners it does nothing.
class ProofStream {
public:
    explicit ProofStream(Context const & context) : context(context) {}
    /// Precondition: no clause was added or derived yet, because a listener needs all steps
    void connect(ProofListener &);

    [[nodiscard]] bool is_active() const { return not listeners.empty(); }
    void add_input(std::span<Literal const>);
    void add_lemma(std::span<Literal const>);
    /// Adds an antecedent of the clause that is derived next, in the order of resolution.
    /// The unit clauses that resolve away the literals false at level 0 need not be added.
    void resolve_with(clauses::ClauseRef);
    /// Adds the lemma as a step, too
    void resolve_with_lemma(std::span<Literal const>);

    // Each stored clause must be passed to derive_learnt or derive_simplified, because they record which step it is

    /// Derive a clause from the antecedents added since the last derived clause
    void derive_learnt(clauses::ClauseRef);
    void derive_unit(Literal);
    /// Derives a clause from the one of the last step, by removing repeated literals and all literals false at level 0.
    /// Adds no step if nothing was removed, but an empty clause is always derived.
    void derive_simplified(clauses::ClauseRef simplified, std::span<Literal const> given);

    void on_delete(clauses::ClauseRef);
private:
    /// Maps stored clauses, by ClauseRef::offset, or literals, by Literal::index(), to steps
    class Table {
    public:
        void set(std::size_t index, step_t);
        /// Precondition: the index has a step
        [[nodiscard]] step_t get(std::size_t index) const;
    private:
        static constexpr step_t no_step = std::numeric_limits<step_t>::max();
        std::vector<step_t> steps;
    };

    step_t new_step(std::span<Literal const> clause);
    [[nodiscard]] step_t last_step() const { return next_step - 1; }
    void resolve_with(step_t, std::span<Literal const> clause);
    void derive(std::span<Literal const> clause);

    Context const & context;
    std::vector<ProofListener *> listeners;
    step_t next_step = 0;
    Table clause_steps; // The step of each stored clause
    Table unit_steps;   // The step of the unit clause of each literal that has one
    std::vector<step_t> antecedents; // Of the next derived step
    std::vector<step_t> units;       // The antecedents that are unit clauses, maybe repeated
};

} // namespace samet::sat::internal

#endif // SAMET_PROOFSTREAM_HPP
