#include "TermManager.hpp"

#include "TermTable.hpp"
#include "TypeTable.hpp"

#include <smt/arithmetic/Polynomial.hpp> // TODO: Remove this dependency or move the Polynomial implementation
#include <utils/Concepts.hpp>
#include "utils/Macros.hpp"
#include <utils/Todo.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

namespace samet {
template<>
struct Undef<terms::term_t> {
    static constexpr auto value = terms::term_t{std::numeric_limits<int32_t>::min()};
};
}


namespace samet::terms {

namespace {

using poly_t = smt::arithmetic::Polynomial<term_t>;
struct Converter {
    explicit Converter(TermTable & term_table) : term_table(term_table) {}
    poly_t term_to_poly(term_t);
    term_t poly_to_term(poly_t const &);
private:
    TermTable & term_table;
};

poly_t Converter::term_to_poly(term_t const term)
{
    poly_t poly;
    if (term_table.is_arithmetic_constant(term))
    {
        if (term != TermTable::zero_term)
        {
            poly.add_term(Undef<term_t>::value, term_table.arithmetic_constant_value(term));
        }
        return poly;
    }
    if (term_table.is_uninterpreted_constant(term) || term_table.is_ite(term) || term_table.is_app(term))
    {
        poly.add_term(term, Rational(1));
        return poly;
    }
    if (term_table.is_arithmetic_product(term))
    {
        poly.add_term(term_table.var_of_product(term), term_table.coeff_of_product(term));
        return poly;
    }
    if (term_table.is_arithmetic_polynomial(term))
    {
        auto const& children = term_table.monomials_of(term);
        for (term_t child : children)
        {
            poly.merge(term_to_poly(child), Rational(1));
        }
        return poly;
    }
    std::unreachable();
}

/// If there is a constant monomial, it will be the first argument of the term
term_t Converter::poly_to_term(poly_t const & poly) {
    auto const n = poly.size();
    if (n == 0) { return TermTable::zero_term; }

    auto monomial_to_term = [&](auto const& mono) {
        assert(!is_zero(mono.coeff));
        if (mono.var == Undef<term_t>::value)
        {
            return term_table.arithmetic_constant(mono.coeff);
        }
        if (mono.coeff == Rational(1))
        {
            return mono.var;
        }
        return term_table.arithmetic_product(mono.coeff, mono.var);
    };

    if (n == 1)
    {
        auto const& mono = *poly.begin();
        return monomial_to_term(mono);
    }

    std::vector<term_t> mono_terms;
    mono_terms.reserve(n);
    for (auto const& mono : poly)
    {
        mono_terms.push_back(monomial_to_term(mono));
    }
    return term_table.arithmetic_polynomial(mono_terms);
}

using BinaryOperation = term_t (TermManager::*)(term_t, term_t);

/// (and (op x y) (op y z)) for arguments x y z (:chainable in SMT-LIB)
term_t chain(TermManager & tm, std::span<term_t const> const args, BinaryOperation const op)
{
    VERIFY(args.size() >= 2);
    std::vector<term_t> conjuncts;
    for (std::size_t i = 1; i < args.size(); ++i)
    {
        conjuncts.push_back((tm.*op)(args[i - 1], args[i]));
    }
    return tm.mk_and(conjuncts);
}

/// (op (op x y) z) for arguments x y z (:left-assoc in SMT-LIB)
term_t fold_left(TermManager & tm, std::span<term_t const> const args, BinaryOperation const op)
{
    VERIFY(args.size() >= 2);
    term_t result = args.front();
    for (term_t const arg : args.subspan(1))
    {
        result = (tm.*op)(result, arg);
    }
    return result;
}

} // namespace

TermManager::TermManager()
{
    term_table = std::make_unique<TermTable>();
    type_table = std::make_unique<TypeTable>();
}

TermManager::~TermManager() = default;

void TermManager::set_term_name(term_t t, std::string const& name)
{
    term_table->set_term_name(t, name);
}

std::optional<std::string_view> TermManager::get_term_name(term_t t) const
{
    return term_table->get_term_name(t);
}

std::optional<term_t> TermManager::get_term_by_name(std::string const& name)
{
    return term_table->get_term_by_name(name);
}

type_t TermManager::get_type(term_t term) const
{
    return term_table->get_type(term);
}

std::span<const term_t> TermManager::get_args(term_t term) const
{
    return term_table->get_args(term);
}

term_t TermManager::get_fnc_symbol(term_t term) const
{
    return term_table-> get_fnc_symbol(term);
}

Kind TermManager::get_kind(term_t term) const
{
    return term_table->get_kind(term);
}

Rational const& TermManager::arithmetic_constant_value(term_t term) const
{
    return term_table->arithmetic_constant_value(term);
}

bool TermManager::is_arithmetic_constant(term_t term) const
{
    return term_table->is_arithmetic_constant(term);
}

bool TermManager::is_uninterpreted_constant(term_t term) const
{
    return term_table->is_uninterpreted_constant(term);
}

bool TermManager::is_uninterpreted(term_t term) const
{
    return is_uninterpreted_constant(term) || is_app(term);
}

bool TermManager::is_arithmetic_product(term_t term) const
{
    return term_table->is_arithmetic_product(term);
}

bool TermManager::is_arithmetic_polynomial(term_t term) const
{
    return term_table->is_arithmetic_polynomial(term);
}

bool TermManager::is_ite(term_t term) const
{
    return term_table->is_ite(term);
}

bool TermManager::is_app(term_t term) const
{
    return term_table->is_app(term);
}

term_t TermManager::var_of_product(term_t arithmetic_product) const
{
    return term_table->var_of_product(arithmetic_product);
}

Rational const& TermManager::coeff_of_product(term_t arithmetic_product) const
{
    return term_table->coeff_of_product(arithmetic_product);
}

term_t TermManager::mk_uninterpreted_constant(type_t type)
{
    return term_table->new_uninterpreted_constant(type);
}

term_t TermManager::mk_boolean_uninterpreted_constant() {
    return mk_uninterpreted_constant(type_t::bool_type());
}

// TODO: Maybe this should be in the rewriter?
term_t TermManager::mk_term(Kind kind, std::span<term_t> args)
{
    switch (kind)
    {
    case Kind::ARITH_GE_ATOM:
        assert(args.size() == 1);
        return mk_arithmetic_geq(args[0], TermTable::zero_term);
    case Kind::ARITH_EQ_ATOM:
        assert(args.size() == 1);
        return mk_arithmetic_eq(args[0], TermTable::zero_term);
    case Kind::ARITH_BINARY_EQ_ATOM:
        assert(args.size() == 2);
        return mk_arithmetic_eq(args[0], args[1]);
    case Kind::EQ_TERM:
        assert(args.size() == 2);
        return mk_binary_eq(args[0], args[1]);
    case Kind::OR_TERM:
        return mk_or(args);
    case Kind::ARITH_PRODUCT:
        return mk_arithmetic_times(args);
    case Kind::ARITH_POLY:
        return mk_arithmetic_plus(args);
    case Kind::ITE_TERM:
        assert(args.size() == 3);
        return mk_ite(args[0], args[1], args[2]);
    case Kind::APP_TERM:
        return mk_app(args);
    case Kind::UNINTERPRETED_TERM:
    case Kind::ARITH_CONSTANT:
        assert(false);
        throw std::logic_error("Unexpected situation");
    default:
        throw std::logic_error("Case not covered!");
    }
}

term_t TermManager::mk_term(std::string const& op, std::span<term_t> args, bool not_app /* = false */)
{
    if (op == ">=")
    {
        return chain(*this, args, &TermManager::mk_arithmetic_geq);
    }
    else if (op == "<=")
    {
        return chain(*this, args, &TermManager::mk_arithmetic_leq);
    }
    else if (op == "<")
    {
        return chain(*this, args, &TermManager::mk_arithmetic_lt);
    }
    else if (op == ">")
    {
        return chain(*this, args, &TermManager::mk_arithmetic_gt);
    }
    else if (op == "=")
    {
        return mk_eq(args);
    }
    else if (op == "or")
    {
        return mk_or(args);
    }
    else if (op == "and")
    {
        return mk_and(args);
    }
    else if (op == "=>")
    {
        // (=> x y z) is (or (not x) (not y) z)
        VERIFY(args.size() >= 2);
        for (term_t & arg : args.first(args.size() - 1))
        {
            arg = opposite_term(arg);
        }
        return mk_or(args);
    }
    else if (op == "not")
    {
        VERIFY(args.size() == 1);
        return terms::opposite_term(args[0]);
    }
    else if (op == "-")
    {
        if (args.size() == 1)
        {
            return mk_unary_minus(args[0]);
        }
        else
        {
            VERIFY(args.size() >= 2);
            return mk_arithmetic_minus(args[0], mk_arithmetic_plus(args.subspan(1)));
        }
    }
    else if (op == "+")
    {
        return mk_arithmetic_plus(args);
    }
    else if (op == "*")
    {
        return mk_arithmetic_times(args);
    }
    else if (op == "/")
    {
        return fold_left(*this, args, &TermManager::mk_divides);
    }
    else if (op == "ite")
    {
        VERIFY(args.size() == 3);
        return mk_ite(args[0], args[1], args[2]);
    }
    else if (op == "xor")
    {
        return fold_left(*this, args, &TermManager::mk_xor);
    }
    else if (op == "distinct")
    {
        std::vector<term_t> distinct_terms;
        for (std::size_t i = 0; i < args.size(); ++i)
        {
            for (std::size_t j = i + 1; j < args.size(); ++j)
            {
                auto distinct_two = std::vector<term_t>{args[i], args[j]};
                distinct_terms.push_back(terms::opposite_term(mk_eq(distinct_two)));
            }
        }
        return mk_and(distinct_terms);
    }
    else if (not_app)
    {
        throw std::logic_error("unknown function symbol: " + op);
    }
    else
    {
        return mk_app(args);
    }
    TODO;
}

term_t TermManager::mk_app(term_t const fnc_symbol, type_t const ret_type, std::span<term_t const> const args)
{
    std::vector<term_t> args_with_symbol{fnc_symbol};
    args_with_symbol.insert(args_with_symbol.end(), args.begin(), args.end());
    return term_table->app_term(ret_type, args_with_symbol);
}

term_t TermManager::mk_app(std::span<term_t> args)
{
    return term_table->app_term(get_type(args[0]), args);
}

term_t TermManager::mk_eq(std::span<term_t> args)
{
    return chain(*this, args, &TermManager::mk_binary_eq);
}

term_t TermManager::mk_binary_eq(term_t t1, term_t t2)
{
    type_t type = get_type(t1);
    if (type != get_type(t2)) {
        throw std::logic_error("Types do not match");
    }

    if (type == type_t::real_type()) {
        return mk_arithmetic_eq(t1, t2);
    }
    if (type == type_t::bool_type())
    {
        return mk_iff(t1, t2);
    }
    TODO;
}

term_t TermManager::mk_or(std::span<term_t> args)
{
    if (args.empty()) { return TermTable::false_term; }

    // Sort arguments to easily detect true/false terms, duplicates, and opposite pairs
    std::ranges::sort(args);
    term_t first = args[0];
    if (first == TermTable::true_term) { return TermTable::true_term; }
    uint32_t simplified_args_count = (first == TermTable::false_term ? 0 : 1);
    term_t previous = first;
    for (std::size_t i = 1; i < args.size(); ++i) {
        term_t current = args[i];
        if (previous != current) { // otherwise just skip
            if (current == opposite_term(previous)) { return TermTable::true_term; }
            assert(current != TermTable::true_term and current != TermTable::false_term);
            previous = current;
            args[simplified_args_count] = current;
            ++simplified_args_count;
        }
    }
    if (simplified_args_count <= 1) { return previous; } // Either false term or the unique non-false term
    return term_table->or_term(args.first(simplified_args_count));
}

term_t TermManager::mk_and(std::span<term_t> args)
{
    for (term_t & arg : args)
    {
        arg = opposite_term(arg);
    }
    return opposite_term(mk_or(args));
}

term_t TermManager::mk_binary_or(term_t x, term_t y)
{
    if (x == y) { return x; }
    if (x == TermTable::true_term) { return x; }
    if (y == TermTable::true_term) { return y; }
    if (x == TermTable::false_term) { return y; }
    if (y == TermTable::false_term) { return x; }
    if (opposite_term(x) == y) { return TermTable::true_term; }

    std::array<term_t, 2> args {x, y};
    if (y < x) { std::swap(args[0], args[1]); }
    return term_table->or_term(args);
}

term_t TermManager::mk_binary_and(term_t x, term_t y)
{
    return opposite_term(mk_binary_or(opposite_term(x), opposite_term(y)));
}

term_t TermManager::mk_implies(term_t x, term_t y) {
    return mk_binary_or(opposite_term(x), y);
}

term_t TermManager::mk_iff(term_t t1, term_t t2)
{
    // TODO: handle better?
    return mk_binary_and(mk_implies(t1, t2), mk_implies(t2, t1));
}

term_t TermManager::mk_xor(term_t t1, term_t t2)
{
    // TODO: handle better?
    return mk_binary_and(mk_binary_or(t1, t2), opposite_term(mk_binary_and(t1, t2)));
}


term_t TermManager::mk_integer_constant(std::string const & str)
{
    Integer val = Integer::parse(str);
    Rational const rat(std::move(val));
    return term_table->arithmetic_constant(rat);
}

term_t TermManager::mk_rational_constant(std::string const & str)
{
    Rational val = Rational::parse(str);
    return term_table->arithmetic_constant(val);
}

term_t TermManager::mk_rational_constant(std::int64_t numerator, std::int64_t denumerator) {
    auto value = Rational(numerator, denumerator);
    return term_table->arithmetic_constant(value);
}

term_t TermManager::mk_rational_constant(Rational const & value) {
    return term_table->arithmetic_constant(value);
}

bool TermManager::is_var_like(term_t t) const
{
    auto kind = get_kind(t);
    assert(kind != Kind::ITE_TERM or get_type(t) == type_t::real_type());
    return kind == Kind::UNINTERPRETED_TERM or kind == Kind::ITE_TERM or kind == Kind::APP_TERM;
}

term_t TermManager::direct_arithmetic_binary_equality(term_t t1, term_t t2)
{
    assert(t1 != t2);
    assert(is_var_like(t1) or is_var_like(t2));
    if (not is_var_like(t1) or (is_var_like(t2) and t2 < t1))
    {
        std::swap(t1, t2);
    }
    return term_table->arithmetic_binary_eq(t1, t2);
}

term_t TermManager::mk_arithmetic_leq(term_t t1, term_t t2)
{
    return mk_arithmetic_geq(t2, t1);
}

term_t TermManager::mk_arithmetic_lt(term_t t1, term_t t2)
{
    return opposite_term(mk_arithmetic_geq(t1, t2));
}

term_t TermManager::mk_arithmetic_gt(term_t t1, term_t t2)
{
    return mk_arithmetic_lt(t2, t1);
}

term_t TermManager::mk_arithmetic_geq(term_t const t1, term_t const t2)
{
    // Transform to a form (t >= 0)
    term_t const diff = mk_arithmetic_minus(t1, t2);
    if (term_table->is_arithmetic_constant(diff)) {
        return term_table->arithmetic_constant_value(diff) >= Rational(0) ? TermTable::true_term : TermTable::false_term;
    }
    if (is_arithmetic_product(diff)) {
        auto const & coeff = coeff_of_product(diff);
        term_t normalized = diff;
        if (not is_minus_one(coeff)) {
            auto const var = var_of_product(diff);
            normalized = is_negative(coeff) ? mk_arithmetic_times(mk_rational_constant(-1), var) : var;
        }
        return term_table->arithmetic_geq_zero(normalized);
    }
    if (is_arithmetic_polynomial(diff)) {
        auto const & args = get_args(diff);
        VERIFY(args.size() >= 2);
        term_t first_nonconstant_arg = args[0];
        if (is_arithmetic_constant(first_nonconstant_arg)) {
            first_nonconstant_arg = args[1];
        }
        if (is_arithmetic_product(first_nonconstant_arg) and not is_minus_one(coeff_of_product(first_nonconstant_arg))) {
            auto const & coeff = coeff_of_product(first_nonconstant_arg);
            auto const normalizer = abs(coeff).inverse();
            term_t const normalized_lhs = mk_arithmetic_times(diff, mk_rational_constant(normalizer));
            return term_table->arithmetic_geq_zero(normalized_lhs);
        }
    }
    return term_table->arithmetic_geq_zero(diff);
}

term_t TermManager::mk_arithmetic_plus(std::span<const term_t> const args) {
    if (args.empty()) { return arithmetic_zero(); }
    if (args.size() == 1) { return args[0]; }
    Converter converter(*term_table);
    poly_t p1 = converter.term_to_poly(args[0]);
    for (auto i = 1u; i < args.size(); ++i) {
        poly_t p2 = converter.term_to_poly(args[i]);
        Rational one = Rational{1};
        p1.merge(p2, one);
    }
    return converter.poly_to_term(p1);
}

term_t TermManager::mk_arithmetic_plus(term_t const t1, term_t const t2) {
    std::array a{t1,t2};
    return mk_arithmetic_plus(a);
}

term_t TermManager::mk_arithmetic_minus(term_t const t1, term_t const t2) {
    Converter converter(*term_table);
    poly_t p1 = converter.term_to_poly(t1);
    poly_t p2 = converter.term_to_poly(t2);
    Rational neg_one = Rational{-1};
    p1.merge(p2, neg_one);
    return converter.poly_to_term(p1);
}

term_t TermManager::mk_arithmetic_times(std::span<const term_t> args) {
    Rational constant{1};
    std::optional<term_t> other;
    for (auto const arg : args) {
        auto const kind = get_kind(arg);
        if (kind == Kind::ARITH_CONSTANT) {
            constant *= arithmetic_constant_value(arg);
            continue;
        }
        if (kind == Kind::UNINTERPRETED_TERM or kind == Kind::ITE_TERM) {
            VERIFY(get_type(arg) == type_t::real_type());
            if (other) {
                TODO; // Nonlinear expression
            }
            other = arg;
            continue;
        }
        if (kind == Kind::ARITH_PRODUCT) {
            if (other) {
                TODO; // Nonlinear expression
            }
            auto inner = var_of_product(arg);
            auto const & coeff = coeff_of_product(arg);
            constant *= coeff;
            other = inner;
            continue;
        }
        if (kind == Kind::ARITH_POLY) {
            if (other) {
                TODO; // Nonlinear expression
            }
            other = arg;
            continue;
        }
        SHOULD_BE_UNREACHABLE;
    }
    if (not other) {
        return mk_rational_constant(constant);
    }
    if (is_one(constant)) {
        return *other;
    }
    if (is_zero(constant)) {
        // TODO: shortcut for zero
        return mk_rational_constant(constant);
    }
    Converter converter(*term_table);
    auto poly = converter.term_to_poly(*other);
    poly.multiply_by(constant);
    return converter.poly_to_term(poly);
}

term_t TermManager::mk_arithmetic_times(term_t const t1, term_t const t2) {
    // TODO: normalize terms here?
    std::array a{t1,t2};
    return mk_arithmetic_times(a);
}

term_t TermManager::mk_divides(term_t t1, term_t t2) {
    if (not is_arithmetic_constant(t2)) {
        TODO;
    }
    auto const & v2 = arithmetic_constant_value(t2);
    if (is_zero(v2)) {
        TODO;
    }
    if (is_arithmetic_constant(t1)) {
        return mk_rational_constant(arithmetic_constant_value(t1) / v2);
    }
    return mk_arithmetic_times(mk_rational_constant(v2.inverse()), t1);
}

term_t TermManager::mk_unary_minus(term_t const t) {
    if (is_arithmetic_constant(t)) {
        return mk_rational_constant(-arithmetic_constant_value(t));
    }
    Converter converter(*term_table);
    poly_t p = converter.term_to_poly(t);
    p.negate();
    return converter.poly_to_term(p);
}

term_t TermManager::mk_arithmetic_eq(term_t t1, term_t t2) {
    if (t1 == t2) { return TermTable::true_term; }
    Converter converter(*term_table);
    auto p = converter.term_to_poly(t1);
    auto const other = converter.term_to_poly(t2);
    p.merge(other, Rational{-1});
    VERIFY(p.size() != 0);
    if (p.size() <= 2) {
        if (p.size() == 1) {
            auto const & mono = *p.begin();
            if (mono.var == Undef<term_t>::value) {
                // t1 - t2 is a non-zero constant
                VERIFY(not is_zero(mono.coeff));
                return TermTable::false_term;
            }
            // t1 - t2 is c*x for some constant c and variable x
            return term_table->arithmetic_eq_zero(mono.var);
        }
        assert(p.size() == 2);
        auto it = p.begin();
        auto const & mono1 = *it;
        auto const & mono2 = *(++it);
        // p is c1*x1 + c2*x2
        // Simplify (p = 0) to (x2 = -c1/c2) if x1 is UNDEF
        if (mono1.var == Undef<term_t>::value) {
            VERIFY(not is_zero(mono1.coeff) and not is_zero(mono2.coeff));
            term_t const coeff = term_table->arithmetic_constant(-mono1.coeff / mono2.coeff);
            return direct_arithmetic_binary_equality(mono2.var, coeff);
        }
        // NOTE that x2 can never be UNDEF, because UNDEF (constant monomial) is always the first one
        VERIFY(mono2.var != Undef<term_t>::value);
        // Simplify (p = 0) to (x1 = x2) if c1 + c2 = 0
        if (is_zero(mono1.coeff + mono2.coeff)) {
            return direct_arithmetic_binary_equality(mono1.var, mono2.var);
        }
    }
    // TODO: Normalize the polynomial!
    term_t const t = converter.poly_to_term(p);
    return term_table->arithmetic_eq_zero(t);
}

term_t TermManager::arithmetic_zero() const {
    return term_table->zero_term;
}

term_t TermManager::mk_ite(term_t i, term_t t, term_t e)
{
    assert(get_type(i) == type_t::bool_type());
    type_t type1 = get_type(t);
    if (get_type(e) != type1)
    {
        throw std::invalid_argument("Types in ITE do not match!");
    }
    if (type1 == type_t::bool_type())
    {
        return mk_bool_ite(i, t, e);
    }
    else if (type1 == type_t::real_type())
    {
        return mk_arithmetic_ite(i, t, e);
    }
    std::unreachable();
}

/*
 * Simplifications:
 *  ite c t t        --> t
 *  ite true t e     --> t
 *  ite false t e    --> e
 *
 *  ite c t (not t)  --> (c == t)
 *
 *  ite c c e        --> c or e
 *  ite c t c        --> c and t
 *  ite c (not c) e  --> (not c) and e
 *  ite c t (not c)  --> (not c) or t
 *
 *  ite c true e     --> c or e
 *  ite c false e    --> (not c) and e
 *  ite c t false    --> c and t
 *  ite c t true     --> (not c) or t
 *
 * Otherwise:
 *  ite (not c) t e  --> ite c e t
 */
term_t TermManager::mk_bool_ite(term_t c, term_t t, term_t e)
{
    if (t == e) return t;
    if (c == TermTable::true_term) return t;
    if (c == TermTable::false_term) return e;

    if (t == opposite_term(e)) return mk_iff(c, t);

    if (c == t) return mk_binary_or(t, e);
    if (c == e) return mk_binary_and(e, t);
    if (c == opposite_term(t)) return mk_binary_and(t, e);
    if (c == opposite_term(e)) return mk_binary_or(e, t);

    if (t == TermTable::true_term) return mk_binary_or(c, e);
    if (t == TermTable::false_term) return mk_binary_and(opposite_term(c), e);
    if (e == TermTable::false_term) return mk_binary_and(c, t);
    if (e == TermTable::true_term) return mk_binary_or(opposite_term(c), t);

    if (is_negated(c))
    {
        c = opposite_term(c);
        std::swap(t,e);
    }
    // TODO: Implement handling in TermTable
    return mk_binary_and(mk_implies(c, t), mk_implies(opposite_term(c), e));
    //return TermTable->ite_term(c,t,e);
}

term_t TermManager::mk_arithmetic_ite(term_t c, term_t t, term_t e)
{
    if (c == TermTable::true_term) return t;
    if (c == TermTable::false_term) return e;

    if (is_negated(c))
    {
        c = opposite_term(c);
        std::swap(t, e);
    }
    // An ite with the same condition inside a branch is one of its own branches there
    if (is_ite(t) and get_args(t)[0] == c) { t = get_args(t)[1]; }
    if (is_ite(e) and get_args(e)[0] == c) { e = get_args(e)[2]; }
    if (t == e) return t;

    return term_table->arithmetic_ite(c, t, e);
}

bool TermManager::is_negated(term_t t) const {
    return terms::is_negated(t);
}


type_t TermManager::mk_new_type(std::string name) {
    return type_table->mk_new_type(std::move(name));
}

type_t TermManager::get_function_type(type_t range, std::span<const type_t> domain) {
    return type_table->get_function_type(range, domain);
}

term_t TermManager::get_true_term() const {
    return TermTable::true_term;
}

term_t TermManager::get_false_term() const {
    return TermTable::false_term;
}

bool TermManager::has_bool_type(term_t t) const {
    return get_type(t) == type_t::bool_type();
}

term_t TermManager::mk_not(term_t const t) {
    return opposite_term(t);
}

} // namespace samet::terms
