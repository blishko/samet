#ifndef SAMET_PROOFSTORE_HPP
#define SAMET_PROOFSTORE_HPP

#include <sat/ProofListener.hpp>
#include <sat/Types.hpp>
#include <smt/Proof.hpp>
#include <terms/TermTypes.hpp>

#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace samet::smt::cdcl::internal {

/// Records the resolution steps of the SAT solver, and where the clauses given to it come from
class ProofStore : public sat::ProofListener {
public:
    void add_input_clause(std::span<sat::Literal const> clause, Proof::ClauseOrigin);

    void notify_input(sat::step_t, std::span<sat::Literal const> clause) override;
    void notify_lemma(sat::step_t, std::span<sat::Literal const> clause) override;
    void notify_derived(sat::step_t, std::span<sat::Literal const> clause,
                        std::span<sat::step_t const> antecedents) override;

    /// The steps needed to derive the empty clause; nothing if it was not derived
    [[nodiscard]] std::optional<Proof> get_proof(std::function<terms::term_t(sat::Literal)> const & to_term) const;
private:
    struct InputClause {
        std::vector<sat::Literal> clause;
        Proof::ClauseOrigin origin;
    };
    struct ResolutionStep {
        std::vector<sat::Literal> clause;
        std::vector<sat::step_t> antecedents;
    };
    void add_reported_input(sat::step_t, std::span<sat::Literal const> clause);

    std::vector<std::variant<InputClause, ResolutionStep>> steps; // As numbered by the SAT solver
    std::deque<InputClause> unreported; // Given to the SAT solver, which has not reported them yet
};

} // namespace samet::smt::cdcl::internal

#endif // SAMET_PROOFSTORE_HPP
