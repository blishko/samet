#include "CDCL.hpp"

#include "internal/Core.hpp"

#include <sat/Types.hpp>
#include <terms/TermVisitor.hpp>
#include <utils/Todo.hpp>

#include <memory>
#include <optional>

namespace samet::smt::cdcl {

using namespace internal;

struct CDCL::Impl {
public:
    explicit Impl(TermManager & tm) : core(tm) {}

    Result check_sat(std::vector<term_t> const & formulae);
    [[nodiscard]] std::optional<Model> get_model(Model::UnknownVariableTreatment const treatment) const {
        return core.get_model(treatment);
    }
    [[nodiscard]] std::vector<Statistic> statistics() const { return core.statistics(); }
private:
    Core core;
};

Result CDCL::Impl::check_sat(std::vector<term_t> const & formulae) {
    return core.check_sat(formulae);
}

CDCL::CDCL(TermManager & tm) : tm(tm),  pimpl(std::make_unique<Impl>(tm)) {}

CDCL::~CDCL() = default;

Result CDCL::check_sat(std::vector<term_t> formulae) {
    return pimpl->check_sat(formulae);
}

std::optional<Model> CDCL::get_model(Model::UnknownVariableTreatment const unknown_variable_treatment) const {
    return pimpl->get_model(unknown_variable_treatment);
}

std::vector<Statistic> CDCL::statistics() const {
    return pimpl->statistics();
}
} // namespace