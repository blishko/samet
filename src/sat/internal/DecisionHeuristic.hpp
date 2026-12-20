#ifndef DECISIONHEURISTIC_HPP
#define DECISIONHEURISTIC_HPP

#include "Assignment.hpp"

#include <sat/Types.hpp>
#include <utils/Macros.hpp>

#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace samet::sat::internal {

/// Picks the unassigned variable with the highest conflict activity (EVSIDS), ties broken by the smallest index,
/// and remembers the value each variable had when it was last unassigned
class DecisionHeuristic {
public:
    void new_var() {
        auto const v = static_cast<index_t>(activities.size());
        activities.push_back(0.0);
        positions.push_back(NOT_IN_HEAP);
        saved_literals.push_back(Literal{Variable{v}});
        insert(v);
    }

    /// Called with each true literal when it becomes unassigned
    void on_unassign(Literal const lit) {
        saved_literals[lit.var().index] = lit;
        insert(lit.var().index);
    }

    /// Bumps the activity of the variables involved in a conflict
    void on_conflict(std::span<Variable const> const involved) {
        for (Variable const v : involved) {
            activities[v.index] += increment;
            if (positions[v.index] != NOT_IN_HEAP) { sift_up(positions[v.index]); }
        }
        increment /= decay;
        if (increment > rescale_limit) { rescale(); }
    }

    /// Precondition: some variable is unassigned
    [[nodiscard]] Variable next_decision(Assignment const & assignment) {
        while (true) {
            VERIFY(not heap.empty());
            Variable const top{heap[0]};
            if (not assignment.has_value(Literal{top})) { return top; }
            pop();
        }
    }

    /// The literal of v that was true when v was last unassigned; the positive one if v was never unassigned
    [[nodiscard]] Literal saved_literal(Variable const v) const { return saved_literals[v.index]; }

    [[nodiscard]] double activity(Variable const v) const { return activities[v.index]; }

private:
    static constexpr index_t NOT_IN_HEAP = std::numeric_limits<index_t>::max();
    static constexpr double decay = 0.95;
    static constexpr double rescale_limit = 1e100;

    [[nodiscard]] bool before(index_t const v1, index_t const v2) const {
        return activities[v1] > activities[v2] or (activities[v1] == activities[v2] and v1 < v2);
    }

    void insert(index_t const v) {
        if (positions[v] != NOT_IN_HEAP) { return; }
        positions[v] = static_cast<index_t>(heap.size());
        heap.push_back(v);
        sift_up(positions[v]);
    }

    void pop() {
        positions[heap[0]] = NOT_IN_HEAP;
        index_t const last = heap.back();
        heap.pop_back();
        if (heap.empty()) { return; }
        heap[0] = last;
        positions[last] = 0;
        sift_down(0);
    }

    void sift_up(std::size_t pos) {
        index_t const v = heap[pos];
        while (pos > 0) {
            std::size_t const parent = (pos - 1) / 2;
            if (not before(v, heap[parent])) { break; }
            place(heap[parent], pos);
            pos = parent;
        }
        place(v, pos);
    }

    void sift_down(std::size_t pos) {
        index_t const v = heap[pos];
        while (true) {
            std::size_t child = 2 * pos + 1;
            if (child >= heap.size()) { break; }
            if (child + 1 < heap.size() and before(heap[child + 1], heap[child])) { ++child; }
            if (not before(heap[child], v)) { break; }
            place(heap[child], pos);
            pos = child;
        }
        place(v, pos);
    }

    void place(index_t const v, std::size_t const pos) {
        heap[pos] = v;
        positions[v] = static_cast<index_t>(pos);
    }

    void rescale() {
        for (double & a : activities) { a /= rescale_limit; }
        increment /= rescale_limit;
        // Small activities may underflow to equal values, which the tie-break orders differently: rebuild the heap
        for (std::size_t pos = heap.size() / 2; pos-- > 0;) { sift_down(pos); }
    }

    std::vector<double> activities;
    double increment = 1.0;
    std::vector<index_t> heap; // Every unassigned variable, and assigned ones until they reach the top
    std::vector<index_t> positions; // Position of each variable in the heap, or NOT_IN_HEAP
    std::vector<Literal> saved_literals;
};

} // namespace samet::sat::internal

#endif // DECISIONHEURISTIC_HPP
