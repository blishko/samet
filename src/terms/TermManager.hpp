#ifndef SAMET_TERM_MANAGER_HPP
#define SAMET_TERM_MANAGER_HPP

#include "TermTypes.hpp"

#include <numbers/Rationals.hpp>

#include <memory>
#include <optional>
#include <span>


namespace samet::terms {

class TermTable;
class TypeTable;

/**
 * Class for creating and querying terms. This is an outward facing class which wraps the internal
 * Term table. It performs some normalization to avoid having multiple representation of semantically
 * equivalent terms.
 */
class TermManager {
    std::unique_ptr<TermTable> term_table;
    std::unique_ptr<TypeTable> type_table;

public:
    TermManager();
    ~TermManager();

    /**
     * Gets the term using the name of the operation and a list of argument terms.
     * Generic method that delegates the work to specific methods for each operation.
     * @param op name of the operation (function symbol)
     * @param args argument list
     * @return handle to the corresponding composite term
     */
    term_t mk_term(std::string const& op, std::span<term_t> args, bool not_app = false);

    /**
     * Gets the term of the specified kind with the given list of argument terms
     * @param kind the kind of the term
     * @param args the argument list
     * @return handle to the corresponding composite term
     */
    term_t mk_term(Kind kind, std::span<term_t> args);

    /**
     * Gets the equality term for the list of arguments.
     * At the moment only binary equality is supported.
     * @param args terms that are to be equal
     * @return the equality term
     */
    term_t mk_eq(std::span<term_t> args);

    /**
     * Gets the equality of the two terms.
     * The equality may be normalized. This means that it not necessarily true that LHS is t1
     * and RHS is t2.
     *
     * @param t1 first term
     * @param t2 second term
     * @return the equality term that is equivalent to "t1 = t2"
     */
    term_t mk_binary_eq(term_t t1, term_t t2);

    /**
     * Creates a fresh uninterpreted constant of the given type
     *
     * @param type type of the constant
     * @return term representation of the constant
     */
    term_t mk_uninterpreted_constant(type_t type);
    term_t mk_boolean_uninterpreted_constant();

    term_t mk_app(std::string const& name, type_t ret_type, std::span<term_t> args);
    term_t mk_app(std::span<term_t> args);

    /*
     * Boolean terms
     */

    term_t mk_or(std::span<term_t> args);
    term_t mk_and(std::span<term_t> args);

    term_t mk_binary_or(term_t x, term_t y);
    term_t mk_binary_and(term_t x, term_t y);
    term_t mk_implies(term_t x, term_t y);
    term_t mk_iff(term_t t1, term_t t2);
    term_t mk_xor(term_t t1, term_t t2);
    static term_t mk_not(term_t t);


    /*
     * Arithmetic terms
     */

    term_t mk_integer_constant(std::string const & str);

    term_t mk_rational_constant(std::string const & str);
    term_t mk_rational_constant(std::int64_t numerator, std::int64_t denumerator = 1);
    term_t mk_rational_constant(Rational const &);

    term_t mk_arithmetic_eq(term_t t1, term_t t2);

    term_t mk_arithmetic_geq(term_t t1, term_t t2);

    term_t mk_arithmetic_leq(term_t t1, term_t t2);

    term_t mk_arithmetic_gt(term_t t1, term_t t2);

    term_t mk_arithmetic_lt(term_t t1, term_t t2);

    term_t mk_arithmetic_minus(term_t t1, term_t t2);

    term_t mk_unary_minus(term_t t);

    term_t mk_arithmetic_plus(std::span<const term_t> args);
    term_t mk_arithmetic_plus(term_t t1, term_t t2);

    term_t mk_arithmetic_times(std::span<const term_t> args);
    term_t mk_arithmetic_times(term_t t1, term_t t2);

    term_t mk_divides(term_t t1, term_t t2);

    term_t mk_ite(term_t i, term_t t, term_t e);

    /*
     * term names
     */
    void set_term_name(term_t t, std::string const& name);
    [[nodiscard]] std::optional<std::string_view> get_term_name(term_t t) const;
    std::optional<term_t> get_term_by_name(std::string const& name);

    /*
     * term queries
     */

    [[nodiscard]] type_t get_type(term_t term) const;

    [[nodiscard]] std::span<const term_t> get_args(term_t term) const;

    [[nodiscard]] term_t get_fnc_symbol(term_t term) const;

    [[nodiscard]] Kind get_kind(term_t term) const;

    [[nodiscard]] bool is_negated(term_t) const;

    [[nodiscard]] Rational const& arithmetic_constant_value(term_t) const;

    [[nodiscard]] bool is_arithmetic_constant(term_t t) const;

    [[nodiscard]] bool is_uninterpreted_constant(term_t) const;

    [[nodiscard]] bool is_uninterpreted(term_t) const;

    [[nodiscard]] bool is_arithmetic_product(term_t) const;

    [[nodiscard]] bool is_arithmetic_polynomial(term_t) const;

    [[nodiscard]] bool is_ite(term_t) const;

    [[nodiscard]] bool is_app(term_t) const;

    [[nodiscard]] bool has_bool_type(term_t) const;

    [[nodiscard]] term_t var_of_product(term_t arithmetic_product) const;

    [[nodiscard]] Rational const& coeff_of_product(term_t arithmetic_product) const;

    [[nodiscard]] term_t get_true_term() const;
    [[nodiscard]] term_t get_false_term() const;
    /*
     *  Types
     */

    type_t mk_new_type(std::string name);
    type_t get_function_type(type_t range, std::span<const type_t> domain);
    type_t get_function_type(type_t const range, std::initializer_list<type_t> domain) {
        return get_function_type(range, std::span(domain));
    }
private:
    term_t mk_bool_ite(term_t i, term_t t, term_t e);
    term_t mk_arithmetic_ite(term_t i, term_t t, term_t e);
    [[nodiscard]]
    term_t arithmetic_zero() const;

    term_t direct_arithmetic_binary_equality(term_t t1, term_t t2);

    // Helper method for polynomials, determines if a term can be treated as a variable
    // This includes variables (KIND::UNINTERPRETED_TERM) and ITEs
    [[nodiscard]] bool is_var_like(term_t t) const;

};
} // namespace samet::terms

#endif // SAMET_TERM_MANAGER_HPP
