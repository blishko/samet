#ifndef CONTEXT_HPP
#define CONTEXT_HPP

#include "ClassTable.hpp"
#include "CongruenceTable.hpp"
#include "Equalities.hpp"
#include "FactQueue.hpp"
#include "HashConsing.hpp"
#include "TermTable.hpp"

#include <smt/egraph/Types.hpp>

#include <terms/TermTypes.hpp>

#include <span>

namespace samet::smt::egraph {

using type_t = terms::type_t;

class Context {
public:
    Context();
    enum struct Status { OK, CONFLICT };
    /// Create a fresh variable of type @tau
    eterm_t make_variable(type_t tau);

    /// Create a function application of function @f on arguments @args.
    /// The resulting term has type @tau.
    /// NOTE: Egraph does *NOT* check that the provided type is correct.
    eterm_t make_apply(occ_t f, std::span<const occ_t> args, type_t tau);
    eterm_t make_apply(occ_t f, std::initializer_list<occ_t> args, type_t tau) { return make_apply(f, std::span(args), tau); }

    eterm_t make_eq(occ_t lhs, occ_t rhs);

    /*
     *  Asserting new facts. These only put the facts onto propagation queue.
     */

    void assert_true(eterm_t);
    void assert_false(eterm_t);

    /// Commit the asserted updates to the egraph
    Status commit();

    /// Makes a checkpoint, which represents a state of the egraph to which we can revert later;
    /// Returns the number of checkpoints the egraph has
    std::size_t make_checkpoint();

private:
    /// Returns whether the term @t has already been inserted into E-graph
    [[nodiscard]] bool is_fresh(eterm_t t) const;

    void insert(eterm_t, type_t);
    void activate(eterm_t, type_t);

    Status propagate();
    Status merge(occ_t t1, occ_t t2);

    void process_parents_before_merge(eclass_t c);
    void process_parents_after_merge(eclass_t c);

    /// Returns true if the given occurrence is in the equivalence class of `True`
    [[nodiscard]] bool is_equal_to_true(occ_t) const;

    [[nodiscard]] std::size_t get_number_of_parents(eclass_t) const;

    ClassTable class_table;
    TermTable term_table;
    HashConsing term_table_proxy;
    CongruenceTable congruence_table;
    FactQueue fact_queue;
    Equalities known_equalities;


};
} // namespace


#endif //CONTEXT_HPP
