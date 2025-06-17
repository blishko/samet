#include "TermTable.hpp"

#include <cassert>

namespace samet::smt::egraph {

bool TermTable::is_valid(eterm_t const t) const {
    return eclass_labels.size() > t.x;
}

bool TermTable::is_valid(occ_t const o) const {
    return is_valid(term_of_occurrence(o));
}


eterm_t TermTable::allocate_term(Descriptor descriptor) {
    eterm_t const t{static_cast<eterm_t::value_type>(descriptors.size())};
    descriptors.push_back(std::move(descriptor));
    next.push_back(positive_occurrence(t));
    eclass_labels.push_back(eclass_label_t::no_eclass_label());
    return t;
}

void TermTable::initialize_eclass(eterm_t const t, eclass_t const c) {
    assert(is_valid(t));
    assert(eclass_labels[t.x] == eclass_label_t::no_eclass_label());
    eclass_labels[t.x] = positive_label(c);
}

void TermTable::set_eclass_label(occ_t const o, eclass_label_t l) {
    assert(is_valid(o));
    if (is_negative_occurrence(o)) { l = opposite_label(l); }
    eclass_labels[term_of_occurrence(o).x] = l;
}


eclass_label_t TermTable::get_eclass_label(eterm_t const t) const {
    assert(is_valid(t));
    return eclass_labels[t.x];
}

eclass_label_t TermTable::get_eclass_label(occ_t const o) const {
    auto term_label = get_eclass_label(term_of_occurrence(o));
    if (is_negative_occurrence(o)) { return opposite_label(term_label); }
    return term_label;
}

eclass_t TermTable::get_eclass(eterm_t const t) const {
    return class_of(get_eclass_label(t));
}

eclass_t TermTable::get_eclass(occ_t const o) const {
    return get_eclass(term_of_occurrence(o));
}

occ_t TermTable::get_next(occ_t const o) const {
    assert(is_valid(o));
    occ_t const next_occ = next[term_of_occurrence(o).x];
    if (is_negative_occurrence(o)) { return opposite_occurrence(next_occ); }
    return next_occ;
}

void TermTable::set_next(occ_t predecessor, occ_t successor) {
    if (is_negative_occurrence(predecessor)) {
        successor = opposite_occurrence(successor);
    }
    next[term_of_occurrence(predecessor).x] = successor;
}


void TermTable::update_label_for_eclass_of_term(occ_t const o, eclass_label_t const l) {
    auto current = o;
    do {
        set_eclass_label(current, l);
        current = get_next(current);
    } while (current != o);
}

void TermTable::merge_linked_lists(occ_t const o1, occ_t const o2) {
    assert(is_valid(o1));
    assert(is_valid(o2));
    // Equiv classes are merged simply by swapping the next pointers of these two terms
    auto next_of_o1 = get_next(o1);
    set_next(o1, get_next(o2));
    set_next(o2, next_of_o1);
}


Descriptor const & TermTable::get_descriptor(eterm_t const t) const {
    assert(descriptors.size() > t.x);
    return descriptors[t.x];
}

bool Descriptor::is_variable() const {
    return (reinterpret_cast<uintptr_t>(value) & 3) == 1;
}

bool Descriptor::is_composite() const {
    return (reinterpret_cast<uintptr_t>(value) & 1) == 0;
}

bool Descriptor::is_constant() const {
    return (reinterpret_cast<uintptr_t>(value) & 3) == 3;
}

Descriptor Descriptor::make_apply_composite_descriptor(occ_t f, std::span<const occ_t> args) {
    Descriptor d;
    auto const composite = new CompositeDescriptor();
    composite->tag = CompositeDescriptor::make_apply_tag(args.size() + 1);
    composite->children.resize(args.size() + 1);
    composite->children[0] = f;
    std::copy(args.begin(), args.end(), composite->children.begin() + 1);
    d.value = composite;
    return d;
}

Descriptor Descriptor::make_equality_descriptor(occ_t lhs, occ_t rhs) {
    Descriptor d;
    auto const composite = new CompositeDescriptor();
    composite->tag = CompositeDescriptor::make_equality_tag();
    composite->children.resize(2);
    composite->children[0] = lhs;
    composite->children[1] = rhs;
    d.value = composite;
    return d;
}

Descriptor Descriptor::make_variable_descriptor() {
    Descriptor d;
    d.value = reinterpret_cast<CompositeDescriptor *>(1);
    return d;
}

Descriptor Descriptor::make_constant_descriptor() {
    Descriptor d;
    d.value = reinterpret_cast<CompositeDescriptor *>(3);
    return d;
}

namespace {
constexpr char TAG_BITS = 3;
constexpr uint32_t TAG_MASK = (static_cast<uint32_t>(1) << TAG_BITS) - 1;
}

CompositeDescriptor::tag_t CompositeDescriptor::make_tag(TermKind const kind, uint32_t const arity) {
    // TODO: assert max value for arity
    tag_t res = arity << TAG_BITS;
    res |= std::to_underlying(kind);
    return res;
}

CompositeDescriptor::tag_t CompositeDescriptor::make_equality_tag() {
    return make_tag(TermKind::EQUALITY, 2);
}

CompositeDescriptor::tag_t CompositeDescriptor::make_apply_tag(uint32_t const arity) {
    return make_tag(TermKind::APPLY, arity);
}


CompositeDescriptor const & Descriptor::get_composite_descriptor() const {
    assert(is_composite());
    return *value;
}

bool CompositeDescriptor::is_apply() const {
    std::underlying_type_t<TermKind> const kind = tag & TAG_MASK;
    return kind == std::to_underlying(TermKind::APPLY);
}

bool CompositeDescriptor::is_equality() const {
    std::underlying_type_t<TermKind> const kind = tag & TAG_MASK;
    return kind == std::to_underlying(TermKind::EQUALITY);
}

std::vector<occ_t> const & CompositeDescriptor::get_apply_args() const {
    assert(is_apply());
    return children;
}

std::pair<occ_t, occ_t> CompositeDescriptor::get_equality_args() const {
    assert(is_equality());
    assert(children.size() == 2);
    return {children[0], children[1]};
}

} // namespace