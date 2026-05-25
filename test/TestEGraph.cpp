#include "TestFramework.hpp"

#include <smt/egraph/internal/Context.hpp>
#include <terms/TermManager.hpp>

using namespace samet;
using namespace samet::smt::egraph;

REGISTER_TEST(Test_EGraph_BasicCongruence) {
    terms::TermManager manager;

    type_t tau = manager.mk_new_type("T");
    type_t sigma = manager.get_function_type(tau, {tau});
    Context egraph;
    occ_t f = positive_occurrence(egraph.make_variable(sigma));
    occ_t x = positive_occurrence(egraph.make_variable(tau));
    occ_t y = positive_occurrence(egraph.make_variable(tau));
    EXPECT_NEQ(x,y);
    occ_t f_x = positive_occurrence(egraph.make_apply(f, {x}, tau));
    occ_t f_y = positive_occurrence(egraph.make_apply(f, {y}, tau));
    egraph.assert_true(egraph.make_eq(x, y));
    egraph.assert_false(egraph.make_eq(f_x, f_y));
    auto res = egraph.commit();
    ASSERT_EQ(res, Context::Status::CONFLICT);
}