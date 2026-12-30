#include "TestFramework.hpp"

#include <smt/Model.hpp>
#include <smt/arithmetic/Facade.hpp>

#include <algorithm>
#include <cstddef>
#include <random>
#include <vector>

using namespace samet::smt::arithmetic;
using namespace samet::terms;
using namespace samet;

TEST(SMT_Arithmetic_NonzeroBound) {
    TermManager tm;
    Facade solver(tm);
    auto x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto five = tm.mk_rational_constant(5);
    auto ineq = tm.mk_arithmetic_leq(x, five);
    sat::Variable v{1};
    solver.declare_atom(ineq, v);
    solver.activate_literal(sat::Literal(v));
    auto res = solver.check_satisfiability();
    EXPECT_EQ(res, smt::Result::SAT);
}

namespace {
/// A solver with the atoms x >= 1, x >= 3, x >= 5, x <= 2, x <= 3 and x <= 4 on one variable x
struct BoundsOnOneVariable {
    TermManager tm;
    Facade solver{tm};
    term_t const x = tm.mk_uninterpreted_constant(type_t::real_type());
    sat::Literal const x_geq_1{sat::Variable{1}};
    sat::Literal const x_geq_3{sat::Variable{2}};
    sat::Literal const x_geq_5{sat::Variable{3}};
    sat::Literal const x_leq_2{sat::Variable{4}};
    sat::Literal const x_leq_3{sat::Variable{5}};
    sat::Literal const x_leq_4{sat::Variable{6}};

    BoundsOnOneVariable() {
        solver.declare_atom(tm.mk_arithmetic_geq(x, tm.mk_rational_constant(1)), x_geq_1.var());
        solver.declare_atom(tm.mk_arithmetic_geq(x, tm.mk_rational_constant(3)), x_geq_3.var());
        solver.declare_atom(tm.mk_arithmetic_geq(x, tm.mk_rational_constant(5)), x_geq_5.var());
        solver.declare_atom(tm.mk_arithmetic_leq(x, tm.mk_rational_constant(2)), x_leq_2.var());
        solver.declare_atom(tm.mk_arithmetic_leq(x, tm.mk_rational_constant(3)), x_leq_3.var());
        solver.declare_atom(tm.mk_arithmetic_leq(x, tm.mk_rational_constant(4)), x_leq_4.var());
    }
};

bool contains(std::vector<sat::Literal> const & literals, sat::Literal const l) {
    return std::ranges::find(literals, l) != literals.end();
}

/// Activates l and each literal propagated then, as the SAT solver does, and checks that the active literals are then
/// those active before, l and the implied ones, and that each propagated literal is explained by active ones;
/// returns the active literals
std::vector<sat::Literal> expect_propagation(BoundsOnOneVariable & atoms, sat::Literal const l,
                                             std::vector<sat::Literal> const & implied,
                                             std::vector<sat::Literal> const & before = {}) {
    auto active = before;
    auto const activate = [&](sat::Literal const literal) {
        atoms.solver.activate_literal(literal);
        active.push_back(literal);
    };
    activate(l);
    while (auto const propagated = atoms.solver.propagate()) {
        if (contains(active, *propagated)) { continue; }
        EXPECT_TRUE(contains(implied, *propagated));
        auto const conflict = atoms.solver.explain(*propagated);
        EXPECT_TRUE(contains(conflict.literals, ~*propagated));
        EXPECT_TRUE(std::ranges::all_of(conflict.literals, [&](sat::Literal const r) {
            return r == ~*propagated or contains(active, r);
        }));
        EXPECT_EQ(conflict.coefficients.size(), conflict.literals.size());
        activate(*propagated);
    }
    for (sat::Literal const i : implied) { EXPECT_TRUE(contains(active, i)); }
    return active;
}
} // namespace

TEST(SMT_Arithmetic_PropagatesImpliedLowerBounds) {
    BoundsOnOneVariable atoms;
    // x >= 5 implies x >= 3, x >= 1 and the negations of x <= 4, x <= 3 and x <= 2
    expect_propagation(atoms, atoms.x_geq_5,
                       {atoms.x_geq_3, atoms.x_geq_1, ~atoms.x_leq_4, ~atoms.x_leq_3, ~atoms.x_leq_2});
}

TEST(SMT_Arithmetic_PropagatesImpliedUpperBounds) {
    BoundsOnOneVariable atoms;
    // x <= 2 implies x <= 3, x <= 4 and the negations of x >= 3 and x >= 5, but neither x >= 1 nor its negation
    expect_propagation(atoms, atoms.x_leq_2, {atoms.x_leq_3, atoms.x_leq_4, ~atoms.x_geq_3, ~atoms.x_geq_5});
}

TEST(SMT_Arithmetic_PropagatesBoundsWithTheSameValue) {
    // x > 3 implies x >= 3, and x < 3 implies x <= 3
    {
        BoundsOnOneVariable atoms;
        expect_propagation(atoms, ~atoms.x_leq_3,
                           {atoms.x_geq_3, atoms.x_geq_1, ~atoms.x_leq_2});
    }
    {
        BoundsOnOneVariable atoms;
        expect_propagation(atoms, ~atoms.x_geq_3,
                           {atoms.x_leq_3, atoms.x_leq_4, ~atoms.x_geq_5});
    }
    // x >= 3 implies neither x > 3 nor x <= 3, and x <= 3 implies neither x < 3 nor x >= 3
    {
        BoundsOnOneVariable atoms;
        expect_propagation(atoms, atoms.x_geq_3, {atoms.x_geq_1, ~atoms.x_leq_2});
    }
    {
        BoundsOnOneVariable atoms;
        expect_propagation(atoms, atoms.x_leq_3, {atoms.x_leq_4, ~atoms.x_geq_5});
    }
}

TEST(SMT_Arithmetic_PropagatesWhatAStrongerBoundAdds) {
    BoundsOnOneVariable atoms;
    auto const active = expect_propagation(atoms, atoms.x_geq_3, {atoms.x_geq_1, ~atoms.x_leq_2});
    expect_propagation(atoms, atoms.x_geq_5, {~atoms.x_leq_4, ~atoms.x_leq_3}, active);
}

TEST(SMT_Arithmetic_PropagatesToAnAtomDeclaredLater) {
    BoundsOnOneVariable atoms;
    auto const active = expect_propagation(atoms, atoms.x_geq_3, {atoms.x_geq_1, ~atoms.x_leq_2});
    sat::Literal const x_geq_4{sat::Variable{7}};
    atoms.solver.declare_atom(atoms.tm.mk_arithmetic_geq(atoms.x, atoms.tm.mk_rational_constant(4)), x_geq_4.var());
    // x >= 5 implies the new atom x >= 4, which x >= 3 does not
    expect_propagation(atoms, atoms.x_geq_5, {x_geq_4, ~atoms.x_leq_4, ~atoms.x_leq_3}, active);
}

TEST(SMT_Arithmetic_PropagatesToTheWeakestBoundDeclaredLast) {
    BoundsOnOneVariable atoms;
    sat::Literal const x_geq_0{sat::Variable{7}};
    atoms.solver.declare_atom(atoms.tm.mk_arithmetic_geq(atoms.x, atoms.tm.mk_rational_constant(0)), x_geq_0.var());
    expect_propagation(atoms, atoms.x_geq_1, {x_geq_0});
}

TEST(SMT_Arithmetic_PropagatesNothingFromAnUndoneBound) {
    BoundsOnOneVariable atoms;
    atoms.solver.make_checkpoint();
    atoms.solver.activate_literal(atoms.x_geq_5);
    atoms.solver.backtrack_to_last_checkpoint();
    // Only literals implied by x < 3 may be propagated, none implied by the undone x >= 5
    expect_propagation(atoms, ~atoms.x_geq_3, {atoms.x_leq_3, atoms.x_leq_4, ~atoms.x_geq_5});
}

TEST(SMT_Arithmetic_VariableValues) {
    TermManager tm;
    Facade solver{tm};
    auto const b = tm.mk_boolean_uninterpreted_constant();
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const ite_leq_1 = tm.mk_arithmetic_leq(tm.mk_ite(b, x, y), tm.mk_rational_constant(1));
    auto const x_leq_minus_1 = tm.mk_arithmetic_leq(x, tm.mk_rational_constant(-1));
    auto const sum_geq_3 = tm.mk_arithmetic_geq(tm.mk_arithmetic_plus(x, y), tm.mk_rational_constant(3));
    solver.declare_atom(ite_leq_1, sat::Variable{1});
    solver.declare_atom(x_leq_minus_1, sat::Variable{2});
    solver.declare_atom(sum_geq_3, sat::Variable{3});
    for (auto const v : {1u, 2u, 3u}) { solver.activate_literal(sat::Literal{sat::Variable{v}}); }
    auto const result = solver.check_satisfiability();
    auto const values = solver.get_variable_values();
    ASSERT_EQ(result, smt::Result::SAT);
    ASSERT_TRUE(values.has_value());
    ASSERT_EQ(values->size(), 2u); // Only x and y, no value for the ITE or the sum
    smt::Model model{tm, *values, smt::Model::UnknownVariableTreatment::REJECT};
    auto const x_leq_minus_1_value = model.evaluate(x_leq_minus_1);
    auto const sum_geq_3_value = model.evaluate(sum_geq_3);
    EXPECT_EQ(x_leq_minus_1_value, tm.get_true_term());
    EXPECT_EQ(sum_geq_3_value, tm.get_true_term());
}

TEST(SMT_Arithmetic_NoVariableValuesForConflict) {
    BoundsOnOneVariable atoms;
    atoms.solver.activate_literal(atoms.x_geq_5);
    atoms.solver.activate_literal(atoms.x_leq_2);
    auto const result = atoms.solver.check_satisfiability();
    auto const values = atoms.solver.get_variable_values();
    EXPECT_EQ(result, smt::Result::UNSAT);
    EXPECT_FALSE(values.has_value());
}

namespace {
/// Whether the inequalities of the literals, multiplied by their coefficients, add up to a contradiction.
/// Each atom is a term p >= 0, so its negation is -p > 0.
bool is_contradiction(TermManager & tm, Facade::Conflict const & conflict, std::vector<term_t> const & atoms) {
    auto const zero = tm.mk_rational_constant(0);
    auto sum = zero;
    bool is_strict = false;
    for (std::size_t i = 0; i < conflict.literals.size(); ++i) {
        auto const literal = conflict.literals[i];
        auto const p = tm.get_args(atoms[literal.var().index])[0];
        auto const factor = literal.is_negated() ? -conflict.coefficients[i] : conflict.coefficients[i];
        sum = tm.mk_arithmetic_plus(sum, tm.mk_arithmetic_times(tm.mk_rational_constant(factor), p));
        is_strict |= literal.is_negated();
    }
    return (is_strict ? tm.mk_arithmetic_gt(sum, zero) : tm.mk_arithmetic_geq(sum, zero)) == tm.get_false_term();
}
} // namespace

TEST(SMT_Arithmetic_Conflict_RandomInequalities) {
    std::mt19937 rng{1};
    auto const random_between = [&](int const min, int const max) {
        return std::uniform_int_distribution{min, max}(rng);
    };
    for (int problem = 0; problem < 300; ++problem) {
        TermManager tm;
        Facade solver{tm};
        std::vector<term_t> variables;
        for (int i = 0; i < 3; ++i) { variables.push_back(tm.mk_uninterpreted_constant(type_t::real_type())); }
        std::vector<term_t> atoms; // The index of an atom is its SAT variable
        auto result = smt::Result::SAT;
        while (result == smt::Result::SAT) {
            auto p = tm.mk_rational_constant(random_between(-4, 4));
            for (auto const variable : variables) {
                auto const coefficient = tm.mk_rational_constant(random_between(-2, 2));
                p = tm.mk_arithmetic_plus(p, tm.mk_arithmetic_times(coefficient, variable));
            }
            auto const atom = tm.mk_arithmetic_geq(p, tm.mk_rational_constant(0));
            if (tm.get_kind(atom) != Kind::ARITH_GE_ATOM or std::ranges::contains(atoms, atom)) { continue; }
            sat::Literal const positive_literal{sat::Variable{static_cast<sat::index_t>(atoms.size())}};
            solver.declare_atom(atom, positive_literal.var());
            atoms.push_back(atom);
            solver.activate_literal(random_between(0, 1) == 0 ? positive_literal : ~positive_literal);
            result = solver.check_satisfiability();
        }
        ASSERT_EQ(result, smt::Result::UNSAT);
        auto const conflict = solver.get_conflict();
        ASSERT_EQ(conflict.coefficients.size(), conflict.literals.size());
        ASSERT_TRUE(std::ranges::all_of(conflict.coefficients, is_positive));
        ASSERT_TRUE(is_contradiction(tm, conflict, atoms));
    }
}
