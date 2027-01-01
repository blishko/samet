#include <TestFramework.hpp>

#include <frontend/smt/Interpreter.hpp>

#include <string>
#include <sstream>

using namespace samet::frontend::smt;

namespace {
/// Runs a script that no error may stop, and returns the output
std::string run(std::string const & script, Interpreter interpreter = Interpreter{}) {
    std::istringstream input{script};
    std::ostringstream output;
    bool const is_complete = interpreter.interpret(input, output);
    ASSERT_TRUE(is_complete);
    return output.str();
}

/// Runs a script that an error must stop, and returns the output
std::string run_until_error(std::string const & script) {
    std::istringstream input{script};
    std::ostringstream output;
    bool const is_complete = Interpreter{}.interpret(input, output);
    ASSERT_FALSE(is_complete);
    return output.str();
}
} // namespace

TEST(SMT_LIB_SmokeTest_SAT) {
    auto const output = run(R"(
    (set-logic QF_LRA)(assert true)(check-sat)
    )");
    EXPECT_EQ(output, "sat\n");
}

TEST(SMT_LIB_SmokeTest_UNSAT) {
    auto const output = run(R"(
    (set-logic QF_LRA)(assert false)(check-sat)
    )");
    EXPECT_EQ(output, "unsat\n");

}

TEST(SMT_LIB_Statistics) {
    std::ostringstream statistics;
    auto const output = run(R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (assert (>= x 0.0))
    (assert (>= y 0.0))
    (assert (>= (+ x y) 1.0))
    (check-sat)
    )", Interpreter{&statistics});
    EXPECT_EQ(output, "sat\n");
    std::string const line = statistics.str();
    EXPECT_TRUE(line.starts_with("(:sat-decisions "));
    EXPECT_TRUE(line.contains(":simplex-pivots "));
    EXPECT_TRUE(line.ends_with(")\n"));
}

TEST(SMT_LIB_GetModel) {
    std::string const declarations = R"(
    (declare-fun x () Real)
    (declare-fun |a b| () Real)
    (declare-fun y () Real)
    (declare-fun z () Real)
    (declare-fun p () Bool)
    (declare-fun q () Bool)
    )";
    std::string const assertions = R"(
    (define-fun two () Real 2.0)
    (assert (= x 5.0))
    (assert (= |a b| (- 5.0)))
    (assert (= (* two y) 3.0))
    (assert (= (* 3.0 z) (- 1.0)))
    (assert (and p (not q)))
    (check-sat)
    )";
    auto const output = run("(set-logic QF_LRA)" + declarations + assertions + "(get-model)");
    auto const model_begin = output.find('(');
    auto const model_end = output.rfind(')');
    ASSERT_TRUE(model_begin < model_end and model_end != std::string::npos);
    // The assertions must hold if the definitions from the model replace the declarations
    std::string const definitions = output.substr(model_begin + 1, model_end - model_begin - 1);
    auto const output_with_model = run("(set-logic QF_LRA)" + definitions + assertions);
    EXPECT_EQ(output_with_model, "sat\n");
}

TEST(SMT_LIB_GetModel_NoCurrentModel) {
    for (std::string const commands : {
             "",
             "(assert false)(check-sat)",
             "(check-sat)(assert false)",
             "(check-sat)(declare-fun x () Real)",
             "(check-sat)(define-fun one () Real 1.0)",
         }) {
        auto const output = run("(set-logic QF_LRA)" + commands + "(get-model)");
        EXPECT_TRUE(output.contains("error"));
    }
}

TEST(SMT_LIB_GetModel_CurrentModel) {
    for (std::string const commands : {
             "(check-sat)(set-info :status sat)",
             "(check-sat)(set-option :verbosity 0)",
             "(check-sat)(assert p)(get-model)(check-sat)",
         }) {
        auto const output = run("(set-logic QF_LRA)(declare-fun p () Bool)" + commands + "(get-model)");
        EXPECT_TRUE(output.contains("define-fun"));
    }
}

TEST(SMT_LIB_ReservedSymbols) {
    for (std::string const command : {
             "(declare-fun @8 () Real)",
             "(declare-fun |@8| () Real)",
             "(declare-fun .x () Real)",
             "(define-fun @8 () Real 1.0)",
         }) {
        auto const output = run_until_error("(set-logic QF_LRA)" + command);
        EXPECT_TRUE(output.starts_with(R"((error "line 1, column )"));
    }
}

TEST(SMT_LIB_ErrorStopsScript) {
    auto const first_token = run_until_error("](check-sat)");
    auto const extra_parenthesis = run_until_error("(check-sat)\n  (assert true))(check-sat)");
    auto const end_of_input = run_until_error("(check-sat)\n(assert (and true");
    EXPECT_TRUE(first_token.starts_with(R"((error "line 1, column 1: )"));
    EXPECT_TRUE(extra_parenthesis.starts_with("sat\n(error \"line 2, column 16: "));
    EXPECT_TRUE(end_of_input.starts_with("sat\n(error \"line 2, column 18: "));
    for (auto const & output : {first_token, extra_parenthesis, end_of_input}) {
        EXPECT_TRUE(output.ends_with("\")\n")); // No answer after the error
    }
}

TEST(SMT_LIB_SyntaxErrors) {
    for (std::string const script : {
             "(assert)",
             "(assert ())",
             "(assert (not))",
             "(assert (and))",
             "(assert (let ((x)) x))",
             "(assert (let ((x true))))",
             "(assert (let () ))",
             "(define-fun x () Real)",
             "(declare-fun x () )",
             "(declare-fun x () 5)",
             "(declare-fun x () ())",
             "(declare-fun x (5) Real)",
             "(declare-fun x (",
             "(declare-fun x (Foo) Real)",
             "(set-info :source \"abc)\n(check-sat)\n", // The error is where the string starts
         }) {
        auto const output = run_until_error(script);
        EXPECT_TRUE(output.starts_with("(error \"line 1, column "));
    }
}

TEST(SMT_LIB_UnknownNames) {
    std::string const declarations = "(declare-fun x () Real)";
    for (std::string const command : {
             "(assert (< y 1.0))",
             "(assert (f x))",
             "(assert (let ((y x)) (< x z)))",
             "(assert (and (let ((y x)) (< x y)) (< x y)))", // Outside the scope of the let
             "(declare-fun y () Foo)",
             "(define-fun y () Foo 1.0)",
         }) {
        auto const output = run_until_error(declarations + command);
        EXPECT_TRUE(output.starts_with("(error \"line 1, column "));
    }
    auto const location = run_until_error("(declare-fun x () Real)\n(assert (< (+ x |a\"b|) 1.0))");
    EXPECT_TRUE(location.starts_with("(error \"line 2, column 17: "));
    EXPECT_TRUE(location.contains("a\"\"b")); // In a string, a quote is written twice
}

TEST(SMT_LIB_RepeatedNames) {
    std::string const declaration = "(declare-fun x () Real)";
    std::string const definition = "(define-fun x () Real 1.0)";
    for (std::string const & script : {
             declaration + declaration,
             declaration + definition,
             definition + declaration,
             definition + definition,
             std::string("(declare-fun true () Bool)"),
             std::string("(define-fun false () Bool true)"),
             std::string("(assert (let ((p true) (p false)) p))"),
         }) {
        auto const output = run_until_error(script);
        EXPECT_TRUE(output.starts_with("(error \"line 1, column "));
    }
}

TEST(SMT_LIB_GetProof) {
    auto const output = run(R"(
    (set-option :produce-proofs true)
    (set-logic QF_LRA)
    (declare-fun |a b| () Real)
    (declare-fun y () Real)
    (declare-fun p () Bool)
    (assert (or p (= (* 2.0 |a b|) (+ y 1.0))))
    (assert (>= (ite p |a b| y) 3.0))
    (assert (<= |a b| 1.5))
    (check-sat)
    (get-proof)
    )");
    EXPECT_TRUE(output.starts_with("unsat\n"));
    EXPECT_TRUE(output.contains("(assume "));
    EXPECT_TRUE(output.contains("(step "));
}

// Writing the proof must not need stack space for each level
TEST(SMT_LIB_GetProof_DeeplyNestedAssertion) {
    std::string formula;
    for (int i = 0; i < 20'000; ++i) { formula += "(or (and "; }
    formula += "a";
    for (int i = 0; i < 20'000; ++i) { formula += " a) b)"; }
    auto const output = run("(set-option :produce-proofs true)(set-logic QF_LRA)"
                            "(declare-fun a () Bool)(declare-fun b () Bool)"
                            "(assert " + formula + ")(assert (not a))(assert (not b))(check-sat)(get-proof)");
    EXPECT_TRUE(output.starts_with("unsat\n"));
    EXPECT_TRUE(output.contains("(step "));
}

TEST(SMT_LIB_GetProof_NoCurrentProof) {
    for (std::string const script : {
             "(set-option :produce-proofs true)(set-logic QF_LRA)",
             "(set-logic QF_LRA)(assert false)(check-sat)",
             "(set-option :produce-proofs true)(set-option :produce-proofs false)(set-logic QF_LRA)"
             "(assert false)(check-sat)",
             "(set-option :produce-proofs true)(set-logic QF_LRA)(check-sat)",
             "(set-option :produce-proofs true)(set-logic QF_LRA)(assert false)(check-sat)(assert true)",
         }) {
        auto const output = run(script + "(get-proof)");
        EXPECT_TRUE(output.contains("error"));
    }
}

TEST(SMT_LIB_ProduceProofs_OnlyAtTheStart) {
    auto const late_option = run("(set-logic QF_LRA)(set-option :produce-proofs true)");
    auto const early_option = run("(set-info :status unsat)(set-option :produce-proofs true)(set-logic QF_LRA)");
    EXPECT_TRUE(late_option.contains("error"));
    EXPECT_TRUE(early_option.empty());
}

TEST(SMT_LIB_LongDecimal) {
    auto const output = run(R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (assert (= x 0.0012345678901234567890))
    (assert (< x 0.0))
    (check-sat)
    )");
    EXPECT_EQ(output, "unsat\n");
}

namespace {
bool are_equivalent(std::string const & first, std::string const & second) {
    auto const output = run(R"(
    (set-logic QF_LRA)
    (declare-fun a () Bool)
    (declare-fun b () Bool)
    (declare-fun c () Bool)
    (declare-fun d () Bool)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (declare-fun z () Real)
    (assert (not (= )" + first + " " + second + R"()))
    (check-sat)
    )");
    return output == "unsat\n";
}
} // namespace

// Operators that SMT-LIB defines for more than two arguments by means of the binary ones
TEST(SMT_LIB_OperatorsWithMoreArguments) {
    EXPECT_TRUE(are_equivalent("(= x y z)", "(and (= x y) (= y z))"));
    EXPECT_TRUE(are_equivalent("(= a b c)", "(and (= a b) (= b c))"));
    EXPECT_TRUE(are_equivalent("(< x y z)", "(and (< x y) (< y z))"));
    EXPECT_TRUE(are_equivalent("(<= x y z)", "(and (<= x y) (<= y z))"));
    EXPECT_TRUE(are_equivalent("(> x y z)", "(and (> x y) (> y z))"));
    EXPECT_TRUE(are_equivalent("(>= x y z)", "(and (>= x y) (>= y z))"));
    EXPECT_TRUE(are_equivalent("(=> a b c)", "(=> a (=> b c))"));
    EXPECT_TRUE(are_equivalent("(=> a b c d)", "(=> a (=> b (=> c d)))"));
    EXPECT_TRUE(are_equivalent("(xor a b c)", "(xor (xor a b) c)"));
    EXPECT_TRUE(are_equivalent("(- x y z)", "(- (- x y) z)"));
    EXPECT_TRUE(are_equivalent("(/ x 2.0 4.0)", "(/ (/ x 2.0) 4.0)"));
}

TEST(SMTLIB_Regression_CDCL_ForgottenPropagation) {
    auto const output = run(R"(
    (set-logic QF_LRA)
    (declare-fun p () Real)
    (declare-fun o () Real)
    (declare-fun t () Real)
    (declare-fun z () Real)
    (assert (or (= o 0.0) (= p 0.0)))
    (assert (or (and (< t 0.0) (= 0.0 (+ t p)) (= 0.0 (+ o z (* t (- 1))))) (and (< (+ (* z (- 1)) (* t (- 1))) 0.0) (= 0.0 (+ t p)) (= 0.0 (+ z p))) (and (= 0.0 z) (= 0.0 (+ o z (* t (- 1)))) (< (+ (* z (- 1)) (* t (- 1))) 0.0)) (and (= 0.0 t) (= 0.0 (+ z p)) (< (+ (* z (- 1)) (* t (- 1))) 0.0))))
    (check-sat)
    )", Interpreter{nullptr, {.validate_model = true}});
    EXPECT_EQ(output, "sat\n");
}

TEST(SMTLIB_Regression_CDCL_CannotNotifyLiteralsLazily) {
    auto const output = run(R"(
    (set-logic QF_LRA)
    (declare-fun x () Real)
    (declare-fun y () Real)
    (assert (or (and (< y 0.0) (= 0.0 (+ x 1.0))) (and (= x 0.0) (= 0.0 (+ 1.0 y))) (and (= x 0.0) (= 0.0 (+ 2.0 x)))))
    (assert (= y 0.0))
    (check-sat)
    )");
    EXPECT_EQ(output, "unsat\n");
}

TEST(SMTLIB_Regression_SAT_InsufficientPropagationWhileProcessingExternalInformation) {
    auto const output = run(R"(
    (declare-fun r () Real)
    (declare-fun p () Real)
    (declare-fun pr () Real)
    (declare-fun o () Real)
    (declare-fun m () Real)
    (assert (= 0.0 (+ m p)))
    (assert (or (= r 0.0) (= pr 0.0)))
    (assert (and (> o 0.0) (or (and (= 0.0 (+ 1.0 m (* o (- 1)))) (= 0.0 (+ 1.0 m))) (and (= 0.0 (+ o m pr)) (= m 0.0)) (and (= p 0.0) (= 0.0 (+ o m pr))))))
    (check-sat)
    )", Interpreter{nullptr, {.validate_model = true}});
    EXPECT_EQ(output, "sat\n");
}
