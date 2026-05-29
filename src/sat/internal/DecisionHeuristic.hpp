#ifndef SAMET_DECISIONHEURISTIC_HPP
#define SAMET_DECISIONHEURISTIC_HPP

#include <sat/Types.hpp>

#include <utils/Macros.hpp>

#include <concepts>
#include <cstdint>
#include <optional>
#include <vector>

#include <iostream>

namespace samet::sat::internal {

template<std::strict_weak_order<Variable, Variable> CMP>
class OrderHeap {
public:
    explicit OrderHeap(CMP cmp) : cmp(cmp) {}
    void insert(Variable const v) {
        while (var_to_position.size() <= v.index) {
            var_to_position.push_back(-1);
        }
        if (var_to_position[v.index] == -1) {
            var_to_position[v.index] = heap.size();
            heap.push_back(v);
            move_towards_min(v);
        }
    }

    Variable take_min() {
        VERIFY(not is_empty());
        Variable const v = heap[0];
        Variable const replacement = heap.back();
        heap[0] = replacement;
        heap.pop_back();
        var_to_position[v.index] = -1;
        var_to_position[replacement.index] = 0;

        // Move it to the right place
        std::size_t current_pos = 0;
        while (left(current_pos) < heap.size()) {
            auto const left_index = left(current_pos);
            auto const right_index = right(current_pos);
            auto const candidate_child_index = (right_index < heap.size() and cmp(heap[right_index], heap[left_index])) ? right_index : left_index;
            if (not cmp(heap[candidate_child_index], heap[current_pos])) { break; }
            Variable const child = heap[candidate_child_index];
            heap[current_pos] = child;
            var_to_position[child.index] = current_pos;
            current_pos = candidate_child_index;
        }
        heap[current_pos] = replacement;
        var_to_position[replacement.index] = current_pos;

        // Return the original min
        return v;
    }

    bool is_empty() const { return heap.empty(); }
private:
    static std::size_t parent(std::size_t const pos) {
        VERIFY(pos > 0);
        return (pos - 1) >> 1;
    }
    static std::size_t left (std::size_t const i) { return i * 2 + 1; }
    static std::size_t right (std::size_t const i) { return (i + 1) * 2; }

    void move_towards_min(Variable v) {
        VERIFY(v.index < var_to_position.size() and var_to_position[v.index] >= 0);
        std::size_t current_pos = static_cast<std::size_t>(var_to_position[v.index]);
        while (current_pos > 0) {
            std::size_t const parent_pos = parent(current_pos);
            if (not cmp(v, heap[parent_pos])) { break; }
            Variable const parent_var = heap[parent_pos];
            heap[current_pos] = parent_var;
            var_to_position[parent_var.index] = current_pos;
            current_pos = parent_pos;
        }
        heap[current_pos] = v;
        var_to_position[v.index] = current_pos;
    }

    std::vector<Variable> heap;
    std::vector<int64_t> var_to_position;
    CMP cmp;
};


struct ActivityBasedComparator {
    std::vector<double> const & activities;
    bool operator()(Variable const v1, Variable const v2) const {
        VERIFY(v1.index < activities.size() and v2.index < activities.size());
        return activities[v1.index] < activities[v2.index];
    }
};

// Implements basic VSIDS
class DecisionHeuristic {
public:
    DecisionHeuristic() : heap(ActivityBasedComparator(activity)) {}
    void new_var() {
        Variable const var = Variable{static_cast<index_t>(activity.size())};
        activity.push_back(0);
        heap.insert(var);
    }
    void bump_activity_bump() { activity_bump /= decay; }
    void bump_variable(Variable const v) {
        VERIFY(v.index < activity.size());
        activity[v.index] += activity_bump;
        if (activity[v.index] > bound) { rescale(); }
    }
    [[nodiscard]]
    double get_activity(Variable const v) const { VERIFY(v.index < activity.size()); return activity[v.index]; }
    std::optional<Variable> propose_variable() {
        if (heap.is_empty()) { return std::nullopt; }
        return heap.take_min();
    }
    void notify_variable_unassigned(Variable const v) { heap.insert(v); }
private:
    void rescale() {
        for (auto & var_activity : activity) { var_activity /= bound; }
        activity_bump /= bound;
    }

    std::vector<double> activity;

    static constexpr double bound = 1e100;
    static constexpr double decay = 0.95;
    static_assert(decay < 1.0);
    double activity_bump = 1 / decay;

    OrderHeap<ActivityBasedComparator> heap;

};

} // samet::sat::internal

#endif //SAMET_DECISIONHEURISTIC_HPP
