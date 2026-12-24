#include "TestFramework.hpp"

#include <smt/arithmetic/Facade.hpp>

#include <algorithm>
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
        auto const reason = atoms.solver.explain(*propagated);
        EXPECT_TRUE(contains(reason, *propagated));
        EXPECT_TRUE(std::ranges::all_of(reason, [&](sat::Literal const r) {
            return r == *propagated or contains(active, ~r);
        }));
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
