#include "TestFramework.hpp"

#include <smt/Model.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <utility>
#include <vector>

using namespace samet::terms;
using samet::smt::Model;

TEST(SMT_Model_Evaluate) {
    TermManager tm;
    auto const yes = tm.get_true_term();
    auto const no = tm.get_false_term();
    auto const one = tm.mk_rational_constant(1);
    auto const two = tm.mk_rational_constant(2);
    auto const three = tm.mk_rational_constant(3);
    auto const six = tm.mk_rational_constant(6);
    auto const b = tm.mk_boolean_uninterpreted_constant();
    auto const c = tm.mk_boolean_uninterpreted_constant();
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    Model model{tm, {{b, yes}, {c, no}, {x, one}, {y, two}}, Model::UnknownVariableTreatment::REJECT};
    auto const sum = tm.mk_arithmetic_plus(x, y);
    std::vector<std::pair<term_t, term_t>> const terms_and_values{
        {yes, yes},
        {b, yes},
        {tm.mk_binary_or(tm.mk_not(b), c), no},
        {tm.mk_ite(c, x, y), two},
        {tm.mk_arithmetic_times(three, y), six},
        {sum, three},
        {tm.mk_arithmetic_geq(sum, one), yes},
        {tm.mk_arithmetic_eq(x, two), no},
        {tm.mk_arithmetic_eq(sum, three), yes},
    };
    for (auto const & [term, expected] : terms_and_values) {
        auto const value = model.evaluate(term);
        EXPECT_EQ(value, expected);
        if (tm.has_bool_type(term)) {
            auto const negation_value = model.evaluate(tm.mk_not(term));
            EXPECT_EQ(negation_value, tm.mk_not(expected));
        }
    }
}

TEST(SMT_Model_UnknownVariables) {
    TermManager tm;
    auto const yes = tm.get_true_term();
    auto const no = tm.get_false_term();
    auto const zero = tm.mk_rational_constant(0);
    auto const one = tm.mk_rational_constant(1);
    auto const b = tm.mk_boolean_uninterpreted_constant();
    auto const c = tm.mk_boolean_uninterpreted_constant();
    auto const x = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const y = tm.mk_uninterpreted_constant(type_t::real_type());
    auto const f = tm.mk_uninterpreted_constant(tm.get_function_type(type_t::real_type(), {type_t::real_type()}));
    tm.set_term_name(f, "f");
    std::vector args{x};
    std::vector<std::pair<term_t, term_t>> const terms_and_defaults{
        {tm.mk_arithmetic_geq(tm.mk_arithmetic_plus(x, y), one), yes},
        {tm.mk_binary_or(b, c), yes}, // Rejected, although c makes no difference
        {c, no},
        {tm.mk_not(c), yes},
        {y, zero},
        {tm.mk_app("f", type_t::real_type(), args), zero},
    };
    Model::Values const values{{b, yes}, {x, one}};
    Model rejecting_model{tm, values, Model::UnknownVariableTreatment::REJECT};
    Model model_with_defaults{tm, values, Model::UnknownVariableTreatment::USE_DEFAULT};
    for (auto const & [term, expected] : terms_and_defaults) {
        auto const no_value = rejecting_model.evaluate(term);
        auto const value = model_with_defaults.evaluate(term);
        EXPECT_FALSE(no_value.has_value());
        EXPECT_EQ(value, expected);
    }
    auto const x_value = rejecting_model.evaluate(x);
    EXPECT_EQ(x_value, one);
}

TEST(SMT_Model_DeepSharedTerm) {
    // Each term uses the previous one twice, so evaluation finishes only if it evaluates shared terms once.
    // The depth would overflow the call stack of a recursive evaluation.
    TermManager tm;
    auto const b = tm.mk_boolean_uninterpreted_constant();
    auto const c = tm.mk_boolean_uninterpreted_constant();
    auto const d = tm.mk_boolean_uninterpreted_constant();
    auto t = b;
    for (int i = 0; i < 100'000; ++i) { t = tm.mk_binary_or(tm.mk_binary_or(t, c), tm.mk_binary_or(t, d)); }
    auto const yes = tm.get_true_term();
    auto const no = tm.get_false_term();
    Model model{tm, {{b, yes}, {c, no}, {d, no}}, Model::UnknownVariableTreatment::REJECT};
    auto const value = model.evaluate(t);
    EXPECT_EQ(value, yes);
}
