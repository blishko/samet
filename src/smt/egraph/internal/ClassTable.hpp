#ifndef CLASSTABLE_HPP
#define CLASSTABLE_HPP

#include "UseVector.hpp"

#include <smt/egraph/Types.hpp>

#include <vector>

namespace samet::smt::egraph {

class CompositeDescriptor;
/**
 * Equivalence classes.
 * For each equivalence class c, we store
 * - root[c] - class' representative (a term occurrence)
 * - parents[c] - composites that contain a term t whose class is c
 */
class ClassTable {
public:
    eclass_t create_class_for_new_term(eterm_t t);

    [[nodiscard]] UseVector const & get_parents(eclass_t) const;
    [[nodiscard]] UseVector & get_parents(eclass_t);
    void remove_except(eterm_t t, eclass_t c);
    void remove_except(occ_t o, eclass_t c) { remove_except(term_of_occurrence(o), c); }
private:
    [[nodiscard]] bool is_valid(eclass_t) const;
    std::vector<occ_t> roots;
    std::vector<UseVector> parents;
};
} // namespace



#endif //CLASSTABLE_HPP
