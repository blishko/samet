#ifndef TYPES_HPP
#define TYPES_HPP

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace samet::sat {

using index_t = uint32_t;
using dec_lev_t = uint32_t;

enum class Sign : bool { POSITIVE, NEGATIVE };

struct Variable {
    index_t index;
};

inline auto operator<=>(Variable const v1, Variable const v2) { return v1.index <=> v2.index; }
inline bool operator==(Variable const v1, Variable const v2) { return v1.index == v2.index; }

class Literal {
public:
    Literal(Variable const v, Sign const sign = Sign::POSITIVE) {
        value = v.index;
        value <<= 1;
        if (sign == Sign::NEGATIVE) { value |= 0x1; }
    }

    [[nodiscard]] bool is_negated() const { return value & 0x1; }

    [[nodiscard]] Variable var() const { return Variable{value >> 1}; }
    Literal operator~() const { return {var(), is_negated() ? Sign::POSITIVE : Sign::NEGATIVE}; }

    /// Views literal an index, where positive literal's index is `2*v` where v is the index of underlying variable (starting from 0),
    /// and negative literal's index is `2*v + 1`.
    [[nodiscard]] auto index() const { return value; }

    /// Orders literals viewed as indices. Negative literal is the immediate successor of the corresponding positive literal.
    auto operator<=>(Literal const & other) const { return this->index() <=> other.index(); }
    bool operator==(Literal const & other) const = default;

private:
    /// Least significant bit represents sign, the rest represents the variable index
    /// If least significant bit is set, the literal is negative, otherwise it is positive
    index_t value;
};

class Clause {
public:
    explicit Clause (std::vector<Literal> literals) : literals(std::move(literals)) {}
    Clause() = default;
    [[nodiscard]] std::size_t size() const { return literals.size(); }
    [[nodiscard]] bool is_empty() const { return literals.empty(); }
    Literal const & operator[](unsigned index) const { assert(index < size()); return literals[index]; }

    void swap(unsigned i1, unsigned i2) {
        assert(i1 < size() and i2 < size());
        return std::swap(literals[i1], literals[i2]);
    }

    [[nodiscard]] auto begin() const { return literals.begin(); }
    [[nodiscard]] auto end() const { return literals.end(); }

    bool operator==(Clause const & other) const = default;

    std::vector<Literal> as_vector_of_literals() && { return std::move(literals); }
private:
    std::vector<Literal> literals;
};

enum class Result { SAT, UNSAT, UNKNOWN, ERROR };
} // namespace samet::sat

template<> struct std::hash<samet::sat::Literal> {
    size_t operator()(samet::sat::Literal const l) const noexcept { return std::hash<samet::sat::index_t>()(l.index()); }
};

template<> struct std::hash<samet::sat::Variable> {
    size_t operator()(samet::sat::Variable const v) const noexcept { return std::hash<samet::sat::index_t>()(v.index); }
};
#endif //TYPES_HPP
