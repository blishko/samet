#ifndef HASHCONSING_HPP
#define HASHCONSING_HPP

#include <cassert>
#include <concepts>
#include <cstdint>
#include <limits>
#include <vector>

namespace samet::smt::egraph {

template<typename T>
concept HashConsProxy = requires(T obj, int32_t val) {
    { obj.hash() } -> std::convertible_to<uint32_t>;
    { obj.equals(val) } -> std::convertible_to<bool>;
    { obj.build() } -> std::convertible_to<int32_t>;
};

// Hash consing proxy for storage of complex objects
// The object are stored elsewhere, this table stores key-value pair records where the key is the hash of the object
// and value is a reference into to actual storage.
class HashConsing {
public:
    struct Record {
        static constexpr int32_t null_value = -1;
        Record() : key(0), value(null_value) {}
        uint32_t key; // hash of the object
        int32_t value; // reference to an existing object
        [[nodiscard]] bool is_null_value() const { return value == null_value; }
    };
    static constexpr uint32_t max_size = std::numeric_limits<uint32_t>::max() / sizeof(Record);
    static constexpr float resize_ratio = 0.6f;
    explicit HashConsing(uint32_t initial_capacity = 128) {
        assert(is_power_of_two(initial_capacity));
        data.resize(initial_capacity);
        entries = 0;
        threshold_for_grow = static_cast<uint32_t>(resize_ratio * size());
    }

    int32_t get_object(HashConsProxy auto const & proxy) {
        uint32_t const mask = size() - 1;
        uint32_t const key = proxy.hash();
        uint32_t index = key & mask;
        while (true) {
            auto const & record = data[index];
            if (record.is_null_value()) { return construct_new_object(index, key, proxy); }
            if (record.key == key and proxy.equals(record.value)) { return record.value; }
            ++index;
            index &= mask;
        }
    }

private:
    static bool is_power_of_two(uint32_t n) { return (n & (n - 1)) == 0; }

    int32_t construct_new_object(uint32_t index, uint32_t key, HashConsProxy auto const & proxy) {
        auto ref = proxy.build();
        auto & record = data[index];
        record.key = key;
        record.value = ref;
        ++entries;
        if (should_grow()) { grow(); }
        return ref;
    }

    [[nodiscard]] bool should_grow() const;
    void grow();

    [[nodiscard]] uint32_t size() const { return data.size(); }

    std::vector<Record> data;
    uint32_t entries;
    uint32_t threshold_for_grow;
};

inline bool HashConsing::should_grow() const {
    return entries >= threshold_for_grow;
}

inline void HashConsing::grow() {
    uint32_t const new_size = size() * 2;
    if (new_size >= max_size) { throw std::bad_alloc(); }
    assert(is_power_of_two(new_size));

    std::vector<Record> new_data;
    uint32_t mask = new_size - 1;
    new_data.resize(new_size);
    for (auto const & record : data) {
        if (not record.is_null_value()) {
            uint32_t index = record.key & mask;
            while (true) {
                auto & current_entry = new_data[index];
                if (current_entry.is_null_value()) {
                    current_entry = record;
                    break;
                }
                ++index;
                index &= mask;
            }
        }
    }
    data = std::move(new_data);
    threshold_for_grow = static_cast<uint32_t>(new_size * resize_ratio);
}


} // namespace

#endif //HASHCONSING_HPP
