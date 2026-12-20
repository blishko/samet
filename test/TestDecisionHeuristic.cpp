#include "TestFramework.hpp"

#include <sat/internal/Assignment.hpp>
#include <sat/internal/DecisionHeuristic.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <random>
#include <span>
#include <vector>

using namespace samet::sat;
using namespace samet::sat::internal;

namespace {
struct Fixture {
    explicit Fixture(index_t const var_count) {
        for (index_t i = 0; i < var_count; ++i) {
            variables.push_back(Variable{i});
            assignment.new_var();
            heuristic.new_var();
        }
        last_values.resize(var_count);
    }

    void assign(Literal const lit) {
        assignment.set(lit);
        trail.push_back(lit);
    }

    void backtrack(std::size_t const trail_size) {
        while (trail.size() > trail_size) {
            Literal const lit = trail.back();
            assignment.unset(lit);
            heuristic.on_unassign(lit);
            last_values[lit.var().index] = lit;
            trail.pop_back();
        }
    }

    [[nodiscard]] std::vector<Variable> unassigned() const {
        std::vector<Variable> result;
        std::ranges::copy_if(variables, std::back_inserter(result), [&](Variable const v) {
            return not assignment.has_value(Literal{v});
        });
        return result;
    }

    /// Whether v is unassigned and no unassigned variable has a higher activity, or the same and a smaller index
    [[nodiscard]] bool ranks_first(Variable const v) const {
        auto const ranks_before = [&](Variable const u) {
            return heuristic.activity(u) > heuristic.activity(v) or
                   (heuristic.activity(u) == heuristic.activity(v) and u.index < v.index);
        };
        return not assignment.has_value(Literal{v}) and std::ranges::none_of(unassigned(), ranks_before);
    }

    std::vector<Variable> variables;
    Assignment assignment;
    DecisionHeuristic heuristic;
    std::vector<Literal> trail;
    // The literal of each variable that was true when it was last unassigned
    std::vector<std::optional<Literal>> last_values;
};
} // namespace

TEST(SAT_DecisionHeuristic_IndexOrderWithoutConflicts) {
    Fixture f{5};
    for (index_t i = 0; i < 5; ++i) {
        Variable const v = f.heuristic.next_decision(f.assignment);
        ASSERT_EQ(i, v.index);
        f.assign(v);
    }
}

TEST(SAT_DecisionHeuristic_BumpedVariableFirst) {
    Fixture f{5};
    f.heuristic.on_conflict(std::vector{Variable{3}});
    ASSERT_EQ(3u, f.heuristic.next_decision(f.assignment).index);
}

// Decisions, propagations, conflicts and backtracks at random, with random values. After the first conflicts only a few
// variables are bumped, so the activities of the others underflow in rescaling.
TEST(SAT_DecisionHeuristic_RandomSearch) {
    index_t const var_count = 50;
    Fixture f{var_count};
    std::mt19937 rng{1};
    auto const random_below = [&](std::size_t const n) {
        return std::uniform_int_distribution<std::size_t>{0, n - 1}(rng);
    };
    auto const random_sign = [&] { return random_below(2) == 0 ? Sign::POSITIVE : Sign::NEGATIVE; };
    for (int conflict = 0; conflict < 30'000; ++conflict) {
        for (auto steps = 1 + random_below(8); steps > 0 and f.trail.size() < var_count; --steps) {
            if (random_below(2) == 0) {
                Variable const v = f.heuristic.next_decision(f.assignment);
                ASSERT_TRUE(f.ranks_first(v));
                if (f.last_values[v.index]) { ASSERT_EQ(*f.last_values[v.index], f.heuristic.saved_literal(v)); }
                f.assign(Literal{v, random_sign()});
            } else {
                auto const candidates = f.unassigned();
                f.assign(Literal{candidates[random_below(candidates.size())], random_sign()});
            }
        }
        std::size_t const bumpable = conflict < 200 ? var_count : 5;
        std::vector<Variable> involved;
        std::ranges::sample(std::span{f.variables}.first(bumpable), std::back_inserter(involved), 3, rng);
        f.heuristic.on_conflict(involved);
        f.backtrack(random_below(f.trail.size() + 1));
    }
}
