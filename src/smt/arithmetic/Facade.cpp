#include "Facade.hpp"

#include "Bound.hpp"
#include "Simplex.hpp"

#include <terms/TermRef.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <print>
#include <unordered_map>

namespace samet::smt::arithmetic {

using namespace terms;

namespace {
class TermMapper {
public:
    void new_entry(term_t, sat::Variable);
    term_t get_term_for(sat::Variable);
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

term_t TermMapper::get_term_for(sat::Variable v) {
    auto const it = var2term.find(v);
    VERIFY(it != var2term.end());
    return it->second;
}

class HandleMapper {
public:
    void new_entry(term_t, Handle);
    [[nodiscard]] bool contains(term_t t) const { return term2handle.contains(t); }
    [[nodiscard]] Handle get_handle_for(term_t) const;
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

class BoundsMapper {
public:
    void add_bound_for(sat::Literal, OwnedBound);
    [[nodiscard]]
    OwnedBound const & get_bound_for(sat::Literal l) const;
    [[nodiscard]]
    sat::Literal get_literal_for(OwnedBound const &) const;
    [[nodiscard]]
    std::optional<sat::Literal> try_get_literal_for(OwnedBound const &) const;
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

sat::Literal BoundsMapper::get_literal_for(OwnedBound const & bound) const {
    auto const it = std::find_if(bounds.begin(), bounds.end(), [&](auto const & entry) {
        return entry.second == bound;
    });
    VERIFY(it != bounds.end());
    return it->first;
}

std::optional<sat::Literal> BoundsMapper::try_get_literal_for(OwnedBound const & bound) const {
    auto const it = std::find_if(bounds.begin(), bounds.end(), [&](auto const & entry) {
        return entry.second == bound;
    });
    if (it == bounds.end()) { return std::nullopt; }
    return it->first;
}

class EqualityMapper {
public:
    using Value = Rational;
    struct Equality {
        Handle handle;
        Value val;
        bool operator==(const Equality &) const = default;
    };
    void add_equality_for(sat::Variable, Equality);
    [[nodiscard]]
    Equality const & get_equality_for(sat::Variable) const;
    [[nodiscard]]
    std::optional<sat::Variable> try_get_variable_for(Equality const &) const;
private:
    std::unordered_map<sat::Variable, Equality> equalities;
};

void EqualityMapper::add_equality_for(sat::Variable v, Equality eq) {
    auto [_, inserted] = equalities.insert({v, std::move(eq)});
    VERIFY(inserted);
}

std::optional<sat::Variable> EqualityMapper::try_get_variable_for(Equality const & eq) const {
    auto it = std::find_if(equalities.begin(), equalities.end(), [&](auto const & entry) {
        return entry.second == eq;
    });
    if (it == equalities.end()) { return std::nullopt; }
    return it->first;
}

EqualityMapper::Equality const & EqualityMapper::get_equality_for(sat::Variable const v) const {
    auto const it = equalities.find(v);
    VERIFY(it != equalities.end());
    return it->second;
}

std::pair<term_t, Rational> separate_constant(TermManager & tm, term_t const t) {
    auto const kind = tm.get_kind(t);
    if (kind == Kind::UNINTERPRETED_TERM) {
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
    if (kind == Kind::UNINTERPRETED_TERM) {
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
    if (kind == Kind::UNINTERPRETED_TERM) {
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
    std::vector<sat::Literal> get_conflict();
private:
    void internalize_inequality(term_t t, sat::Variable v);
    void internalize_equality(term_t t, sat::Variable v);
    void internalize_polynomial(term_t t);
    TermManager & tm;
    TermMapper term_mapper;
    HandleMapper handle_mapper;
    BoundsMapper bounds_mapper;
    EqualityMapper equality_mapper;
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
        internalize_equality(t, v);
        return;
    }
    SHOULD_BE_UNREACHABLE;
}

void Facade::Impl::activate_literal(sat::Literal const l) {
    auto const term = term_mapper.get_term_for(l.var());
    auto const kind = tm.get_kind(term);
    if (kind == Kind::ARITH_EQ_ATOM or kind == Kind::ARITH_BINARY_EQ_ATOM) {
        if (l.is_negated()) {
            TODO;
        }
        auto const & eq = equality_mapper.get_equality_for(l.var());
        simplex.add_nonstrict_lower_bound(eq.handle, eq.val);
        simplex.add_nonstrict_upper_bound(eq.handle, eq.val);
        return;
    }
    VERIFY(kind == Kind::ARITH_GE_ATOM);
    auto const & [handle, bound] = bounds_mapper.get_bound_for(l);
    if (bound.is_lower()) {
        if (bound.is_strict()) { simplex.add_strict_lower_bound(handle, bound.value); }
        else { simplex.add_nonstrict_lower_bound(handle, bound.value); }
    } else {
        if (bound.is_strict()) { simplex.add_strict_upper_bound(handle, bound.value); }
        else { simplex.add_nonstrict_upper_bound(handle, bound.value); }
    }
}

void Facade::Impl::make_checkpoint() {
    simplex.make_checkpoint();
}

void Facade::Impl::backtrack_to_last_checkpoint() {
    simplex.back_track_to_last_checkpoint();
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
    bounds_mapper.add_bound_for(l, OwnedBound{.handle = h, .b = Bound{.type = boundType, .strictness = BoundStrictness::NONSTRICT, .value = std::move(rhs)}});
    bounds_mapper.add_bound_for(~l, OwnedBound{.handle = h, .b = Bound{.type = other_for(boundType), .strictness = BoundStrictness::STRICT, .value = std::move(rhs)}});
}

void Facade::Impl::internalize_equality(term_t const t, sat::Variable const v) {
    // TODO: Unify the processing of LHS with internalize_inequality
    VERIFY(tm.get_kind(t) == Kind::ARITH_EQ_ATOM or tm.get_kind(t) == Kind::ARITH_BINARY_EQ_ATOM);
    term_t full_poly = [&]() -> term_t {
        auto const args = tm.get_args(t);
        if (tm.get_kind(t) == Kind::ARITH_EQ_ATOM) {
            VERIFY(args.size() == 1);
            return args[0];
        } else {
            VERIFY(args.size() == 2);
            return tm.mk_arithmetic_minus(args[1], args[0]);
        }
    }();
    auto [poly, constant] = separate_constant(tm, full_poly);
    auto const polyRef = TermRef{tm, poly};
    bool const poly_is_negative = is_negative(polyRef);
    term_t const lhs = poly_is_negative ? negated(polyRef) : poly;
    if (not handle_mapper.contains(lhs)) {
        internalize_polynomial(lhs);
    }
    Handle const h = handle_mapper.get_handle_for(lhs);
    VERIFY(tm.get_type(full_poly) == type_t::real_type());
    equality_mapper.add_equality_for(v, EqualityMapper::Equality{.handle = h, .val = std::move(constant)});
}

void Facade::Impl::internalize_polynomial(term_t const t) {
    assert(not handle_mapper.contains(t));
    // Ensure all variables are internalized, then create a new handle for this polynomial
    auto process_var = [this](term_t v) {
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
                } else if (tm.is_uninterpreted_constant(arg)) {
                    process_var(arg);
                    auto const handle = handle_mapper.get_handle_for(arg);
                    poly.add_term(handle, Rational{1});
                } else {
                    SHOULD_BE_UNREACHABLE;
                }
            }
            auto poly_handle = simplex.declare_polynomial(std::move(poly));
            handle_mapper.new_entry(t, poly_handle);
            return;
        }
        case Kind::ARITH_PRODUCT:
            return process_product(t);
        case Kind::UNINTERPRETED_TERM:
            return process_var(t);
        default:
            SHOULD_BE_UNREACHABLE;
    }
}

std::vector<sat::Literal> Facade::Impl::get_conflict() {
    const auto [conflict_bounds] = simplex.get_conflict();
    std::vector<sat::Literal> conflict;
    std::ranges::transform(conflict_bounds, std::back_inserter(conflict), [&](OwnedBound const & b) {
        if (auto const maybeLiteral = bounds_mapper.try_get_literal_for(b)) { return maybeLiteral.value(); }
        if (auto const maybeVariable = equality_mapper.try_get_variable_for(EqualityMapper::Equality{.handle = b.handle, .val = b.b.value})) {
            return sat::Literal{maybeVariable.value()};
        }
        SHOULD_BE_UNREACHABLE;
    });
    return conflict;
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

std::vector<sat::Literal> Facade::get_conflict() {
    return pimpl->get_conflict();
}
} // namespace