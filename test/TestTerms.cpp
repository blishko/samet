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