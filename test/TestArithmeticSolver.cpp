#include "TestFramework.hpp"

#include <smt/arithmetic/Facade.hpp>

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