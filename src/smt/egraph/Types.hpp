#ifndef TYPES_HPP
#define TYPES_HPP

#include <compare>
#include <cstdint>

namespace samet::smt::egraph {

struct eterm_t {
    using value_type = int32_t;
    value_type x;

    friend auto operator<=>(eterm_t, eterm_t) = default;
    static eterm_t null_value() { return {-1}; }
};

struct occ_t {
    int32_t x;

    friend auto operator<=>(occ_t, occ_t) = default;
};

[[nodiscard]] inline occ_t positive_occurrence(eterm_t const t) { return {t.x << 1}; }
[[nodiscard]] inline occ_t negative_occurrence(eterm_t const t) { return {(t.x << 1) | 1}; }
[[nodiscard]] inline occ_t opposite_occurrence(occ_t const o) { return {o.x ^ 1}; }

[[nodiscard]] inline eterm_t term_of_occurrence(occ_t const o) { return {o.x >> 1}; }

/// 0 for positive occurrence, 1 for negative occurrence
[[nodiscard]] inline uint32_t polarity_of_occurrence(occ_t const o) { return o.x & 1; }

[[nodiscard]] inline bool is_positive_occurrence(occ_t const o) { return (static_cast<uint32_t>(o.x) & 0x1u) == 0; }
[[nodiscard]] inline bool is_negative_occurrence(occ_t const o) { return not is_positive_occurrence(o); }

[[nodiscard]] inline occ_t true_occurrence() { return {0}; }

/**
 * Equivalence classes
 */

struct eclass_t {
    using value_type = int32_t;
    value_type value;

    friend auto operator<=>(eclass_t, eclass_t) = default;

    /// The equivalence class of boolean constants (positive label for True, negative label for False)
    static eclass_t bool_constant_class() { return {0}; }
};

/**
 * We need(?) to consider positive and negative version of (boolean) equivalence classes
 */
struct eclass_label_t {
    int32_t value;

    friend auto operator<=>(eclass_label_t, eclass_label_t) = default;
    static eclass_label_t no_eclass_label() { return {-1}; }
};

inline eclass_label_t positive_label(eclass_t c) {
  return {c.value << 1};
}

inline eclass_label_t negative_label(eclass_t c) {
  return {(c.value << 1) | 1};
}

inline eclass_t class_of(eclass_label_t l) {
  return {l.value >> 1};
}

inline bool is_positive_label(eclass_label_t l) {
    return (l.value & 1) == 0;
}

inline eclass_label_t opposite_label(eclass_label_t l) {
    return {l.value ^ 1};
}
} // namespace

#endif //TYPES_HPP
