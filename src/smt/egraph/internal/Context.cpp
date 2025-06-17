#include "Context.hpp"

#include <utils/Macros.hpp>

#include <algorithm>
#include <cassert>

namespace samet::smt::egraph {

struct ApplyTermProxy {
    occ_t f;
    std::span<const occ_t> args;
    TermTable & term_table;
    [[nodiscard]] uint32_t hash() const;
    [[nodiscard]] bool equals(int32_t ref) const;
    [[nodiscard]] int32_t build() const;
};

struct EqTermProxy {
    occ_t lhs;
    occ_t rhs;
    TermTable & term_table;
    [[nodiscard]] uint32_t hash() const;
    [[nodiscard]] bool equals(int32_t ref) const;
    [[nodiscard]] int32_t build() const;
};

Context::Context() : congruence_table(&term_table) {}

eterm_t Context::make_variable(type_t const tau) {
    eterm_t const t = term_table.allocate_term(Descriptor::make_variable_descriptor());
    insert(t, tau);
    return t;
}

void Context::insert(eterm_t const t, type_t const tau) {
    assert(is_fresh(t));
    if (tau == type_t::bool_type()) {
        // TODO: Do we need to egraph atom (that connects core boolean variable to a boolean term?
    }
    activate(t, tau);
}

void Context::activate(eterm_t const t, type_t tau) {
    assert(is_fresh(t));
    eclass_t const c = class_table.create_class_for_new_term(t);
    term_table.initialize_eclass(t, c);
}


bool Context::is_fresh(eterm_t const t) const {
    return term_table.get_eclass_label(t) == eclass_label_t::no_eclass_label();
}

eterm_t Context::make_eq(occ_t lhs, occ_t rhs) {
    EqTermProxy const proxy{lhs, rhs, term_table};
    int32_t const ref = term_table_proxy.get_object(proxy);
    eterm_t const eq_term{ref};
    if (is_fresh(eq_term)) {
        insert(eq_term, type_t::bool_type());
    }
    return eq_term;
}


eterm_t Context::make_apply(occ_t const f, std::span<const occ_t> const args, type_t const tau) {
    ApplyTermProxy const proxy{f, args, term_table};
    int32_t const ref = term_table_proxy.get_object(proxy);
    eterm_t const apply_term{ref};
    if (is_fresh(apply_term)) {
        insert(apply_term, tau);
    }
    return apply_term;
}

int32_t ApplyTermProxy::build() const {
    return term_table.allocate_term(Descriptor::make_apply_composite_descriptor(f, args)).x;
}

bool ApplyTermProxy::equals(int32_t const ref) const {
    eterm_t t{ref};
    auto const & descriptor = term_table.get_descriptor(t);
    assert(descriptor.is_composite());
    auto const & composite_descriptor = descriptor.get_composite_descriptor();
    return composite_descriptor.tag == CompositeDescriptor::make_tag(TermKind::APPLY, args.size() + 1) and
           composite_descriptor.children.size() == this->args.size() + 1 and
           composite_descriptor.children[0] == this->f and
           std::equal(this->args.begin(), this->args.end(), composite_descriptor.children.begin() + 1);
}

namespace {
uint32_t hash_combine(uint32_t const seed, uint32_t const value) {
    return seed ^ (value + 0x9e3779b9 + (seed << 6) + (seed >> 2));
}
}

uint32_t ApplyTermProxy::hash() const {
    // TODO: Come up with better hashing schemes
    // TODO: Include tag?
    auto hash = static_cast<uint32_t>(f.x);
    for(auto const arg : args) {
        auto const value = static_cast<uint32_t>(arg.x);
        hash = hash_combine(hash, value);
    }
    return hash;
}

int32_t EqTermProxy::build() const {
    return term_table.allocate_term(Descriptor::make_equality_descriptor(lhs, rhs)).x;
}

bool EqTermProxy::equals(int32_t const ref) const {
    eterm_t const eq{ref};
    auto const & descriptor = term_table.get_descriptor(eq);
    assert(descriptor.is_composite());
    auto const & composite_descriptor = descriptor.get_composite_descriptor();
    assert(composite_descriptor.children.size() == 2);
    return composite_descriptor.tag == CompositeDescriptor::make_tag(TermKind::EQUALITY, 2) and
           composite_descriptor.children[0] == lhs and composite_descriptor.children[1] == rhs;
}

uint32_t EqTermProxy::hash() const {
    // TODO: Come up with better hashing schemes
    // TODO: Include tag?
    auto hash = static_cast<uint32_t>(lhs.x);
    hash = hash_combine(hash, static_cast<uint32_t>(rhs.x));
    return hash;
}


void Context::assert_true(eterm_t const t) {
    fact_queue.add_fact({positive_occurrence(t)});
}

void Context::assert_false(eterm_t const t) {
    fact_queue.add_fact({negative_occurrence(t)});
}

Context::Status Context::commit() {
    while (not fact_queue.is_empty()) {
        Fact fact = fact_queue.pop();
        if (is_equal_to_true(fact.term)) { continue; }
        known_equalities.add({fact.term, true_occurrence()});
    }
    return propagate();
}

Context::Status Context::propagate() {
    auto maybe_eq = known_equalities.get_next_to_propagate();
    while (maybe_eq.has_value()) {
        auto eq_record = maybe_eq.value();
        auto res = merge(eq_record.lhs, eq_record.rhs);
        if (res == Status::CONFLICT) {
            // TODO: Clear the rest of the enqueued equalities?
            return Status::CONFLICT;
        }
        maybe_eq = known_equalities.get_next_to_propagate();
    }
    return Status::OK;
}

Context::Status Context::merge(occ_t t1, occ_t t2) {
    if (term_table.get_eclass_label(t1) == term_table.get_eclass_label(t2)) { return Status::OK; }
    if (term_table.get_eclass_label(t1) == opposite_label(term_table.get_eclass_label(t2))) {
        return Status::CONFLICT;
    }
    // Actual merge of the two equivalence classes

    auto c1 = term_table.get_eclass(t1);
    auto c2 = term_table.get_eclass(t2);

    /// We will be processing c2, so swap if c2 is the class of boolean constants or if it has fewer parents
    if (c2 == eclass_t::bool_constant_class() or (c1 != eclass_t::bool_constant_class() and get_number_of_parents(c2) < get_number_of_parents(c1))) {
        std::swap(t1, t2);
        std::swap(c1, c2);
    }

    process_parents_before_merge(c2);

    term_table.update_label_for_eclass_of_term(t2, term_table.get_eclass_label(t1));

    term_table.merge_linked_lists(t1, t2);

    process_parents_after_merge(c2);

    // TODO:
    // Note the operation on the undo stack

    // TODO:
    // Update the explanation tree

    return Status::OK;
}

std::size_t Context::get_number_of_parents(eclass_t c) const {
    return class_table.get_parents(c).get_number_of_parents();
}



std::size_t Context::make_checkpoint() {
    TODO;
}

bool Context::is_equal_to_true(occ_t const o) const {
    return term_table.get_eclass_label(o) == TermTable::true_eclass_label();
}

/// Removes parents of @c from the use vectors and signature table because their signature is about to change
void Context::process_parents_before_merge(eclass_t c) {
    auto & parents = class_table.get_parents(c);
    parents.for_each_entry([&](UseVector::Entry const & entry) {
        auto parent = entry.get_value();
        assert(congruence_table.has(parent));
        congruence_table.remove(parent);
        class_table.remove_except(parent, c);
    });
}

void Context::process_parents_after_merge(eclass_t const c) {
    UseVector & parents = class_table.get_parents(c);
    parents.for_each_entry([&](UseVector::Entry & entry) {
        auto const parent = entry.get_value();
        auto const actual_value = congruence_table.try_insert(parent);
        if (actual_value != parent) {
            // new congruence discovered -> propagate!
            known_equalities.add({positive_occurrence(parent), positive_occurrence(actual_value)});
            entry.mark();
        } else {
            // attach composite again
            auto const & descriptor = term_table.get_descriptor(parent);
            assert(descriptor.is_composite());
            auto const & composite = descriptor.get_composite_descriptor();
            for (auto it = composite.children.begin(); it != composite.children.end(); ++it) {
                eclass_t child_eclass = term_table.get_eclass(*it);
                // only add parent if it was not added because of earlier child
                if (std::any_of(composite.children.begin(), it, [&](occ_t const other) {
                    return term_table.get_eclass(other) == child_eclass;
                })) {
                    // TODO: Indicate somehow this duplicate?
                } else {
                    class_table.get_parents(child_eclass).add(parent);
                }
            }
        }
    });
}
















}