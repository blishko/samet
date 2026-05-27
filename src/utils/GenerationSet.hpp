#ifndef SAMET_GENERATIONSET_HPP
#define SAMET_GENERATIONSET_HPP

#include <utils/Macros.hpp>

#include <cstdint>
#include <vector>

namespace samet::utils {

class GenerationSet {
public:
    explicit GenerationSet(std::size_t const domain_size) : marks(domain_size, 0) {}

    void insert(std::size_t const element) {
        VERIFY(element < marks.size());
        marks[element] = gen;
    }

    [[nodiscard]]
    bool contains(std::size_t const element) const {
        VERIFY(element < marks.size());
        return marks[element] == gen;
    }

    void clear() {
        ++gen;
        if (gen == 0) {
            for (auto & val : marks) { val = 0; }
            gen = 1;
        }
    }

    void ensure_domain_size(std::size_t const size) {
        if (size <= marks.size()) { return; }
        marks.resize(size, 0);
    }

private:
    std::vector<uint32_t> marks;
    uint32_t gen = 1;
};

class IterableGenerationSet {
public:
    explicit IterableGenerationSet(std::size_t const domain_size = 0) : set(domain_size) {}

    void insert(std::size_t const element) {
        if (set.contains(element)) { return; }
        set.insert(element);
        elements.push_back(element);
    }

    [[nodiscard]]
    bool contains(std::size_t const element) const { return set.contains(element); }

    void clear() {
        set.clear();
        elements.clear();
    }

    void ensure_domain_size(std::size_t const size) { set.ensure_domain_size(size); }

    [[nodiscard]] auto begin() const { return elements.begin(); }
    [[nodiscard]] auto end() const { return elements.end(); }
private:
    GenerationSet set;
    std::vector<std::size_t> elements;
};

}

#endif //SAMET_GENERATIONSET_HPP
