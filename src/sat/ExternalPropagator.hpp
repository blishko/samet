
#ifndef SAMET_EXTERNALPROPAGATOR_HPP
#define SAMET_EXTERNALPROPAGATOR_HPP

#include <sat/Types.hpp>

#include <optional>
#include <vector>

namespace samet::sat {
class ExternalPropagator {
public:
    virtual ~ExternalPropagator() = default;
    virtual void notify_assignment(std::vector<Literal> const & lits) = 0;
    virtual void notify_new_decision_level() = 0;
    virtual void notify_backtrack(size_t new_level) = 0;

    virtual std::optional<Literal> cb_decide() = 0;
    virtual std::optional<Literal> cb_decide_polarity(Variable) = 0;
    virtual std::optional<Literal> cb_propagate() = 0;
    virtual bool cb_check_found_model(const std::vector<Literal> & model) = 0;
    virtual bool cb_has_external_clause() = 0;
    virtual std::vector<Literal> cb_add_external_clause() = 0;
    virtual std::vector<Literal> cb_add_reason_clause(Literal propagated_lit) = 0;
};
} // namespace samet::sat
#endif //SAMET_EXTERNALPROPAGATOR_HPP
