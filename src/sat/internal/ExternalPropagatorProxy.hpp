
#ifndef SAMET_EXTERNALPROPAGATORPROXY_HPP
#define SAMET_EXTERNALPROPAGATORPROXY_HPP

#include <sat/ExternalPropagator.hpp>

#include <cassert>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace samet::sat::internal {

class Context;

class ExternalPropagatorProxy {
public:
    explicit ExternalPropagatorProxy(Context * context) : context(context), propagator(nullptr) {}
    void set_external_propagator(ExternalPropagator * p) { propagator = p; }
    [[nodiscard]] bool has_propagator() const { return propagator; }

    void notify_assignments();
    void notify_new_decision_level();
    void notify_backtrack(std::size_t);

    [[nodiscard]] std::optional<Literal> cb_decide();
    [[nodiscard]] std::optional<Literal> cb_decide_polarity(Variable);
    [[nodiscard]] std::optional<Literal> cb_external_propagate();
    [[nodiscard]] bool cb_has_external_clause();
    [[nodiscard]] Clause get_external_clause();
    [[nodiscard]] Clause get_reason_clause(Literal propagated_lit) const;

    class CheckModelResult {
    public:
        struct OK{};
        struct Conflict{std::vector<Literal> clause;};

        [[nodiscard]] bool is_ok() const { return std::holds_alternative<OK>(result); }
        [[nodiscard]] std::vector<Literal> get_conflict() && {
            assert(std::holds_alternative<Conflict>(result));
            return std::get<Conflict>(std::move(result)).clause;
        }

        static CheckModelResult make_ok() { CheckModelResult instance; instance.result = OK{}; return instance; }
        static CheckModelResult make_conflict(std::vector<Literal> clause) {
            CheckModelResult instance;
            instance.result = Conflict{std::move(clause)};
            return instance;
        }
    private:
        CheckModelResult() = default;
        std::variant<OK, Conflict> result;
    };
    [[nodiscard]] CheckModelResult cb_check_model();
private:
    Context * context;
    ExternalPropagator * propagator;

    std::size_t next_trail_element_to_check {0};
    std::vector<Literal> assignments_to_propagate; // Helper to avoid allocations/deallocations
};
}

#endif //SAMET_EXTERNALPROPAGATORPROXY_HPP
