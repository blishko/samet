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
