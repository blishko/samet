#include "UseVector.hpp"

#include <utils/Macros.hpp>

#include <cassert>

/********************************************************************************
*                  USE VECTOR ENTRIES
*
* The entries can be valid or invalid, where invalid means this is a free slot.
* Valid entries hold a value (eterm_t), but need additional flag to distinguish
* if the entry is marked or not.
* Marks are used to implement efficient backtracking.
* We use the least significant bit to store the mark.
*
* Invalid slots form a linked list. The value stored is a negative number where
* the positive value is the index of the next free slot.
* The sentinel is INT32_MIN, which means no next free slot.
*/

namespace samet::smt::egraph {
namespace {

}

UseVector::Entry::Entry(eterm_t const t) {
    assert(t.x >= 0);
    value = static_cast<int32_t>(t.x) << 1;
}

bool UseVector::Entry::is_valid() const {
    return value >= 0;
}

bool UseVector::Entry::is_marked() const {
    assert(is_valid());
    return value & 1;
}

eterm_t UseVector::Entry::get_value() const {
    assert(is_valid());
    return eterm_t{value >> 1};
}

void UseVector::Entry::mark() {
    assert(is_valid());
    assert(not is_marked());
    value |= 1;
}

int32_t UseVector::Entry::free_index() const {
    assert(not is_valid());
    return value == NO_FREE_SLOT ? NO_FREE_SLOT : -value;
}


void UseVector::Entry::unmark() {
    assert(is_valid());
    assert(is_marked());
    value &= ~1;
}

std::size_t UseVector::add(eterm_t parent) {
    auto free_slot_index = get_free_slot();
    assert(static_cast<uint32_t>(free_slot_index) < entries.size());
    entries[free_slot_index] = Entry(parent);
    return static_cast<std::size_t>(free_slot_index);
}

int32_t UseVector::get_free_slot() {
    auto ret = first_free_slot;
    if (ret != Entry::NO_FREE_SLOT) {
        assert(ret >= 0);
        assert(ret < entries.size());
        auto const & entry = entries[ret];
        assert(not entry.is_valid());
        first_free_slot = entry.free_index();
        assert(first_free_slot == Entry::NO_FREE_SLOT || static_cast<uint32_t>(first_free_slot) < entries.size());
        return ret;
    }
    ret = static_cast<int32_t>(entries.size());
    entries.emplace_back();
    return ret;
}

std::size_t UseVector::get_number_of_parents() const {
    // FIXME: This is incorrect, but will do for now. We need to track actual number of valid entries
    return entries.size();
}



} // namespace


