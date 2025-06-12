#include "TestFramework.hpp"

#include <sat/Solver.hpp>
#include <utils/StrongTypes.hpp>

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

REGISTER_TEST(Test_PigeonHole_TwoPigeons_OneHole) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{1});
    ASSERT_EQ(res, Result::UNSAT);
}

REGISTER_TEST(Test_PigeonHole_TwoPigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{2});
    ASSERT_EQ(res, Result::SAT);
}

REGISTER_TEST(Test_PigeonHole_ThreePigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{3}, Holes{2});
    ASSERT_EQ(res, Result::UNSAT);
}

REGISTER_TEST(Test_PigeonHole_ElevenPigeons_TenHoles) {
    auto const res = solve_pigeon_hole(Pigeons{11}, Holes{10});
    ASSERT_EQ(res, Result::UNSAT);
}

REGISTER_TEST(Test_PigeonHole_ElevenPigeons_ElevenHoles) {
    auto const res = solve_pigeon_hole(Pigeons{11}, Holes{11});
    ASSERT_EQ(res, Result::SAT);
}
