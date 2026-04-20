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
class Mapper {
public:
    void new_entry(term_t, sat::Literal);
private:
    std::unordered_map<term_t, sat::Literal> term2lit;
    std::unordered_map<sat::Literal, term_t> lit2term;
};

void Mapper::new_entry(term_t t, sat::Literal l) {
    assert(not term2lit.contains(t));
    assert(not lit2term.contains(l));
    term2lit.insert({t,l});
    lit2term.insert({l,t});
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
    assert(not term2handle.contains(t));
    assert(not handle2term.contains(h));
    term2handle.insert({t,h});
    handle2term.insert({h,t});
}

Handle HandleMapper::get_handle_for(term_t const t) const {
    assert(term2handle.contains(t));
    return term2handle.at(t);
}

class BoundsMapper {
public:
    void add_bound_for(sat::Literal, OwnedBound);
    OwnedBound const & get_bound_for(sat::Literal l);
private:
    std::unordered_map<sat::Literal, OwnedBound> bounds;
};

void BoundsMapper::add_bound_for(sat::Literal const l, OwnedBound b) {
    assert(not bounds.contains(l));
    bounds.insert({l, std::move(b)});
}

OwnedBound const & BoundsMapper::get_bound_for(sat::Literal const l) {
    assert(bounds.contains(l));
    return bounds.at(l);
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
        auto constant = tm.arithmetic_constant_value(*it);
        assert(it + 1 == args.end());
        std::vector<term_t> without_constant{args.begin(), it};
        term_t poly_without_constant = tm.mk_arithmetic_plus(without_constant);
        return {poly_without_constant, constant};
    }
    SHOULD_BE_UNREACHABLE;
}

bool is_negative(TermRef ref) {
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
    void declare_atom(term_t t, sat::Literal l);
private:
    void internalize_inequality(term_t t, sat::Literal l);
    void internalize_polynomial(term_t t);
    TermManager & tm;
    Mapper mapper;
    HandleMapper handle_mapper;
    BoundsMapper bounds_mapper;
    Simplex simplex;
};

void Facade::Impl::declare_atom(term_t const t, sat::Literal const l) {
    mapper.new_entry(t,l);
    if (tm.get_kind(t) == Kind::ARITH_GE_ATOM) {
        internalize_inequality(t, l);
        return;
    }
    if (tm.get_kind(t) == Kind::ARITH_BINARY_EQ_ATOM) {
        TODO;
    }
    if (tm.get_kind(t) == Kind::ARITH_EQ_ATOM) {
        TODO;
    }
    SHOULD_BE_UNREACHABLE;
}

void Facade::Impl::internalize_inequality(term_t const t, sat::Literal const l) {
    assert(tm.get_kind(t) == Kind::ARITH_GE_ATOM);
    auto const args = tm.get_args(t);
    assert(args.size() == 1);
    term_t const full_poly = args[0];
    // std::println("{}", TermRef{tm, full_poly}.pp());
    auto [poly, constant] = separate_constant(tm, full_poly);
    auto const polyRef = TermRef{tm, poly};
    auto rhs = -constant;
    bool const poly_is_negative = is_negative(polyRef);
    term_t const lhs = poly_is_negative ? negated(polyRef) : poly;
    auto const boundType = poly_is_negative ? BoundType::UPPER : BoundType::LOWER;
    auto const strictness = poly_is_negative ? BoundStrictness::STRICT : BoundStrictness::NONSTRICT;

    if (not handle_mapper.contains(lhs)) {
        internalize_polynomial(lhs);
    }
    Handle const h = handle_mapper.get_handle_for(lhs);
    assert(tm.get_type(full_poly) == type_t::real_type());
    bounds_mapper.add_bound_for(l, OwnedBound{.handle = h, .b = Bound{.type = boundType, .strictness = strictness, .value = rhs}});
    bounds_mapper.add_bound_for(~l, OwnedBound{.handle = h, .b = Bound{.type = other_for(boundType), .strictness = other_for(strictness), .value = rhs}});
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

Facade::Facade(TermManager & tm) : pimpl(std::make_unique<Impl>(tm)) {}
Facade::~Facade() = default;

void Facade::declare_atom(term_t const t, sat::Literal const l) {
    pimpl->declare_atom(t, l);
}
} // namespace