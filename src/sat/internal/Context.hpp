#ifndef CONTEXT_HPP
#define CONTEXT_HPP

#include "Assignment.hpp"
#include "ClauseAllocator.hpp"
#include "ClauseDatabase.hpp"
#include "ConflictAnalysis.hpp"
#include "DecisionHeuristic.hpp"
#include "ExternalPropagatorProxy.hpp"
#include "ImplicationGraph.hpp"
#include "ProofStream.hpp"
#include "Trail.hpp"
#include "Watchlists.hpp"

#include <sat/ExternalPropagator.hpp>
#include <sat/ProofListener.hpp>
#include <sat/Solver.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace samet::sat::internal {

class Context {
public:
    Context();
    Result check();
    Result add_original_clause(Clause const &);
    void connect_external_propagator(ExternalPropagator *);
    void connect_proof_listener(ProofListener & listener) { proof.connect(listener); }

    /// helper methods

    [[nodiscard]] auto const & current_trail() const { return trail.get_trail(); }
    [[nodiscard]] std::size_t var_count() const { return assignment.var_count(); }
    [[nodiscard]] bool is_true(Literal lit) const { return assignment.is_true(lit); }
    [[nodiscard]] dec_lev_t current_decision_level() const { return trail.current_decision_level(); }
    [[nodiscard]] dec_lev_t decision_level(Variable v) const { return implication_graph.decision_level(v); }
    [[nodiscard]] bool is_true_at_level_0(Literal lit) const { return is_true(lit) and decision_level(lit.var()) == 0; }
    [[nodiscard]] implication_graph::Reason reason(Variable v) const { return implication_graph.reason(v); }
    [[nodiscard]] Clause const & get_clause(clauses::ClauseRef clause_ref) const { return clause_allocator.get(clause_ref); }
    /// Asks the external propagator for the reason of a literal it propagated
    [[nodiscard]] Clause external_reason(Literal lit) const;
    [[nodiscard]] ExternalSolver::Statistics const & statistics() const { return stats; }
private:
    /// The literals at the end of the trail that have not been propagated yet
    class PropagationQueue {
    public:
        explicit PropagationQueue(Trail const & trail) : trail(trail) {}
        [[nodiscard]] bool is_empty() const { return next == trail.get_trail().size(); }
        Literal pop_front() { VERIFY(next < trail.get_trail().size()); return trail.get_trail()[next++]; }
        void clear() { next = trail.get_trail().size(); }
        void on_backtrack() { next = std::min(next, trail.get_trail().size()); }
    private:
        Trail const & trail;
        std::size_t next = 0; // Index of the next trail literal to propagate
    };

    std::optional<Conflict> propagate();
    std::optional<Literal> decide();
    void process_assigned_literal(Literal lit, implication_graph::Reason reason);

    // Methods related to external hooks. They do not propagate:
    // when one of them assigns a literal, it returns right away, and check() propagates the literal.
    enum struct NextAction : char {PROPAGATE, DECIDE, UNSAT};
    NextAction check_external_info();
    /// Assigns the first literal from the external propagator that is not true yet; if it is false, adds its reason
    NextAction check_external_propagate();
    NextAction check_external_clauses();
    NextAction process_external_clause(ExternalClause);

    /// Simplifies and stores a clause. If it is unit or false, backtracks to the level where it became so,
    /// and assigns its literal or processes the conflict. Does not propagate.
    NextAction add_clause(std::span<Literal const>, clauses::ClauseTag);
    Result process_conflict(Conflict);
    void backtrack(dec_lev_t);

    /// Returns the sorted literals without the repeated ones and those false at level 0,
    /// or nothing if the clause is a tautology or true at level 0
    [[nodiscard]] std::optional<std::vector<Literal>> simplify(std::span<Literal const> clause) const;
    clauses::ClauseRef allocate_clause(Clause);
    void attach_clause(clauses::ClauseRef, clauses::ClauseTag);
    void detach_clause(clauses::ClauseRef);

    void add_var(Variable v);
    void new_var();

    void remove_satisfied_clauses();

    clauses::Database clause_database;
    clauses::Allocator clause_allocator;
    Assignment assignment;
    Watchlists watchlists;
    implication_graph::Graph implication_graph;
    ConflictAnalysis conflict_analysis;
    DecisionHeuristic decision_heuristic;
    Trail trail;
    PropagationQueue propagation_queue;
    ExternalPropagatorProxy external_propagator_proxy;
    ProofStream proof;
    ExternalSolver::Statistics stats;
};
} // namespace samet::sat::internal

#endif // CONTEXT_HPP
