#include "Facade.hpp"

#include "Bound.hpp"
#include "Simplex.hpp"

#include <terms/TermRef.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <algorithm>
#include <deque>
#include <iterator>
#include <optional>
#include <print>
#include <unordered_map>
#include <utility>
#include <vector>

namespace samet::smt::arithmetic {

using namespace terms;

namespace {
class TermMapper {
public:
    void new_entry(term_t, sat::Variable);

    [[nodiscard]]
    term_t get_term_for(sat::Variable) const;

    [[nodiscard]]
    std::optional<sat::Variable> try_get_var_for(term_t) const;
private:
    std::unordered_map<term_t, sat::Variable> term2var;
    std::unordered_map<sat::Variable, term_t> var2term;
};

void TermMapper::new_entry(term_t t, sat::Variable v) {
    VERIFY(not is_negated(t));
    VERIFY(not term2var.contains(t));
    VERIFY(not var2term.contains(v));
    term2var.insert({t,v});
    var2term.insert({v,t});
}

term_t TermMapper::get_term_for(sat::Variable const v) const {
    auto const it = var2term.find(v);
    VERIFY(it != var2term.end());
    return it->second;
}

std::optional<sat::Variable> TermMapper::try_get_var_for(term_t const t) const {
    auto const it = term2var.find(t);
    if (it == term2var.end())
        return std::nullopt;
    return it->second;
}

class HandleMapper {
public:
    void new_entry(term_t, Handle);
    [[nodiscard]] bool contains(term_t t) const { return term2handle.contains(t); }
    [[nodiscard]] Handle get_handle_for(term_t) const;
    [[nodiscard]] auto begin() const { return term2handle.begin(); }
    [[nodiscard]] auto end() const { return term2handle.end(); }
private:
    std::unordered_map<term_t, Handle> term2handle;
    std::unordered_map<Handle, term_t> handle2term;
};

void HandleMapper::new_entry(term_t t, Handle h) {
    VERIFY(not term2handle.contains(t));
    VERIFY(not handle2term.contains(h));
    term2handle.insert({t,h});
    handle2term.insert({h,t});
}

Handle HandleMapper::get_handle_for(term_t const t) const {
    VERIFY(term2handle.contains(t));
    return term2handle.at(t);
}

// Keeps track of bounds asserted to Simplex
class Trace {
public:
    void add(sat::Literal const l) { trace.push_back(l);}
    void make_checkpoint() {checkpoints.push_back(trace.size()); }
    void backtrack_to_last_checkpoint() {
        VERIFY(not checkpoints.empty());
        auto const new_size = checkpoints.back();
        checkpoints.pop_back();
        while (trace.size() > new_size) { trace.pop_back(); }
    }
    [[nodiscard]]
    sat::Literal operator[](std::size_t const index) const {
        VERIFY(index < trace.size());
        return trace[index];
    }
    [[nodiscard]]
    std::size_t size() const { return trace.size(); }
private:
    std::vector<sat::Literal> trace;
    std::vector<std::size_t> checkpoints;
};

class BoundsMapper {
public:
    void add_bound_for(sat::Literal, OwnedBound);
    [[nodiscard]]
    OwnedBound const & get_bound_for(sat::Literal l) const;
    OwnedBound const * try_get_bound_for(sat::Literal l) const;

private:
    std::unordered_map<sat::Literal, OwnedBound> bounds;
};

void BoundsMapper::add_bound_for(sat::Literal const l, OwnedBound b) {
    VERIFY(not bounds.contains(l));
    bounds.insert({l, std::move(b)});
}

OwnedBound const & BoundsMapper::get_bound_for(sat::Literal const l) const {
    VERIFY(bounds.contains(l));
    return bounds.at(l);
}

OwnedBound const * BoundsMapper::try_get_bound_for(sat::Literal const l) const {
    auto const it = bounds.find(l);
    return it == bounds.end() ? nullptr : &it->second;
}

/// Propagates from each activated literal the one with the next weaker bound of the same type on the same variable
class BoundPropagator {
public:
    explicit BoundPropagator(BoundsMapper const & bounds) : bounds(bounds) {}
    /// Adds an atom whose bounds are in the mapper
    void add_atom(sat::Variable);
    void activate(sat::Literal);
    std::optional<sat::Literal> propagate();
    [[nodiscard]] Facade::Conflict explain(sat::Literal) const;
    void make_checkpoint() const { VERIFY(pending.empty()); } // The SAT solver takes all propagations before it decides
    void backtrack_to_last_checkpoint() { pending.clear(); }
private:
    void link(sat::Literal stronger, sat::Literal weaker);
    BoundsMapper const & bounds;
    std::unordered_map<Handle, std::vector<sat::Literal>> lower_bounds; // From the strongest; only used to link new atoms
    std::unordered_map<sat::Literal, sat::Literal> next_weaker;
    std::deque<sat::Literal> pending; // Implied literals that propagate has not returned yet
};

void BoundPropagator::add_atom(sat::Variable const v) {
    auto const bound_of = [this](sat::Literal const l) -> Bound const & { return bounds.get_bound_for(l).b; };
    // The lower bounds are enough: the upper bounds are their negations
    sat::Literal const positive{v};
    sat::Literal const l = bound_of(positive).is_lower() ? positive : ~positive;
    auto & chain = lower_bounds[bounds.get_bound_for(l).handle];
    auto const next = std::ranges::lower_bound(chain, bound_of(l), is_stronger_than, bound_of);
    VERIFY(next == chain.end() or is_stronger_than(bound_of(l), bound_of(*next))); // The bounds are distinct
    if (next != chain.begin()) { link(*std::prev(next), l); }
    if (next != chain.end()) { link(l, *next); }
    chain.insert(next, l);
}

void BoundPropagator::link(sat::Literal const stronger, sat::Literal const weaker) {
    next_weaker.insert_or_assign(stronger, weaker);
    next_weaker.insert_or_assign(~weaker, ~stronger); // Negation reverses the order
}

void BoundPropagator::activate(sat::Literal const l) {
    // The bounds weaker than the next one follow when that one is activated
    if (auto const it = next_weaker.find(l); it != next_weaker.end()) { pending.push_back(it->second); }
}

std::optional<sat::Literal> BoundPropagator::propagate() {
    if (pending.empty()) { return std::nullopt; }
    auto const literal = pending.front();
    pending.pop_front();
    return literal;
}

Facade::Conflict BoundPropagator::explain(sat::Literal const l) const {
    // The next stronger literal implied l; its negation is the next weaker one after ~l
    auto const it = next_weaker.find(~l);
    VERIFY(it != next_weaker.end());
    return {.literals = {~l, ~it->second}, .coefficients = {Rational{1}, Rational{1}}};
}

std::pair<term_t, Rational> separate_constant(TermManager & tm, term_t const t) {
    auto const kind = tm.get_kind(t);
    if (kind == Kind::UNINTERPRETED_TERM or kind == Kind::ITE_TERM) {
        return {t, Rational{0}};
    }
    if (kind == Kind::ARITH_PRODUCT) {
        return {t, Rational{0}};
    }
    if (kind == Kind::ARITH_POLY) {
        auto args = tm.get_args(t);
        auto const it = std::find_if(args.begin(), args.end(), [&](auto arg) { return tm.is_arithmetic_constant(arg); });
        if (it == args.end()) {
            return {t, Rational{0}};
        }
        VERIFY(it == args.begin()); // constants are the first argument if present
        auto constant = tm.arithmetic_constant_value(*it);
        auto const without_constant = args.subspan(1);
        term_t poly_without_constant = tm.mk_arithmetic_plus(without_constant);
        return {poly_without_constant, std::move(constant)};
    }
    SHOULD_BE_UNREACHABLE;
}

bool is_negative(TermRef const ref) {
    auto & tm = ref.manager();
    auto t = ref.term();
    auto const kind = tm.get_kind(t);
    if (kind == Kind::UNINTERPRETED_TERM or kind == Kind::ITE_TERM) {
        return false;
    }
    if (kind == Kind::ARITH_PRODUCT) {
        return is_negative(tm.coeff_of_product(t));
    }
    if (kind == Kind::ARITH_POLY) {
        auto const first = tm.get_args(t)[0];
        return is_negative(TermRef{tm, first});
    }
    SHOULD_BE_UNREACHABLE;
}

term_t negated(TermRef const ref) {
    auto & tm = ref.manager();
    auto t = ref.term();
    auto const kind = tm.get_kind(t);
    if (kind == Kind::UNINTERPRETED_TERM or kind == Kind::ITE_TERM) {
        return tm.mk_arithmetic_times(tm.mk_rational_constant(-1), t);
    }
    if (kind == Kind::ARITH_PRODUCT) {
        return tm.mk_arithmetic_times(tm.mk_rational_constant(-tm.coeff_of_product(t)), tm.var_of_product(t));
    }
    if (kind == Kind::ARITH_POLY) {
        auto args = tm.get_args(t);
        std::vector<term_t> negated_args;
        for (term_t arg : args) {
            negated_args.push_back(negated(TermRef{tm, arg}));
        }
        return tm.mk_arithmetic_plus(negated_args);
    }
    SHOULD_BE_UNREACHABLE;
}

BoundType other_for(BoundType const b) {
    switch (b) {
        case BoundType::LOWER:
            return BoundType::UPPER;
        case BoundType::UPPER:
            return BoundType::LOWER;
    }
    std::unreachable();
}

BoundStrictness other_for(BoundStrictness const b) {
    switch (b) {
        case BoundStrictness::NONSTRICT:
            return BoundStrictness::STRICT;
        case BoundStrictness::STRICT:
            return BoundStrictness::NONSTRICT;
    }
    std::unreachable();
}

} // namespace

struct Facade::Impl {
public:
    explicit Impl(TermManager & tm) : tm(tm) {}
    void declare_atom(term_t, sat::Variable);
    void activate_literal(sat::Literal l);
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
    Result check_satisfiability();
    PartialConflictCheckResult partial_satisfiability_check();
    Conflict get_conflict();
    std::optional<sat::Literal> decide_polarity(sat::Variable);
    std::optional<sat::Literal> propagate() { return bound_propagator.propagate(); }
    [[nodiscard]] Conflict explain(sat::Literal const l) const { return bound_propagator.explain(l); }
    [[nodiscard]] std::optional<Model::Values> get_variable_values() const;
    void collect_statistics(std::vector<Statistic> & out) const { collect(out, "simplex", simplex.statistics()); }
private:
    void internalize_inequality(term_t t, sat::Variable v);
    void internalize_polynomial(term_t t);
    TermManager & tm;
    TermMapper term_mapper;
    HandleMapper handle_mapper;
    BoundsMapper bounds_mapper;
    BoundPropagator bound_propagator{bounds_mapper};
    Trace trace;
    Simplex simplex;
};

void Facade::Impl::declare_atom(term_t const t, sat::Variable const v) {
    VERIFY(not is_negated(t));
    term_mapper.new_entry(t,v);
    if (tm.get_kind(t) == Kind::ARITH_GE_ATOM) {
        internalize_inequality(t, v);
        return;
    }
    if (tm.get_kind(t) == Kind::ARITH_BINARY_EQ_ATOM or tm.get_kind(t) == Kind::ARITH_EQ_ATOM) {
        // We ignore equalities and expect to work with inequalities only
        return;
    }
    SHOULD_BE_UNREACHABLE;
}

void Facade::Impl::activate_literal(sat::Literal const l) {
    auto const term = term_mapper.get_term_for(l.var());
    auto const kind = tm.get_kind(term);
    if (kind == Kind::ARITH_EQ_ATOM or kind == Kind::ARITH_BINARY_EQ_ATOM) {
        // We ignore equalities for now
        return;
    }
    VERIFY(kind == Kind::ARITH_GE_ATOM);
    auto const & [handle, bound] = bounds_mapper.get_bound_for(l);
    auto const bid = simplex.add_bound(handle, bound);
    if (bid) {
        VERIFY(trace.size() == *bid);
        trace.add(l);
    }
    bound_propagator.activate(l);
}

void Facade::Impl::make_checkpoint() {
    simplex.make_checkpoint();
    trace.make_checkpoint();
    bound_propagator.make_checkpoint();
}

void Facade::Impl::backtrack_to_last_checkpoint() {
    simplex.back_track_to_last_checkpoint();
    trace.backtrack_to_last_checkpoint();
    bound_propagator.backtrack_to_last_checkpoint();
}

namespace {
    Result convert(Simplex::Result const res) {
        switch (res) {
            case Simplex::Result::SATISFIABLE:
                return Result::SAT;
            case Simplex::Result::UNSATISFIABLE:
                return Result::UNSAT;
            case Simplex::Result::UNKNOWN:
                return Result::UNKNOWN;
        }
        std::unreachable();
    }
} // namespace

Result Facade::Impl::check_satisfiability() {
    return convert(simplex.check_satisfiability());
}

PartialConflictCheckResult Facade::Impl::partial_satisfiability_check() {
    switch (simplex.check_satisfiability()) {
        case Simplex::Result::SATISFIABLE:
                return PartialConflictCheckResult::CONFLICT_NOT_FOUND;
        case Simplex::Result::UNSATISFIABLE:
            return PartialConflictCheckResult::CONFLICT_FOUND;
        case Simplex::Result::UNKNOWN:
            return PartialConflictCheckResult::CONFLICT_NOT_FOUND;
    }
    std::unreachable();
}

void Facade::Impl::internalize_inequality(term_t const t, sat::Variable const v) {
    VERIFY(tm.get_kind(t) == Kind::ARITH_GE_ATOM);
    auto const args = tm.get_args(t);
    VERIFY(args.size() == 1);
    term_t const full_poly = args[0];
    // std::println("{}", TermRef{tm, full_poly}.pp());
    auto [poly, constant] = separate_constant(tm, full_poly);
    auto const polyRef = TermRef{tm, poly};
    bool const poly_is_negative = is_negative(polyRef);
    term_t const lhs = poly_is_negative ? negated(polyRef) : poly;
    auto rhs = poly_is_negative ? constant : -constant;
    auto const boundType = poly_is_negative ? BoundType::UPPER : BoundType::LOWER;

    if (not handle_mapper.contains(lhs)) {
        internalize_polynomial(lhs);
    }
    Handle const h = handle_mapper.get_handle_for(lhs);
    VERIFY(tm.get_type(full_poly) == type_t::real_type());
    sat::Literal const l = sat::Literal{v, sat::Sign::POSITIVE};
    bounds_mapper.add_bound_for(l, OwnedBound{.handle = h, .b = Bound{.type = boundType, .strictness = BoundStrictness::NONSTRICT, .value = rhs}});
    bounds_mapper.add_bound_for(~l, OwnedBound{.handle = h, .b = Bound{.type = other_for(boundType), .strictness = BoundStrictness::STRICT, .value = std::move(rhs)}});
    bound_propagator.add_atom(v);
}

void Facade::Impl::internalize_polynomial(term_t const t) {
    assert(not handle_mapper.contains(t));
    // Ensure all variables are internalized, then create a new handle for this polynomial
    auto process_var = [this](term_t const v) {
        if (not handle_mapper.contains(v)) {
            auto const handle = simplex.declare_var();
            handle_mapper.new_entry(v, handle);
        }
    };
    auto process_product = [this,&process_var](term_t p) {
        auto const var = tm.var_of_product(p);
        return process_var(var);
    };
    switch (tm.get_kind(t)) {
        case Kind::ARITH_POLY: {
            auto const args = tm.get_args(t);
            Polynomial<Handle> poly;
            for (auto const arg : args) {
                if (tm.is_arithmetic_product(arg)) {
                    process_product(arg);
                    term_t const var = tm.var_of_product(arg);
                    auto const handle = handle_mapper.get_handle_for(var);
                    poly.add_term(handle, tm.coeff_of_product(arg));
                } else if (tm.is_uninterpreted_constant(arg) or tm.is_ite(arg)) {
                    process_var(arg);
                    auto const handle = handle_mapper.get_handle_for(arg);
                    poly.add_term(handle, Rational{1});
                } else {
                    SHOULD_BE_UNREACHABLE;
                }
            }
            auto const poly_handle = simplex.declare_polynomial(std::move(poly));
            handle_mapper.new_entry(t, poly_handle);
            return;
        }
        case Kind::ARITH_PRODUCT:
            return process_product(t);
        case Kind::UNINTERPRETED_TERM:
        case Kind::ITE_TERM:
            return process_var(t);
        default:
            SHOULD_BE_UNREACHABLE;
    }
}

Facade::Conflict Facade::Impl::get_conflict() {
    auto [conflict_bounds, coefficients] = simplex.get_conflict();
    std::vector<sat::Literal> literals;
    literals.reserve(conflict_bounds.size());
    std::ranges::transform(conflict_bounds, std::back_inserter(literals), [&](Simplex::BoundId bid) {
        return trace[bid];
    });
    return {.literals = std::move(literals), .coefficients = std::move(coefficients)};
}

std::optional<sat::Literal> Facade::Impl::decide_polarity(sat::Variable const v) {
    auto const * positive_bound = bounds_mapper.try_get_bound_for(sat::Literal{v, sat::Sign::POSITIVE});
    auto const * negative_bound = bounds_mapper.try_get_bound_for(sat::Literal{v, sat::Sign::NEGATIVE});
    VERIFY((positive_bound == nullptr) == (negative_bound == nullptr));
    if (not positive_bound) { return std::nullopt; }
    Handle const var = positive_bound->handle;
    auto const & value = positive_bound->b.value;
    assert(value == negative_bound->b.value);
    VERIFY(positive_bound->b.type != negative_bound->b.type);
    auto const comparison = simplex.compare_var_value_to(var, value);
    if (comparison == std::strong_ordering::greater) {
        // Lower bound is satisfied
        return positive_bound->b.is_lower() ? sat::Literal{v, sat::Sign::POSITIVE} : sat::Literal{v, sat::Sign::NEGATIVE};
    }
    if (comparison == std::strong_ordering::less) {
        // Upper bound is satisfied
        return positive_bound->b.is_lower() ? sat::Literal{v, sat::Sign::NEGATIVE} : sat::Literal{v, sat::Sign::POSITIVE};
    }
    VERIFY(comparison == std::strong_ordering::equal);
    // Non-strict bound is satisfied
    return positive_bound->b.is_strict() ? sat::Literal{v, sat::Sign::NEGATIVE} : sat::Literal{v, sat::Sign::POSITIVE};
}

std::optional<Model::Values> Facade::Impl::get_variable_values() const {
    auto const simplex_model = simplex.get_model();
    if (not simplex_model) { return std::nullopt; }
    Model::Values values;
    for (auto const & [term, handle] : handle_mapper) {
        if (not tm.is_uninterpreted_constant(term)) { continue; } // A model needs only the values of variables
        VERIFY(handle.id() < simplex_model->size());
        values.emplace(term, tm.mk_rational_constant((*simplex_model)[handle.id()]));
    }
    return values;
}

Facade::Facade(TermManager & tm) : pimpl(std::make_unique<Impl>(tm)) {}
Facade::~Facade() = default;

void Facade::declare_atom(term_t const t, sat::Variable const v) {
    pimpl->declare_atom(t, v);
}

void Facade::activate_literal(sat::Literal const l) {
    pimpl->activate_literal(l);
}

void Facade::make_checkpoint() {
    pimpl->make_checkpoint();
}

void Facade::backtrack_to_last_checkpoint() {
    pimpl->backtrack_to_last_checkpoint();
}

Result Facade::check_satisfiability() {
    return pimpl->check_satisfiability();
}

PartialConflictCheckResult Facade::partial_satisfiability_check() {
    return pimpl->partial_satisfiability_check();
}

Facade::Conflict Facade::get_conflict() {
    return pimpl->get_conflict();
}

std::optional<sat::Literal> Facade::decide_polarity(sat::Variable const v) {
    return pimpl->decide_polarity(v);
}

std::optional<sat::Literal> Facade::propagate() {
    return pimpl->propagate();
}

Facade::Conflict Facade::explain(sat::Literal const l) const {
    return pimpl->explain(l);
}

std::optional<Model::Values> Facade::get_variable_values() const {
    return pimpl->get_variable_values();
}

void Facade::collect_statistics(std::vector<Statistic> & out) const {
    pimpl->collect_statistics(out);
}
} // namespace