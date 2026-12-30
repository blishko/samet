#ifndef SAMET_BRIDGE_HPP
#define SAMET_BRIDGE_HPP

#include <smt/cdcl/internal/ProofStore.hpp>
#include <smt/cdcl/internal/TheoryModule.hpp>

#include <sat/ExternalPropagator.hpp>

namespace samet::smt::cdcl::internal {

class Bridge : public sat::ExternalPropagator {
public:
    /// Without a proof store, no proof is recorded
    Bridge(TheoryModule & theory_module, ProofStore * const proof_store)
        : theory_module(theory_module), proof_store(proof_store) {}
    ~Bridge() override = default;
    void notify_assignment(std::vector<sat::Literal> const & lits) override;
    void notify_new_decision_level() override;
    void notify_backtrack(size_t new_level) override;
    std::optional<sat::Literal> cb_decide() override;
    std::optional<sat::Literal> cb_decide_polarity(sat::Variable) override;
    std::optional<sat::Literal> cb_propagate() override;
    bool cb_check_found_model(const std::vector<sat::Literal> & model) override;
    bool cb_has_external_clause() override;
    sat::ExternalClause cb_add_external_clause() override;
    std::vector<sat::Literal> cb_add_reason_clause(sat::Literal propagated_lit) override;
private:
    void notify_literals();

    using dec_lev_t = uint32_t;

    TheoryModule & theory_module;
    ProofStore * const proof_store;

    std::vector<sat::Literal> trail;
    std::vector<dec_lev_t> decision_levels;
    std::size_t next_position_to_notify{0};
    std::vector<TheoryModule::Conflict> conflicts; // Not returned to the SAT solver yet

};

} // namespace samet::smt::cdcl::internal

#endif //SAMET_BRIDGE_HPP
