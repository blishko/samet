#ifndef USEVECTOR_HPP
#define USEVECTOR_HPP

#include <smt/egraph/Types.hpp>

#include <vector>

namespace samet::smt::egraph {
class UseVector {
public:
    class Entry {
    public:
        explicit Entry(eterm_t t);
        Entry() : value(NO_FREE_SLOT) {}
        bool is_valid() const;
        bool is_marked() const;
        void mark();
        void unmark();
        eterm_t get_value() const;
        int32_t free_index() const;
        static constexpr int32_t NO_FREE_SLOT = std::numeric_limits<int32_t>::min();
    private:
        friend class UseVector;
        int32_t value;
    };

    template<typename TFun> void for_each_entry(TFun fun) {
        for (auto & entry : entries) {
            if (entry.is_valid()) {
                fun(entry);
            }
        }
    }

    std::size_t add(eterm_t parent);
    [[nodiscard]] std::size_t get_number_of_parents() const;
private:
    int32_t get_free_slot();

    std::vector<Entry> entries;
    int32_t first_free_slot = Entry::NO_FREE_SLOT;

};
} // namespace


#endif //USEVECTOR_HPP
