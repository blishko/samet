#ifndef IMPLICATIONGRAPH_HPP
#define IMPLICATIONGRAPH_HPP

#include "ClauseAllocator.hpp"

#include <sat/Types.hpp>

#include <cstdint>
#include <variant>

namespace samet::sat::internal::implication_graph {

class Reason {
public:
    static Reason from_clause(clauses::ClauseRef const cref) {
        Reason ret;
        ret.tag = GeneralClause{cref};
        return ret;
    }

    static Reason from_decision() {
        Reason ret;
        ret.tag = Decision{};
        return ret;
    }

    static Reason from_unit_clause() {
        Reason ret;
        ret.tag = Unit{};
        return ret;
    }

    static Reason from_external_propagator() {
        Reason ret;
        ret.tag = External{};
        return ret;
    }

    [[nodiscard]] clauses::ClauseRef general_clause_reason() const {
        assert(general_clause());
        return std::get<GeneralClause>(tag).cref;
    }

    [[nodiscard]] bool unit_clause() const { return std::holds_alternative<Unit>(tag); }
    [[nodiscard]] bool decision() const { return std::holds_alternative<Decision>(tag); }
    [[nodiscard]] bool general_clause() const { return std::holds_alternative<GeneralClause>(tag); }
    [[nodiscard]] bool external() const { return std::holds_alternative<External>(tag); }
private:
    struct Unit{};
    struct Decision{};
    struct GeneralClause{clauses::ClauseRef cref;};
    struct External{};
    std::variant<Unit, Decision, GeneralClause, External> tag;

};

struct Data {
    dec_lev_t decision_level = 0;
    Reason reason;
};

class Graph {
public:
    void new_var() { data.emplace_back(); }

    [[nodiscard]] dec_lev_t decision_level(Variable v) const { return get_data(v).decision_level; }

    [[nodiscard]] Reason reason(Variable v) const { return get_data(v).reason; }

    void literal_assigned_event(Literal lit, Reason reason, dec_lev_t decision_level) {
        Variable const v = lit.var();
        get_data(v) = Data{decision_level, reason};
    }
private:
    std::vector<Data> data;

    [[nodiscard]] Data const & get_data(Variable v) const {
        assert(data.size() > v.index);
        return data[v.index];
    }

    Data & get_data(Variable v) {
        assert(data.size() > v.index);
        return data[v.index];
    }
};

} // namespace samet::sat::internal

#endif // IMPLICATIONGRAPH_HPP
