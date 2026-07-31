#ifndef SAMET_TYPES_HPP
#define SAMET_TYPES_HPP

#include <numbers/Rationals.hpp>
#include <utils/Concepts.hpp>
#include <utils/Todo.hpp>

#include <algorithm>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace samet::smt::arithmetic {

using Coeff = Rational;

template<typename T>
concept SimpleVar = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T> && HasUndef<T>;

template<SimpleVar TVar>
class Polynomial {
public:
    struct Term {
        Coeff coeff;
        TVar var;
    };
    struct TermCmp {
        bool operator()(Term const & first, Term const & second) { return first.var < second.var; }
    };
    Polynomial() = default;
    explicit Polynomial(std::vector<Term> _terms) : terms(std::move(_terms)) {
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
    void multiply_by(Rational const &);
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
void Polynomial<TVar>::multiply_by(Rational const & r) {
    for(auto & term : terms) {
        term.coeff *= r;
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
    Terms tmp_storage;
    tmp_storage.resize(this->terms.size() + other.terms.size(), Term{Coeff{0}, Undef<TVar>::value});
    std::size_t storageIndex = 0;
    auto myIt = terms.begin();
    auto otherIt = other.terms.cbegin();
    auto myEnd = terms.end();
    auto otherEnd = other.terms.cend();
    TermCmp cmp;
    Coeff tmp;
    while(true) {
        if (myIt == myEnd) {
            for (auto it = otherIt; it != otherEnd; ++it) {
                tmp_storage[storageIndex].var = it->var;
                tmp_storage[storageIndex].coeff = it->coeff * coeff;
                ++storageIndex;
                inform_added(it->var);
            }
            break;
        }
        if (otherIt == otherEnd) {
            std::move(myIt, myEnd, tmp_storage.begin() + storageIndex);
            storageIndex += myEnd - myIt;
            break;
        }
        if (cmp(*myIt, *otherIt)) {
            tmp_storage[storageIndex] = std::move(*myIt);
            ++storageIndex;
            ++myIt;
        }
        else if (cmp(*otherIt, *myIt)) {
            tmp_storage[storageIndex].var = otherIt->var;
            tmp_storage[storageIndex].coeff = otherIt->coeff * coeff;
            ++storageIndex;
            inform_added(otherIt->var);
            ++otherIt;
        }
        else {
            assert(myIt->var == otherIt->var);
            tmp = otherIt->coeff * coeff;
            myIt->coeff += tmp;
            if (is_zero(myIt->coeff)) {
                inform_removed(myIt->var);
            }
            else {
                tmp_storage[storageIndex] = std::move(*myIt);
                ++storageIndex;
            }
            ++myIt;
            ++otherIt;
        }
    }
    // At this point the right elements are in `tmp_storage`, from beginning to the `storageIndex`.
    // We need to get these elements to `this->poly`. Note that we never change the `tmp_storage` container, we just move out
    // the appropriate elements.
    // However, we observed that we need to shrink `poly` if its size is much smaller than the capacity.
    // The reason is that keeping large free capacity around for many rows blows up the memory
    // (worse case quadratic in the size of the tableau).
    auto polySize = terms.size();
    if (storageIndex > polySize) {
        // In this case we have more elements to move than the current size of the `poly` container.
        // We move the elements that fit the current `poly` size and then we insert the rest of the elements.
        std::move(tmp_storage.begin(), tmp_storage.begin() + polySize, terms.begin());
        terms.insert(terms.end(), std::make_move_iterator(tmp_storage.begin() + polySize), std::make_move_iterator(tmp_storage.begin() + storageIndex));
    }
    else if (/*storageIndex <= poly.size() and */ polySize <= 2 * storageIndex) {
        // In this case we have less elements that need to move than what we currently already have in `poly`, but not too litle.
        // We just move the appropriate elements and destroy the excess elements of `poly`.
        // Since we are removing too many elements, we avoid shrinking which would require re-allocation.
        std::move(tmp_storage.begin(), tmp_storage.begin() + storageIndex, terms.begin());
        terms.erase(terms.begin() + storageIndex, terms.end());
    } else { // poly.size() > 2 * storageIndex
        // This case is similar to case 2, but we have much less elements in the result than currently in `poly`.
        // To avoid too large free capacity in `poly`, we shrink its capacity to exactly the number of elements.
        // It is basically `poly.shrink_to_fit()`, except that `shrink_to_fit` is non-binding.
        std::vector<Term>(std::make_move_iterator(tmp_storage.begin()), std::make_move_iterator(tmp_storage.begin() + storageIndex)).swap(terms);
    }
}



} // namespace

#endif // SAMET_TYPES_HPP
