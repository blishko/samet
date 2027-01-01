#include <TestFramework.hpp>

#include <frontend/smt/Interpreter.hpp>

#include <string>
#include <sstream>

using namespace samet::frontend::smt;

TEST(Frontend_SMT_LRA_UNSAT) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (assert (not (=> (and (> x 0) (> y 0)) (> (+ x y) 0))))
    (check-sat)
    )"
    };
    std::ostringstream out;
    bool const is_complete = Interpreter{}.interpret(script, out);
    EXPECT_TRUE(is_complete);
    EXPECT_EQ(out.str(), "unsat\n");
}

TEST(Frontend_SMT_LRA_SAT) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (declare-fun z () Real)
    (assert (< (+ x y) z))
    (check-sat)
    )"
    };
    std::ostringstream out;
    bool const is_complete = Interpreter{}.interpret(script, out);
    EXPECT_TRUE(is_complete);
    EXPECT_EQ(out.str(), "sat\n");
}