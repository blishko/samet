#include <TestFramework.hpp>

#include <frontend/smt/Interpreter.hpp>

#include <string>
#include <sstream>

using namespace samet::frontend::smt;

TEST(SMTLIB_ForgottenPropagation) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun p () Real)
    (declare-fun o () Real)
    (declare-fun t () Real)
    (declare-fun z () Real)
    (assert (or (= o 0.0) (= p 0.0)))
    (assert (or (and (< t 0.0) (= 0.0 (+ t p)) (= 0.0 (+ o z (* t (- 1))))) (and (< (+ (* z (- 1)) (* t (- 1))) 0.0) (= 0.0 (+ t p)) (= 0.0 (+ z p))) (and (= 0.0 z) (= 0.0 (+ o z (* t (- 1)))) (< (+ (* z (- 1)) (* t (- 1))) 0.0)) (and (= 0.0 t) (= 0.0 (+ z p)) (< (+ (* z (- 1)) (* t (- 1))) 0.0))))
    (check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "sat\n");
}