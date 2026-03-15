#ifndef SAMET_TERM_TYPES_H
#define SAMET_TERM_TYPES_H

#include <compare>
#include <cstdint>
#include <functional>

namespace samet::terms {

/**
 * A type representing terms which serves as a lightweight handle.
 * To get information about the underlying term, the corresponding term table must be queried
 * using this handle.
 *
 * The handle is represented with a 32-bit integer.
 * As an optimization, the least significant bit defines the polarity of the term.
 * Only boolean terms could possibly have this bit set to 1 (which represents the negation of the
 * underlying term). The advantage is that negative terms do not have to stored explicitly
 * in the term table.
 *
 */
struct term_t {
    int32_t x;

    friend auto operator<=>(term_t, term_t) = default;
};

struct type_t {
    int32_t x;
    friend auto operator<=>(type_t, type_t) = default;
    static type_t bool_type() { return type_t{1}; }
    static type_t real_type() { return type_t{2}; }
};

/// Helper functions for dealing with terms
inline constexpr int32_t index_of(term_t t) { return t.x >> 1; }

inline constexpr uint32_t is_negated(term_t t) { return static_cast<uint32_t>(t.x) & 1; }

inline constexpr term_t opposite_term(term_t t) { return term_t{t.x ^ 1}; }

inline constexpr term_t positive_term(int32_t i) { return term_t{i << 1}; }

inline constexpr term_t positive_term(term_t t) { return positive_term(index_of(t)); }

inline constexpr term_t negative_term(int32_t i) { return term_t{(i << 1) | 1}; }

inline constexpr term_t negative_term(term_t t) { return negative_term(index_of(t)); }

/**
 * An enumeration of different kinds of terms
 */
enum class Kind {
    /*
     * Constants
     */
    CONSTANT_TERM,  // constant of uninterpreted/scalar/boolean types
    ARITH_CONSTANT, // rational constant

    /*
     * Non-constant, atomic terms
     */
    UNINTERPRETED_TERM, // (i.e., global variables, can't be bound).

    /*
     * Composites
     */
    ITE_TERM,      // if-then-else
    APP_TERM,      // application of an uninterpreted function
    EQ_TERM,       // equality
    DISTINCT_TERM, // distinct t_1 ... t_n
    OR_TERM,       // n-ary OR
    XOR_TERM,      // n-ary XOR

    ARITH_EQ_ATOM,        // atom t == 0
    ARITH_GE_ATOM,        // atom t >= 0
    ARITH_BINARY_EQ_ATOM, // equality: (t1 == t2)  (between two arithmetic terms, LHS is always a variable!)

    // Polynomials
    ARITH_PRODUCT, // arithmetic product
    ARITH_POLY,    // polynomial with rational coefficients (more than one (product) monomial)
};
} // namespace samet::terms



template<> struct std::hash<samet::terms::term_t> {
    size_t operator()(samet::terms::term_t const t) const noexcept { return std::hash<int32_t>()(t.x); }
};

#endif // SAMET_TERM_TYPES_H
