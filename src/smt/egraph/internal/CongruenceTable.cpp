#include "CongruenceTable.hpp"

#include "TermTable.hpp"

#include <utils/Macros.hpp>

#include <cassert>

namespace samet::smt::egraph {
bool CongruenceTable::has(value_t t) {
    return known_signatures.contains(t);
}

void CongruenceTable::remove(value_t t) {
    known_signatures.erase(t);
}

CongruenceTable::value_t CongruenceTable::try_insert(value_t t) {
    return *known_signatures.insert(t).first;
}

bool CongruenceTable::SignatureEq::operator()(value_t first, value_t second) const {
    auto const & d1 = term_table->get_descriptor(first);
    auto const & d2 = term_table->get_descriptor(second);
    assert(d1.is_composite() and d2.is_composite());
    auto const & c1 = d1.get_composite_descriptor();
    auto const & c2 = d2.get_composite_descriptor();
    return c1.tag == c2.tag and c1.children.size() == c2.children.size()
        and std::equal(c1.children.begin(), c1.children.end(), c2.children.begin(), [&](occ_t o1, occ_t o2) {
            return term_table->get_eclass_label(o1) == term_table->get_eclass_label(o2);
        });
}

namespace {
uint32_t hash_combine(uint32_t const seed, uint32_t const value) {
    return seed ^ (value + 0x9e3779b9 + (seed << 6) + (seed >> 2));
}
}

std::size_t CongruenceTable::SignatureHash::operator()(value_t t) const {
    auto const & descriptor = term_table->get_descriptor(t);
    assert(descriptor.is_composite());
    auto const & composite_descriptor = descriptor.get_composite_descriptor();
    // TODO: Come up with better hashing schemes
    std::size_t hash = std::hash<uint32_t>()(composite_descriptor.tag);
    for(auto const arg : composite_descriptor.children) {
        auto const value = static_cast<uint32_t>(term_table->get_eclass_label(arg).value);
        hash = hash_combine(hash, value);
    }
    return hash;
}





} //  namespace




