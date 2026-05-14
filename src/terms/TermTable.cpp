#include "TermTable.hpp"

namespace samet::terms {

term_t TermTable::true_term = term_t{0};
term_t TermTable::false_term = term_t{1};
term_t TermTable::zero_term = term_t{2};

TermTable::TermTable()
{
    add_primitive_terms();
}

composite_term_descriptor_t::composite_term_descriptor_t(std::span<const term_t> args)
    : m_args(args.begin(), args.end())
{
}

std::unique_ptr<composite_term_descriptor_t>
composite_term_descriptor_t::make(std::span<const term_t> args)
{
    return std::unique_ptr<composite_term_descriptor_t>(new composite_term_descriptor_t(args));
}

std::unique_ptr<rational_term_descriptor_t>
rational_term_descriptor_t::make(Rational const& val)
{
    return std::unique_ptr<rational_term_descriptor_t>(new rational_term_descriptor_t(val));
}

std::unique_ptr<constant_term_descriptor_t>
constant_term_descriptor_t::make(int32_t index)
{
    return std::unique_ptr<constant_term_descriptor_t>(new constant_term_descriptor_t(index));
}

/// Hash helpers
namespace {
uint64_t hash_composite_term(Kind kind, std::span<const term_t> args) {
    std::hash<int32_t> hasher;
    uint64_t result = hasher(static_cast<std::underlying_type<Kind>::type>(kind));
    for (term_t arg : args) {
        result = result * 31 + hasher(arg.x);
    }
    return result;
}

uint64_t hash_integer_term(Kind kind, type_t tau, int32_t index) {
    std::hash<int32_t> hasher;
    uint64_t result = hasher(static_cast<std::underlying_type<Kind>::type>(kind));
    result = result * 31 + hasher(tau.x);
    result = result * 31 + hasher(index);
    return result;
}

uint64_t hash_rational(Rational const& value) {
    return Rational::hash(value);
}
}


Kind TermTable::get_kind(term_t t) const { return inner_table[index_of(t)].kind; }

type_t TermTable::get_type(term_t t) const { return inner_table[index_of(t)].type; }

term_descriptor_t const& TermTable::get_descriptor(term_t t) const { return *inner_table[index_of(t)].descriptor; }

term_t TermTable::construct_composite(Kind kind, type_t type, std::span<const term_t> args)
{
    auto term = composite_term_descriptor_t::make(args);
    auto index = static_cast<int32_t>(inner_table.size()); // TODO: Check Max term count
    this->inner_table.push_back(Term{kind, type, std::move(term)});
    return positive_term(index);
}

term_t TermTable::construct_rational(Kind kind, type_t type, Rational const& value)
{
    auto term = rational_term_descriptor_t::make(value);
    auto index = static_cast<int32_t>(inner_table.size()); // TODO: Check Max term count
    this->inner_table.push_back(Term{kind, type, std::move(term)});
    return positive_term(index);
}

term_t TermTable::construct_constant(Kind kind, type_t type, int32_t index)
{
    auto term = constant_term_descriptor_t::make(index);
    auto term_index = static_cast<int32_t>(inner_table.size()); // TODO: Check Max term count
    this->inner_table.push_back(Term{kind, type, std::move(term)});
    return positive_term(term_index);
}

term_t TermTable::construct_uninterpreted_constant(type_t type)
{
    auto term_descriptor = std::unique_ptr<term_descriptor_t>();
    auto term_index = static_cast<int32_t>(inner_table.size()); // TODO: Check Max term count
    this->inner_table.push_back(Term{Kind::UNINTERPRETED_TERM, type, std::move(term_descriptor)});
    return positive_term(term_index);
}

void TermTable::add_primitive_terms()
{
    assert(inner_table.empty());
    // inner_table.push_back(Term{Kind::RESERVED_TERM, types::null_type, nullptr}); // TODO: Why was this needed?

    term_t allocated_true_term = constant_term(type_t::bool_type(), 0);
    assert(allocated_true_term == true_term);
    (void)allocated_true_term;

    term_t allocated_zero = arithmetic_constant(Rational(0));
    assert(allocated_zero == zero_term);
    (void)allocated_zero;
}

term_t TermTable::constant_term(type_t tau, int32_t index)
{
    Constant_term_proxy proxy{Kind::CONSTANT_TERM, tau, hash_integer_term(Kind::CONSTANT_TERM, tau, index), *this, index};
    return known_terms.get_constant_term(proxy);
}

term_t TermTable::arithmetic_constant(Rational const& value)
{
    Rational_proxy proxy{hash_rational(value), *this, value};
    return known_terms.get_rational_term(proxy);
}

term_t TermTable::or_term(std::span<term_t> args)
{
    Composite_term_proxy proxy{Kind::OR_TERM, type_t::bool_type(), hash_composite_term(Kind::OR_TERM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_product(Rational const& coeff, term_t var)
{
    assert(
        is_uninterpreted_constant(var) or
        ((is_ite(var) or is_app(var)) and get_type(var) == type_t::real_type()));
    term_t coeff_term = arithmetic_constant(coeff);
    std::array<term_t, 2> args{coeff_term, var};
    Composite_term_proxy proxy{Kind::ARITH_PRODUCT, type_t::real_type(), hash_composite_term(Kind::ARITH_PRODUCT, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_polynomial(std::span<const term_t> args)
{
    assert(args.size() >= 2);
    Composite_term_proxy proxy{Kind::ARITH_POLY, type_t::real_type(), hash_composite_term(Kind::ARITH_POLY, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_geq_zero(term_t t)
{
    assert(get_type(t) == type_t::real_type());
    std::array<term_t, 1> args{t};
    Composite_term_proxy proxy{Kind::ARITH_GE_ATOM, type_t::bool_type(), hash_composite_term(Kind::ARITH_GE_ATOM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_eq_zero(term_t t)
{
    assert(get_type(t) == type_t::real_type());
    std::array<term_t, 1> args{t};
    Composite_term_proxy proxy{Kind::ARITH_EQ_ATOM, type_t::bool_type(), hash_composite_term(Kind::ARITH_EQ_ATOM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_binary_eq(term_t t1, term_t t2)
{
    assert(get_type(t1) == type_t::real_type());
    assert(get_type(t2) == type_t::real_type());
    assert(get_kind(t1) == Kind::UNINTERPRETED_TERM or get_kind(t1) == Kind::ITE_TERM or get_kind(t1) == Kind::APP_TERM);
    assert(get_kind(t2) != Kind::ARITH_PRODUCT and get_kind(t2) != Kind::ARITH_POLY);
    std::array<term_t, 2> args{t1, t2};
    Composite_term_proxy proxy{Kind::ARITH_BINARY_EQ_ATOM, type_t::bool_type(), hash_composite_term(Kind::ARITH_BINARY_EQ_ATOM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::arithmetic_ite(term_t c, term_t t, term_t e)
{
    assert(get_type(c) == type_t::bool_type());
    assert(get_type(t) == type_t::real_type());
    assert(get_type(e) == type_t::real_type());
    std::array<term_t, 3> args{c,t,e};
    Composite_term_proxy proxy{Kind::ITE_TERM, type_t::real_type(), hash_composite_term(Kind::ITE_TERM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

term_t TermTable::app_term(type_t ret_type, std::span<term_t> args) {
    Composite_term_proxy proxy{Kind::APP_TERM, ret_type, hash_composite_term(Kind::APP_TERM, args), *this, args};
    return known_terms.get_composite_term(proxy);
}

/*
 * Declare a new uninterpreted constant of the given type.
 * Always creates a fresh term!
 */
term_t TermTable::new_uninterpreted_constant(type_t tau)
{
    // TODO: This does not insert the term into the hash table; Should it be inserted?
    return construct_uninterpreted_constant(tau);
}

void TermTable::set_term_name(term_t t, std::string const& name)
{
    {
        auto [it, inserted] = symbol_table.insert({name, t});
        assert(inserted);
        (void)inserted;
    }

    {
        auto [it, inserted] = name_table.insert({t, name});
        assert(inserted);
        (void)inserted;
    }
}

std::optional<std::string_view> TermTable::get_term_name(term_t t) const
{
    auto it = name_table.find(t);
    if (it != name_table.end())
        return std::make_optional(std::string_view{it->second});
    if (get_kind(t) == Kind::APP_TERM)
        return get_term_name(get_fnc_symbol(t));
    return std::nullopt;
}

std::optional<term_t> TermTable::get_term_by_name(std::string const& name) const
{
    auto it = symbol_table.find(name);
    return it != symbol_table.end() ? std::make_optional(it->second) : std::nullopt;
}

/*
 * Queries on terms
 */

bool TermTable::is_arithmetic_constant(term_t t) const
{
    return this->inner_table[index_of(t)].kind == Kind::ARITH_CONSTANT;
}

Rational const& TermTable::arithmetic_constant_value(term_t t) const
{
    assert(is_arithmetic_constant(t));
    auto const& descriptor = static_cast<rational_term_descriptor_t const&>(*this->inner_table[index_of(t)].descriptor);
    return descriptor.value();
}

bool TermTable::is_uninterpreted_constant(term_t t) const
{
    return get_kind(t) == Kind::UNINTERPRETED_TERM;
}

bool TermTable::is_arithmetic_product(term_t t) const
{
    return get_kind(t) == Kind::ARITH_PRODUCT;
}

bool TermTable::is_arithmetic_polynomial(term_t t) const
{
    return get_kind(t) == Kind::ARITH_POLY;
}

bool TermTable::is_ite(term_t t) const
{
    return get_kind(t) == Kind::ITE_TERM;
}

bool TermTable::is_app(term_t t) const
{
    return get_kind(t) == Kind::APP_TERM;
}

term_t TermTable::var_of_product(term_t t) const
{
    assert(is_arithmetic_product(t));
    auto const& descriptor = static_cast<composite_term_descriptor_t const&>(*this->inner_table[index_of(t)].descriptor);
    assert(descriptor.size() == 2);
    return descriptor.args()[1];
}

Rational const& TermTable::coeff_of_product(term_t t) const
{
    assert(is_arithmetic_product(t));
    auto const& descriptor = static_cast<composite_term_descriptor_t const&>(*this->inner_table[index_of(t)].descriptor);
    assert(descriptor.size() == 2);
    return arithmetic_constant_value(descriptor.args()[0]);
}

std::span<const term_t> TermTable::monomials_of(term_t t) const
{
    assert(is_arithmetic_polynomial(t));
    auto const& descriptor = static_cast<composite_term_descriptor_t const&>(*this->inner_table[index_of(t)].descriptor);
    return descriptor.args();
}

term_t TermTable::get_fnc_symbol(term_t t) const {
    assert(get_kind(t) == Kind::APP_TERM);

    term_descriptor_t const& descriptor = get_descriptor(t);
    auto const& composite_descriptor = dynamic_cast<composite_term_descriptor_t const&>(descriptor);
    assert(composite_descriptor.size() != 0);

    return composite_descriptor.args()[0];
}

std::span<const term_t> TermTable::get_args(term_t t) const
{
    auto kind = get_kind(t);

    switch (kind)
    {
        case Kind::ARITH_CONSTANT:
        case Kind::CONSTANT_TERM:
        case Kind::UNINTERPRETED_TERM:
            return {};
        default:
            term_descriptor_t const& descriptor = get_descriptor(t);
            auto const& composite_descriptor = dynamic_cast<composite_term_descriptor_t const&>(descriptor);
            assert(composite_descriptor.size() != 0);

            if (kind == Kind::APP_TERM) {
                return composite_descriptor.args().last(composite_descriptor.size() - 1);
            } else {
                return composite_descriptor.args();
            }
    }
}
}
