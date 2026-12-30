#ifndef SAMET_CDCL_HPP
#define SAMET_CDCL_HPP

#include <smt/Model.hpp>
#include <smt/Proof.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermManager.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace samet::smt::cdcl {

using namespace samet::terms;

struct SolverOptions {
    bool validate_model = false; // After SAT, check that the model satisfies the formulas
    bool produce_proof = false;  // Record a proof for get_proof; turns the preprocessor off
};

class CDCL {
public:
    explicit CDCL(TermManager & tm, SolverOptions = {});
    ~CDCL();

    /// Throws std::logic_error if validation finds an invalid model
    Result check_sat(std::vector<term_t> formulae);

    /// A model of the given formulas that knows all their variables; nothing unless the last answer was SAT
    [[nodiscard]] std::optional<Model> get_model(Model::UnknownVariableTreatment) const;

    /// A refutation of the given formulas; nothing unless the last answer was UNSAT and a proof was requested
    [[nodiscard]] std::optional<Proof> get_proof() const;

    /// Counters of the work done by the solver's components, see `Statistic`
    [[nodiscard]] std::vector<Statistic> statistics() const;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;

};

} // namespace



#endif // SAMET_CDCL_HPP
