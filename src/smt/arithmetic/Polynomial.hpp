#ifndef SAMET_TYPES_HPP
#define SAMET_TYPES_HPP

#include <numbers/Rationals.hpp>
#include <utils/Todo.hpp>

#include <algorithm>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace samet::smt::arithmetic {

using Coeff = Rational;

template<typename T>
concept SimpleVar = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>;

template<SimpleVar TVar>
class Polynomial {
public:
    class Term {
    public:
        Coeff coeff;
        TVar var;
    };
    struct TermCmp {
        bool operator()(Term const & first, Term const & second) { return first.var < second.var; }
    };
    Polynomial() = default;
    explicit Polynomial(std::vector<Term> terms) : terms(std::move(terms)) {
        std::sort(terms.begin(), terms.end(), TermCmp{});
    }
    using iterator_t = std::vector<Term>::iterator;
    using const_iterator_t = std::vector<Term>::const_iterator;

    [[nodiscard]] iterator_t begin() { return terms.begin(); }
    [[nodiscard]] iterator_t end() { return terms.end(); }
    [[nodiscard]] const_iterator_t begin() const { return terms.cbegin(); }
    [[nodiscard]] const_iterator_t end() const { return terms.cend(); }

    [[nodiscard]] std::size_t size() const { return terms.size(); }
    Coeff const & get_coeff(TVar var) const;

    Coeff remove_var(TVar var);

    void add_term(TVar var, Rational coeff);
    void divide_by(Rational const &);
    void negate();

    using mergeFunctionInformerType = void(*)(TVar);
    template <typename ADD = mergeFunctionInformerType, typename REM = mergeFunctionInformerType>
    void merge(
        Polynomial const & other,
        Rational const & coeff,
        ADD informAdded = [](TVar){},
        REM informRemoved = [](TVar){}
    );

private:
    using Terms = std::vector<Term>;
    Terms terms;

    auto find_term_for_var(TVar var) const {
        return std::find_if(terms.begin(), terms.end(), [&](auto const & term) { return term.var == var; });
    }
    bool contains(TVar var) const { return find_term_for_var(var) != terms.end(); }
};

template<SimpleVar TVar>
void Polynomial<TVar>::add_term(TVar var, Rational coeff) {
    assert(!contains(var));
    Term term {std::move(coeff), var};
    auto it = std::upper_bound(terms.begin(), terms.end(), term, TermCmp{});
    terms.insert(it, std::move(term));
}

template<SimpleVar TVar>
Coeff Polynomial<TVar>::remove_var(TVar var) {
    assert(contains(var));
    auto it = find_term_for_var(var);
    auto coeff = std::move(it->coeff);
    terms.erase(it);
    return coeff;
}

template<SimpleVar TVar>
Coeff const & Polynomial<TVar>::get_coeff(TVar var) const {
    assert(contains(var));
    return find_term_for_var(var)->coeff;
}

template<SimpleVar TVar>
void Polynomial<TVar>::divide_by(Rational const & r) {
    for(auto & term : terms) {
        term.coeff /= r;
    }
}

template<SimpleVar TVar>
void Polynomial<TVar>::negate() {
    for(auto & term : terms) {
        term.coeff.negate();
    }
}

template<SimpleVar TVar>
template<typename ADD, typename REM>
void Polynomial<TVar>::merge(Polynomial<TVar> const & other, Rational const & coeff, ADD inform_added, REM inform_removed) {
    TODO;
}



} // namespace

#endif // SAMET_TYPES_HPP
