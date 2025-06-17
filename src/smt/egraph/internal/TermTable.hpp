#ifndef TERMTABLE_HPP
#define TERMTABLE_HPP

#include <smt/egraph/Types.hpp>

#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace samet::smt::egraph {

enum struct TermKind : uint32_t {EQUALITY, APPLY};

struct CompositeDescriptor {
    // TODO: Add id = eterm_t of this composite term?
    using tag_t = uint32_t;
    tag_t tag;
    std::vector<occ_t> children;
    static tag_t make_tag(TermKind kind, uint32_t arity);
    static tag_t make_equality_tag();
    static tag_t make_apply_tag(uint32_t arity);

    [[nodiscard]] bool is_equality() const;
    [[nodiscard]] bool is_apply() const;

    [[nodiscard]] std::pair<occ_t, occ_t> get_equality_args() const;
    [[nodiscard]] std::vector<occ_t> const & get_apply_args() const;
};

class Descriptor {
public:
    [[nodiscard]] bool is_variable() const;
    [[nodiscard]] bool is_constant() const;
    [[nodiscard]] bool is_composite() const;

    [[nodiscard]] CompositeDescriptor const & get_composite_descriptor() const;

    static Descriptor make_variable_descriptor();
    static Descriptor make_constant_descriptor();
    static Descriptor make_apply_composite_descriptor(occ_t f, std::span<const occ_t> args);
    static Descriptor make_equality_descriptor(occ_t lhs, occ_t rhs);
    ~Descriptor() { if (is_composite()) delete value; }
    Descriptor() = default;
    Descriptor(Descriptor const &) = delete;
    Descriptor(Descriptor && other) noexcept : value(std::exchange(other.value, nullptr)) {}
    Descriptor & operator=(Descriptor const &) = delete;
    Descriptor & operator=(Descriptor &&) = delete;
private:
    // Deliberately going for C-style tricks
    CompositeDescriptor * value;
};

/**
 * Stores information about individual terms declared in the EGraph.
 * Terms are represented by indices into this table (`eterm_t`).
 */
class TermTable {
public:
    eterm_t allocate_term(Descriptor descriptor);
    void initialize_eclass(eterm_t, eclass_t);
    void set_eclass_label(occ_t o, eclass_label_t l);
    [[nodiscard]] eclass_label_t get_eclass_label(eterm_t t) const;
    [[nodiscard]] eclass_label_t get_eclass_label(occ_t o) const;
    [[nodiscard]] eclass_t get_eclass(eterm_t t) const;
    [[nodiscard]] eclass_t get_eclass(occ_t o) const;
    [[nodiscard]] occ_t get_next(occ_t o) const;

    [[nodiscard]] Descriptor const & get_descriptor(eterm_t t) const;

    [[nodiscard]] static eclass_label_t true_eclass_label() { return eclass_label_t{0}; }


    /*
     * Subroutines for merging two equivalence classes
     */

    void update_label_for_eclass_of_term(occ_t, eclass_label_t);

    void merge_linked_lists(occ_t, occ_t);
private:
    [[nodiscard]] bool is_valid(occ_t) const;
    [[nodiscard]] bool is_valid(eterm_t) const;

    void set_next(occ_t predecessor, occ_t successor);

    /// eclass_labels[t] is the equivalence class (label) for t
    std::vector<eclass_label_t> eclass_labels;
    /// next[t] is the next element in the equivalence class of t
    std::vector<occ_t> next;
    std::vector<Descriptor> descriptors;
};
} // namespace


#endif //TERMTABLE_HPP
