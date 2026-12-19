
#ifndef SAMET_EXTERNALPROPAGATOR_HPP
#define SAMET_EXTERNALPROPAGATOR_HPP

#include <sat/Types.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace samet::sat {

class ExternalPropagatorError : public std::logic_error {
public:
    explicit ExternalPropagatorError(std::string const & message) : std::logic_error(message) {}
};

/// A clause from the propagator. The solver may delete a forgettable clause; the propagator must still reject models that
/// falsify it.
struct ExternalClause {
    std::vector<Literal> literals;
    bool forgettable = false;
};

class ExternalPropagator {
public:
    virtual ~ExternalPropagator() = default;
    virtual void notify_assignment(std::vector<Literal> const & lits) {}
    virtual void notify_new_decision_level() {}
    virtual void notify_backtrack(size_t new_level) {}

    virtual std::optional<Literal> cb_decide() { return std::nullopt; }
    virtual std::optional<Literal> cb_decide_polarity(Variable) { return std::nullopt; }
    /// Returns a literal implied by the assignment; all assignments are notified before the call.
    /// A false literal is a conflict: the solver asks for its reason right away.
    virtual std::optional<Literal> cb_propagate() { return std::nullopt; }
    virtual bool cb_check_found_model(const std::vector<Literal> & model) { return true; }
    virtual bool cb_has_external_clause() { return false; }
    /// Returns a clause, which may be unit or false under the current assignment
    virtual ExternalClause cb_add_external_clause() { throw ExternalPropagatorError("Unexpected call to cb_add_external_clause"); }
    /// Returns a clause with propagated_lit whose other literals were false when cb_propagate returned propagated_lit.
    /// Called while propagated_lit is true (maybe not notified yet), or right after cb_propagate returned it false.
    virtual std::vector<Literal> cb_add_reason_clause(Literal propagated_lit) { throw ExternalPropagatorError("Unexpected call to cb_add_reason_clause"); }
};
} // namespace samet::sat
#endif //SAMET_EXTERNALPROPAGATOR_HPP
