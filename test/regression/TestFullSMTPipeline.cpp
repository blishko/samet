#include <TestFramework.hpp>

#include <frontend/smt/Interpreter.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <sstream>

using namespace samet::frontend::smt;

TEST(SMT_LIB_SmokeTest_SAT) {
    std::istringstream script{R"(
    (set-logic QF_LRA)(assert true)(check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "sat\n");
}

TEST(SMT_LIB_SmokeTest_UNSAT) {
    std::istringstream script{R"(
    (set-logic QF_LRA)(assert false)(check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "unsat\n");

}

TEST(SMT_LIB_Statistics) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (assert (>= x 0.0))
    (assert (>= y 0.0))
    (assert (>= (+ x y) 1.0))
    (check-sat)
    )"
    };
    std::ostringstream out;
    std::ostringstream statistics;
    Interpreter{&statistics}.interpret(script, out);
    EXPECT_EQ(out.str(), "sat\n");
    std::string const line = statistics.str();
    EXPECT_TRUE(line.starts_with("(:sat-decisions "));
    EXPECT_TRUE(line.contains(":simplex-pivots "));
    EXPECT_TRUE(line.ends_with(")\n"));
}

TEST(SMT_LIB_LongDecimal) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (assert (= x 0.0012345678901234567890))
    (assert (< x 0.0))
    (check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "unsat\n");
}

TEST(SMT_LIB_InterpretFile_MissingFile) {
    auto const result = Interpreter{}.interpret_file("no/such/directory/input.smt2");
    EXPECT_FALSE(result.has_value());
}

TEST(SMT_LIB_InterpretFile_ExistingFile) {
    auto const path = std::filesystem::temp_directory_path() / "samet_test_interpret_file.smt2";
    std::ofstream(path) << "(exit)\n";
    auto const result = Interpreter{}.interpret_file(path.string());
    std::filesystem::remove(path);
    EXPECT_TRUE(result.has_value());
}

TEST(SMTLIB_Regression_CDCL_ForgottenPropagation) {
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

TEST(SMTLIB_Regression_CDCL_CannotNotifyLiteralsLazily) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (assert (or (and (< y 0.0) (= 0.0 (+ x 1.0))) (and (= x 0.0) (= 0.0 (+ 1.0 y))) (and (= x 0.0) (= 0.0 (+ 2.0 x)))))
    (assert (= y 0.0))
    (check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "unsat\n");
}

TEST(SMTLIB_Regression_SAT_InsufficientPropagationWhileProcessingExternalInformation) {
    std::istringstream script{R"(
    (declare-fun r () Real)
    (declare-fun p () Real)
    (declare-fun pr () Real)
    (declare-fun o () Real)
    (declare-fun m () Real)
    (assert (= 0.0 (+ m p)))
    (assert (or (= r 0.0) (= pr 0.0)))
    (assert (and (> o 0.0) (or (and (= 0.0 (+ 1.0 m (* o (- 1)))) (= 0.0 (+ 1.0 m))) (and (= 0.0 (+ o m pr)) (= m 0.0)) (and (= p 0.0) (= 0.0 (+ o m pr))))))
    (check-sat)
    )"
    };
    std::ostringstream out;
    Interpreter{}.interpret(script, out);
    EXPECT_EQ(out.str(), "sat\n");
}
