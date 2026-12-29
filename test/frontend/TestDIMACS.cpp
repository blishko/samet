#include <TestFramework.hpp>

#include <frontend/dimacs/Driver.hpp>
#include <frontend/dimacs/Parser.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <expected>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace samet;
using namespace samet::frontend::dimacs;

namespace {
sat::Literal positive(sat::index_t const index) {
    return sat::Literal{sat::Variable{index}};
}

std::expected<Problem, std::string> parse_text(std::string const & text) {
    std::istringstream input{text};
    return parse(input);
}

/// The literals of each clause, or nothing if the text is not valid
std::optional<std::vector<std::vector<sat::Literal>>> parse_clauses(std::string const & text) {
    auto const problem = parse_text(text);
    if (not problem) { return std::nullopt; }
    std::vector<std::vector<sat::Literal>> clauses;
    for (auto const & clause : problem->clauses) {
        clauses.emplace_back(clause.begin(), clause.end());
    }
    return clauses;
}

/// Returns those of the texts that the parser accepts
std::vector<std::string> accepted(std::vector<std::string> const & texts) {
    std::vector<std::string> result;
    std::ranges::copy_if(texts, std::back_inserter(result),
                         [](std::string const & text) { return parse_text(text).has_value(); });
    return result;
}

struct Answer {
    std::optional<sat::Result> result; // Absent if the text is not valid
    std::string output;
    std::string statistics;
};

Answer solve_text(std::string const & text) {
    std::istringstream input{text};
    std::ostringstream output;
    std::ostringstream statistics;
    auto const result = solve(input, output, &statistics, {.validate_model = true});
    return {.result = result ? std::optional{*result} : std::nullopt,
            .output = output.str(),
            .statistics = statistics.str()};
}

/// The numbers in the lines that start with "v"
std::vector<int> printed_model(std::string const & output) {
    std::vector<int> model;
    std::istringstream lines{output};
    for (std::string line; std::getline(lines, line);) {
        if (not line.starts_with("v ")) { continue; }
        std::istringstream numbers{line.substr(2)};
        for (int number = 0; numbers >> number;) {
            model.push_back(number);
        }
    }
    return model;
}
} // namespace

TEST(DIMACS_Parser_Literals) {
    auto const problem = parse_text("p cnf 4 2\n1 -2 0\n-3 0\n");
    auto const clauses = parse_clauses("p cnf 4 2\n1 -2 0\n-3 0\n");
    ASSERT_TRUE(problem.has_value());
    EXPECT_EQ(problem->variable_count, 4u);
    std::vector<std::vector<sat::Literal>> const expected{{positive(0), ~positive(1)}, {~positive(2)}};
    EXPECT_TRUE(clauses == expected);
}

TEST(DIMACS_Parser_LayoutDoesNotMatter) {
    auto const expected = parse_clauses("p cnf 3 3\n1 -2 0\n0\n3 0\n");
    auto const comments = parse_clauses("c first\nc\np cnf 3 3\nc p cnf 1 1\n1\nc inside a clause 0\n-2 0\n0\n3 0\nc last");
    auto const one_line = parse_clauses("p cnf 3 3\n1 -2 0 0 3 0");
    auto const many_lines = parse_clauses("p cnf 3 3\n1\n-2\n\n0 0\n3\n0\n");
    auto const whitespace = parse_clauses("  p  cnf\t3 3 \r\n 1\t-2   0 \r\n0\r\n\r\n3 0\r\n");
    auto const satlib_end = parse_clauses("p cnf 3 3\n1 -2 0\n0\n3 0\n%\n0\n\n");
    ASSERT_TRUE(expected.has_value());
    EXPECT_EQ(expected->size(), 3u);
    EXPECT_TRUE(comments == expected);
    EXPECT_TRUE(one_line == expected);
    EXPECT_TRUE(many_lines == expected);
    EXPECT_TRUE(whitespace == expected);
    EXPECT_TRUE(satlib_end == expected);
}

TEST(DIMACS_Parser_InvalidHeader) {
    auto const wrongly_accepted = accepted({
        "",
        "c only a comment\n",
        "1 0\n",
        "1 0\np cnf 1 1\n",
        "p cnf\n",
        "p cnf 1\n1 0\n", // The next line must not complete the header
        "p cnf 1 1 1\n0\n",
        "p dnf 1 1\n1 0\n",
        "p cnf x 1\n1 0\n",
        "p cnf -1 0\n",
        "p cnf 1 -1\n",
        "p cnf 99999999999999999999 0\n",
        "p cnf 1 1\np cnf 1 1\n1 0\n",
    });
    EXPECT_TRUE(wrongly_accepted.empty());
}

TEST(DIMACS_Parser_InvalidClauses) {
    auto const wrongly_accepted = accepted({
        "p cnf 2 1\n1 x 0\n",
        "p cnf 2 1\n1 2x 0\n",
        "p cnf 2 1\n1 - 0\n",
        "p cnf 2 1\n1 3 0\n",
        "p cnf 2 1\n1 -3 0\n",
        "p cnf 2 1\n1 2\n",
        "p cnf 2 1\n1 2\n%\n0\n",
        "p cnf 2 2\n1 2 0\n",
        "p cnf 2 1\n1 0\n2 0\n",
    });
    EXPECT_TRUE(wrongly_accepted.empty());
}

TEST(DIMACS_Parser_LargeNumbers) {
    auto const largest = parse_clauses("p cnf 2147483647 1\n2147483647 -2147483647 0\n");
    auto const smallest_integer = parse_text("p cnf 2147483647 1\n-2147483648 0\n");
    auto const wraps_to_one = parse_text("p cnf 1 1\n4294967297 0\n");
    auto const longer_than_any_integer = parse_text("p cnf 1 1\n100000000000000000000000000000 0\n");
    std::vector<std::vector<sat::Literal>> const expected{{positive(2147483646), ~positive(2147483646)}};
    EXPECT_TRUE(largest == expected);
    EXPECT_FALSE(smallest_integer.has_value());
    EXPECT_FALSE(wraps_to_one.has_value());
    EXPECT_FALSE(longer_than_any_integer.has_value());
}

TEST(DIMACS_Parser_ErrorHasLineNumber) {
    auto const problem = parse_text("c comment\np cnf 1 2\n1 0\n\n2 0\n");
    ASSERT_FALSE(problem.has_value());
    EXPECT_TRUE(problem.error().contains('5'));
}

TEST(DIMACS_Solve_Satisfiable) {
    auto const answer = solve_text("p cnf 3 3\n1 2 0\n-1 0\n-2 3 0\n");
    auto const model = printed_model(answer.output);
    std::vector<int> const expected{-1, 2, 3, 0};
    EXPECT_TRUE(answer.result == sat::Result::SAT);
    EXPECT_TRUE(answer.output.starts_with("s SATISFIABLE\n"));
    EXPECT_TRUE(model == expected);
}

TEST(DIMACS_Solve_Unsatisfiable) {
    auto const answer = solve_text("p cnf 2 4\n1 2 0\n1 -2 0\n-1 2 0\n-1 -2 0\n");
    EXPECT_TRUE(answer.result == sat::Result::UNSAT);
    EXPECT_EQ(answer.output, "s UNSATISFIABLE\n");
}

TEST(DIMACS_Solve_ModelHasAllDeclaredVariables) {
    auto const answer = solve_text("p cnf 1000 1\n-7 0\n");
    auto const model = printed_model(answer.output);
    EXPECT_TRUE(answer.result == sat::Result::SAT);
    ASSERT_EQ(model.size(), 1001u);
    for (std::size_t i = 0; i < 1000; ++i) {
        EXPECT_EQ(std::abs(model[i]), static_cast<int>(i) + 1);
    }
    EXPECT_EQ(model[6], -7);
    EXPECT_EQ(model[1000], 0);
}

TEST(DIMACS_Solve_NoClauses) {
    auto const with_variables = solve_text("p cnf 2 0\n");
    auto const without_variables = solve_text("p cnf 0 0\n");
    auto const model_with_variables = printed_model(with_variables.output);
    auto const model_without_variables = printed_model(without_variables.output);
    EXPECT_TRUE(with_variables.result == sat::Result::SAT);
    EXPECT_EQ(model_with_variables.size(), 3u);
    EXPECT_TRUE(without_variables.result == sat::Result::SAT);
    EXPECT_TRUE(model_without_variables == std::vector{0});
}

TEST(DIMACS_Solve_EmptyClause) {
    auto const only_empty = solve_text("p cnf 0 1\n0\n");
    auto const with_others = solve_text("p cnf 2 3\n1 2 0\n0\n-1 0\n");
    EXPECT_TRUE(only_empty.result == sat::Result::UNSAT);
    EXPECT_TRUE(with_others.result == sat::Result::UNSAT);
}

TEST(DIMACS_Solve_InvalidInputHasNoAnswer) {
    auto const answer = solve_text("p cnf 1 2\n1 0\n");
    EXPECT_FALSE(answer.result.has_value());
    EXPECT_TRUE(answer.output.empty());
}

TEST(DIMACS_Solve_Statistics) {
    auto const answer = solve_text("p cnf 2 1\n1 2 0\n");
    EXPECT_TRUE(answer.statistics.contains(":sat-decisions "));
}
