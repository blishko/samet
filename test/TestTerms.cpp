#include "TestFramework.hpp"

#include <terms/TermManager.hpp>

using namespace samet;
using namespace samet::terms;

REGISTER_TEST(Test_Terms_SanityCheck) {
    EXPECT_TRUE(true);
    EXPECT_FALSE(false);
}

REGISTER_TEST(Test_Terms_ReuseTerms) {
    TermManager manager;
    auto bool_type = type_t::bool_type();
    term_t a = manager.mk_uninterpreted_constant(bool_type);
    term_t b = manager.mk_uninterpreted_constant(bool_type);
    EXPECT_NEQ(a,b);
    term_t or1 = manager.mk_binary_or(a,b);
    term_t or2 = manager.mk_binary_or(a,b);
    EXPECT_EQ(or1, or2);
}

REGISTER_TEST(Test_Terms_FunctionTypes) {
    TermManager manager;
    type_t tau = manager.mk_new_type("T");
    type_t const sigma = manager.get_function_type(tau, {tau});
    EXPECT_NEQ(tau, sigma);
    term_t const f = manager.mk_uninterpreted_constant(sigma);
    EXPECT_EQ(manager.get_type(f), sigma);
    type_t const second_sigma = manager.get_function_type(tau, {tau});
    EXPECT_EQ(sigma, second_sigma);
}