#ifndef SAMET_CORE_HPP
#define SAMET_CORE_HPP

#include "BooleanModule.hpp"
#include "Bridge.hpp"
#include "Internalizer.hpp"
#include "Preprocessor.hpp"
#include "ProofStore.hpp"
#include "TheoryModule.hpp"

#include <sat/Types.hpp>
#include <smt/Model.hpp>
#include <smt/Proof.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermVisitor.hpp>
#include <utils/Todo.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace samet::smt::cdcl::internal {

using namespace samet::terms;

class Core {
public:
    Core(TermManager & tm, bool const produce_proof)
    : tm(tm),
      internalizer_adapter(*this),
      internalizer(std::make_unique<Internalizer>(tm, internalizer_adapter)),
      boolean_module(std::make_unique<BooleanModule>()),
      theory_module(std::make_unique<TheoryModule>(tm)),
      proof_store(produce_proof ? std::make_unique<ProofStore>() : nullptr),
      bridge(std::make_unique<Bridge>(*theory_module, proof_store.get())) {
        boolean_module->set_sat_hook(bridge.get());
        if (proof_store) { boolean_module->connect_proof_listener(*proof_store); }
    }

    Result check_sat(std::vector<terms::term_t> const & formulae);
    /// A model of the given formulas that knows all their variables; nothing unless the last answer was SAT
    [[nodiscard]] std::optional<Model> get_model(Model::UnknownVariableTreatment) const;
    /// A refutation of the given formulas; nothing unless the last answer was UNSAT and a proof was requested
    [[nodiscard]] std::optional<Proof> get_proof() const;
    [[nodiscard]] std::vector<Statistic> statistics() const;
private:
    class InternalizerAdapter : public InternalizerDelegate {
    public:
        explicit InternalizerAdapter(Core & core) : core(core) {}
        sat::Literal notify_new_theory_atom(terms::term_t) override;
        sat::Literal notify_new_complex_bool_term(terms::term_t) override;
        sat::Literal get_sat_literal(terms::term_t) override;
        void notify_new_variable(terms::term_t) override;
        void notify_new_ite(terms::term_t) override;
        void assert_defining_clause_for(terms::term_t, sat::Clause const &) override;
        ~InternalizerAdapter() override = default;
    private:
        Core & core;
    };

    void assert_clause(sat::Clause const &, Proof::ClauseOrigin);

    TermManager & tm;
    InternalizerAdapter internalizer_adapter;

    std::unique_ptr<Internalizer> internalizer;
    std::unique_ptr<BooleanModule> boolean_module;
    std::unique_ptr<TheoryModule> theory_module;
    std::unique_ptr<ProofStore> proof_store; // Only if a proof was requested
    std::unique_ptr<Bridge> bridge;

    std::vector<term_t> given_formulae;
    preprocessing::Preprocessor::Substitutions substitutions;
};
} // namespace

#endif // SAMET_CORE_HPP
