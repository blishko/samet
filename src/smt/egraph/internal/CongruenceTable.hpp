#ifndef CONGRUENCETABLE_HPP
#define CONGRUENCETABLE_HPP

#include <smt/egraph/Types.hpp>

#include <unordered_set>

namespace samet::smt::egraph {
class TermTable;
/**
 * Congruence table maps signatures to term representatives.
 * A signature represents a set of terms that are equivalent to each other because of congruence.
 * They have the same kind and their arguments are piecewise equivalent.
 *
 */
class CongruenceTable {
public:
    explicit CongruenceTable(TermTable const * term_table) : term_table(term_table), known_signatures(20, SignatureHash{term_table}, SignatureEq{term_table}) {}
    using value_t = eterm_t;
    void remove(value_t t);
    bool has(value_t t);
    value_t try_insert(value_t);
private:
    struct SignatureHash {
        TermTable const * term_table;
        std::size_t operator()(value_t) const;
    };

    struct SignatureEq {
        TermTable const * term_table;
        bool operator()(value_t first, value_t second) const;
    };

    TermTable const * term_table;
    std::unordered_set<value_t, SignatureHash, SignatureEq> known_signatures;
};
} // namespace



#endif //CONGRUENCETABLE_HPP
