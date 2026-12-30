#include "CDCL.hpp"

#include "internal/Core.hpp"

#include <utils/Macros.hpp>

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

namespace samet::smt::cdcl {

using namespace internal;

namespace {
void validate_model(TermManager const & tm, std::vector<term_t> const & formulae, Model model) {
    for (std::size_t i = 0; i < formulae.size(); ++i) {
        if (model.evaluate(formulae[i]) != tm.get_true_term()) {
            throw std::logic_error(std::format("The model does not satisfy formula number {}", i + 1));
        }
    }
}
} // namespace

struct CDCL::Impl {
public:
    Impl(TermManager & tm, SolverOptions const options) : tm(tm), options(options), core(tm, options.produce_proof) {}

    Result check_sat(std::vector<term_t> const & formulae);
    [[nodiscard]] std::optional<Model> get_model(Model::UnknownVariableTreatment const treatment) const {
        return core.get_model(treatment);
    }
    [[nodiscard]] std::optional<Proof> get_proof() const { return core.get_proof(); }
    [[nodiscard]] std::vector<Statistic> statistics() const { return core.statistics(); }
private:
    TermManager & tm;
    SolverOptions options;
    Core core;
};

Result CDCL::Impl::check_sat(std::vector<term_t> const & formulae) {
    auto const result = core.check_sat(formulae);
    if (result == Result::SAT and options.validate_model) {
        auto model = get_model(Model::UnknownVariableTreatment::REJECT);
        VERIFY(model.has_value());
        validate_model(tm, formulae, std::move(*model));
    }
    return result;
}

CDCL::CDCL(TermManager & tm, SolverOptions const options) : pimpl(std::make_unique<Impl>(tm, options)) {}

CDCL::~CDCL() = default;

Result CDCL::check_sat(std::vector<term_t> formulae) {
    return pimpl->check_sat(formulae);
}

std::optional<Model> CDCL::get_model(Model::UnknownVariableTreatment const unknown_variable_treatment) const {
    return pimpl->get_model(unknown_variable_treatment);
}

std::optional<Proof> CDCL::get_proof() const {
    return pimpl->get_proof();
}

std::vector<Statistic> CDCL::statistics() const {
    return pimpl->statistics();
}
} // namespace