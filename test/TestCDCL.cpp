#include "TestFramework.hpp"

#include <smt/cdcl/CDCL.hpp>


using namespace samet::smt::cdcl;

TEST(SMT_CDCL_Boolean_Distributivity_Law) {
    TermManager manager;
    auto const bool_type = type_t::bool_type();
    term_t const a = manager.mk_uninterpreted_constant(bool_type);
    term_t const b = manager.mk_uninterpreted_constant(bool_type);
    term_t const c = manager.mk_uninterpreted_constant(bool_type);
    term_t const b_or_c = manager.mk_binary_or(b, c);
    term_t const lhs = manager.mk_binary_and(a, b_or_c);
    term_t const a_and_b = manager.mk_binary_and(a, b);
    term_t const a_and_c = manager.mk_binary_and(a, c);
    term_t const rhs = manager.mk_binary_or(a_and_b, a_and_c);
    term_t distributivity_law = manager.mk_iff(lhs, rhs);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({manager.mk_not(distributivity_law)});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}

TEST(SMT_CDCL_LA_Monotonocity) {
    TermManager manager;
    auto const real_type = type_t::real_type();
    term_t const zero = manager.mk_rational_constant(0);
    term_t const x = manager.mk_uninterpreted_constant(real_type);
    term_t const y = manager.mk_uninterpreted_constant(real_type);
    term_t const x_plus_y = manager.mk_arithmetic_plus(x, y);
    term_t const x_ineq = manager.mk_arithmetic_gt(x, zero);
    term_t const y_ineq = manager.mk_arithmetic_gt(y, zero);
    term_t const x_plus_y_ineq = manager.mk_arithmetic_gt(x_plus_y, zero);
    term_t const claim = manager.mk_implies(manager.mk_binary_and(x_ineq, y_ineq), x_plus_y_ineq);
    CDCL cdcl(manager);
    auto const res = cdcl.check_sat({manager.mk_not(claim)});
    EXPECT_EQ(samet::smt::Result::UNSAT, res);
}
