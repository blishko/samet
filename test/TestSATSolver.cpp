#include "TestFramework.hpp"

#include <sat/Solver.hpp>
#include <sat/ExternalPropagator.hpp>
#include <utils/StrongTypes.hpp>

#include <algorithm>
#include <deque>
#include <span>

using namespace samet::sat;

// struct Pigeons : samet::StrongType<std::size_t, Pigeons> {};
// struct Holes : samet::StrongType<std::size_t, Holes>{};
using Pigeons = samet::StrongType<std::size_t, struct PigeonTag>;
using Holes = samet::StrongType<std::size_t, struct HoleTag>;
using Pigeon = Pigeons;
using Hole = Holes;

struct PigeonHoleProblem {
    Pigeons pigeons;
    Holes holes;

    [[nodiscard]] Literal literal(Pigeon pigeon, Hole hole) const {
        index_t const var_index = pigeon.value * holes.value + hole.value;
        return Literal{Variable{var_index}, Sign::POSITIVE};
    }

    [[nodiscard]] std::vector<Clause> generate() const {
        std::vector<Clause> clauses;

        // Ensure each pigeon is in at least one hole
        for (Pigeon p{0u}; p.value < pigeons.value; ++p.value) {
            std::vector<Literal> clause;
            for (Hole h{0}; h.value < holes.value; ++h.value) {
                clause.push_back(literal(p, h));
            }
            clauses.emplace_back(clause);
        }

        // Ensure each pigeon is in at most one hole
        for (Pigeon p{0u}; p.value < pigeons.value; ++p.value) {
            for (Hole h1{0u}; h1.value < holes.value; ++h1.value) {
                for (Hole h2{h1.value + 1}; h2.value < holes.value; ++h2.value) {
                    clauses.emplace_back(std::vector{~literal(p, h1), ~literal(p, h2)});
                }
            }
        }

        // Ensure each hole has at most one pigeon
        for (Hole h{0u}; h.value < holes.value; ++h.value) {
            for (Pigeon p1{0u}; p1.value < pigeons.value; ++p1.value) {
                for (Pigeon p2{p1.value + 1}; p2.value < pigeons.value; ++p2.value) {
                    clauses.emplace_back(std::vector{~literal(p1, h), ~literal(p2, h)});
                }
            }
        }
        return clauses;
    }
};

Result solve_pigeon_hole(Pigeons p, Holes h) {
    ExternalSolver sat_solver;
    PigeonHoleProblem problem{p, h};
    return sat_solver.check(problem.generate());
}

TEST(SAT_PigeonHole_TwoPigeons_OneHole) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{1});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_TwoPigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{2});
    ASSERT_EQ(res, Result::SAT);
}

TEST(SAT_PigeonHole_ThreePigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{3}, Holes{2});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_ElevenPigeons_TenHoles) {
    auto const res = solve_pigeon_hole(Pigeons{11}, Holes{10});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_ElevenPigeons_ElevenHoles) {
    auto const res = solve_pigeon_hole(Pigeons{11}, Holes{11});
    ASSERT_EQ(res, Result::SAT);
}

std::vector<Clause> from_dimacs(std::vector<std::vector<int>> const & dimacs_clauses) {
    std::vector<Clause> clauses;
    clauses.reserve(dimacs_clauses.size());
    for (auto const & clause : dimacs_clauses) {
        if (clause.empty() || clause.back() != 0) {
            throw std::logic_error("Invalid dimacs format");
        }
        std::vector<Literal> literals;
        literals.reserve(clause.size());
        std::ranges::transform(std::span(clause.data(), clause.size() - 1), std::back_inserter(literals), [](int const lit) {
            assert(lit != 0);
            bool const positive = lit > 0;
            unsigned const var = (positive ? lit : -lit) - 1;
            return Literal{Variable{var}, positive ? Sign::POSITIVE : Sign::NEGATIVE};
        });
        clauses.emplace_back(std::move(literals));
    }
    return clauses;
}

TEST(SAT_ExternalPropagator_CountDecisions) {
struct DecisionCountingPropagator : public ExternalPropagator {
    void notify_new_decision_level() override {
        ++decisions_made;
    }
    std::size_t decisions_made{0};
};
    DecisionCountingPropagator propagator;
    ExternalSolver solver;
    solver.connect_external_propagator(&propagator);
    auto const res = solver.check(from_dimacs({{1,2,0}}));
    ASSERT_EQ(res, Result::SAT);
    EXPECT_TRUE(propagator.decisions_made > 0);
}

TEST(SAT_ExternalPropagator_ForbidPositiveSolutions) {
    struct ForbiddingPropagator : public ExternalPropagator {
        bool cb_check_found_model(const std::vector<Literal> & model) override {
            for (Literal lit : model) {
                if (not lit.is_negated()) {
                    to_forbid.push_back(lit);
                    return false;
                }
            }
            return true;
        }

        bool cb_has_external_clause() override {
            return not to_forbid.empty();
        }
        std::vector<Literal> cb_add_external_clause() override {
            if (to_forbid.empty())
                throw ExternalPropagatorError{"Unexpected call to cb_add_external_clause"};
            Literal const lit = to_forbid.front();
            to_forbid.pop_front();
            return {~lit};
        }

        std::deque<Literal> to_forbid;
    };
    ForbiddingPropagator propagator;
    ExternalSolver solver;
    solver.connect_external_propagator(&propagator);
    auto const res = solver.check(from_dimacs({{1,2,0}}));
    ASSERT_EQ(res, Result::UNSAT);
    // The clauses alone are satisfiable, so only clauses from the propagator, which are in conflict with the model
    // found so far, can make the problem unsatisfiable
    EXPECT_TRUE(solver.statistics().external_clauses > 0);
    EXPECT_TRUE(solver.statistics().conflicts > 0);
}

TEST(SAT_Statistics_PigeonHole) {
    // Unit propagation alone cannot refute the pigeonhole problem, so the solver must search
    ExternalSolver solver;
    auto const res = solver.check(PigeonHoleProblem{Pigeons{3}, Holes{2}}.generate());
    ASSERT_EQ(res, Result::UNSAT);
    auto const & stats = solver.statistics();
    EXPECT_TRUE(stats.decisions > 0);
    EXPECT_TRUE(stats.propagations > 0);
    EXPECT_TRUE(stats.conflicts > 0);
}

