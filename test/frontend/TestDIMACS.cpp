#include <TestFramework.hpp>

#include <frontend/dimacs/Driver.hpp>
#include <frontend/dimacs/Parser.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <expected>
#include <format>
#include <istream>
#include <iterator>
#include <map>
#include <optional>
#include <ostream>
#include <random>
#include <set>
#include <sstream>
#include <streambuf>
#include <string>
#include <utility>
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

/// Returns those of the texts that the parser accepts
std::vector<std::string> accepted(std::vector<std::string> const & texts) {
    std::vector<std::string> result;
    std::ranges::copy_if(texts, std::back_inserter(result),
                         [](std::string const & text) { return parse_text(text).has_value(); });
    return result;
}

struct Answer {
    std::expected<sat::Result, std::string> result;
    std::string output;
    std::string statistics;
};

Answer solve_text(std::string const & text) {
    std::istringstream input{text};
    std::ostringstream output;
    std::ostringstream statistics;
    auto result = solve(input, output, {.statistics_output = &statistics, .solver_options = {.validate_model = true}});
    return {.result = std::move(result), .output = output.str(), .statistics = statistics.str()};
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

/// Returns the proof, or nothing if the problem is satisfiable
std::optional<std::string> prove(std::string const & text) {
    std::istringstream input{text};
    std::ostringstream output;
    std::ostringstream proof;
    auto const result = solve(input, output, {.proof_output = &proof});
    if (result != sat::Result::UNSAT) { return std::nullopt; }
    return proof.str();
}

/// Reads the numbers before the next 0. The stream fails if there is no 0.
std::vector<int> read_numbers(std::istream & input) {
    std::vector<int> numbers;
    for (int number = 0; input >> number and number != 0;) {
        numbers.push_back(number);
    }
    return numbers;
}

/// Checks a proof in the LRAT format from the two texts alone. The problem must start with its header.
bool is_refutation(std::string const & proof, std::string const & problem) {
    std::map<int, std::vector<int>> clauses; // Without the deleted ones
    int last_number = 0;
    std::istringstream input{problem.substr(problem.find('\n'))};
    for (auto clause = read_numbers(input); input; clause = read_numbers(input)) {
        clauses[++last_number] = clause;
    }

    // Whether unit propagation of the antecedents, in the given order, refutes the negated clause.
    // Each antecedent must give a new literal.
    auto const follows = [&](std::vector<int> const & clause, std::vector<int> const & antecedents) {
        std::set<int> false_literals(clause.begin(), clause.end());
        for (int const antecedent : antecedents) {
            if (not clauses.contains(antecedent)) { return false; }
            std::set<int> remaining(clauses[antecedent].begin(), clauses[antecedent].end());
            std::erase_if(remaining, [&](int const literal) { return false_literals.contains(literal); });
            if (remaining.empty()) { return true; }
            if (remaining.size() > 1) { return false; }
            if (not false_literals.insert(-*remaining.begin()).second) { return false; }
        }
        return false;
    };

    std::istringstream steps{proof};
    for (int number = 0; steps >> number >> std::ws;) {
        if (steps.peek() == 'd') {
            steps.ignore();
            for (int const deleted : read_numbers(steps)) {
                if (clauses.erase(deleted) == 0) { return false; }
            }
            continue;
        }
        auto const clause = read_numbers(steps);
        auto const antecedents = read_numbers(steps);
        if (not steps or number <= last_number or not follows(clause, antecedents)) { return false; }
        if (clause.empty()) { return true; }
        clauses[number] = clause;
        last_number = number;
    }
    return false;
}

/// Accepts all text, but fails when it is flushed, like a small file on a full disk
class FullDisk : public std::streambuf {
    int_type overflow(int_type const character) override { return traits_type::not_eof(character); }
    int sync() override { return -1; }
};
} // namespace

TEST(DIMACS_Parser_Literals) {
    auto const problem = parse_text("p cnf 4 2\n1 -2 0\n-3 0\n");
    Problem const expected{.variable_count = 4,
                           .clauses = {sat::Clause{{positive(0), ~positive(1)}}, sat::Clause{{~positive(2)}}}};
    EXPECT_TRUE(problem == expected);
}

TEST(DIMACS_Parser_LayoutDoesNotMatter) {
    auto const expected = parse_text("p cnf 3 3\n1 -2 0\n0\n3 0\n");
    auto const comments = parse_text("c first\nc\np cnf 3 3\nc p cnf 1 1\n1\nc inside a clause 0\n-2 0\n0\n3 0\nc last");
    auto const one_line = parse_text("p cnf 3 3\n1 -2 0 0 3 0");
    auto const many_lines = parse_text("p cnf 3 3\n1\n-2\n\n0 0\n3\n0\n");
    auto const whitespace = parse_text("  p  cnf\t3 3 \r\n 1\t-2   0 \r\n0\r\n\r\n3 0\r\n");
    auto const satlib_end = parse_text("p cnf 3 3\n1 -2 0\n0\n3 0\n%\n0\n\n");
    ASSERT_TRUE(expected.has_value());
    EXPECT_EQ(expected->clauses.size(), 3u);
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
        "p cnf 1 1\n4294967297 0\n", // Must not wrap to 1
        "p cnf 2147483647 1\n-2147483648 0\n",
        "p cnf 1 1\n100000000000000000000000000000 0\n",
    });
    EXPECT_TRUE(wrongly_accepted.empty());
}

TEST(DIMACS_Parser_LargestVariable) {
    auto const problem = parse_text("p cnf 2147483647 1\n2147483647 -2147483647 0\n");
    Problem const expected{.variable_count = 2147483647,
                           .clauses = {sat::Clause{{positive(2147483646), ~positive(2147483646)}}}};
    EXPECT_TRUE(problem == expected);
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

TEST(DIMACS_Proof_SpecialClauses) {
    std::vector<std::string> const problems{
        "p cnf 0 1\n0\n",
        "p cnf 2 3\n1 2 0\n0\n-1 0\n",
        "p cnf 1 2\n1 0\n-1 0\n",
        "p cnf 2 4\n1 1 2 0\n1 -2 -2 0\n-1 2 2 0\n-1 -2 -1 0\n", // Repeated literals
        "p cnf 2 6\n1 -1 0\n1 2 0\n1 -2 0\n2 -1 -2 0\n-1 2 0\n-1 -2 0\n", // Tautologies
        "p cnf 3 5\n1 0\n-1 2 3 0\n2 -1 -3 0\n3 -2 -1 0\n-1 -2 -3 0\n", // Literals false at level 0
        "p cnf 4 7\n1 2 0\n1 3 0\n1 0\n3 4 0\n3 -4 0\n-3 4 0\n-3 -4 0\n", // Clauses true at level 0
    };
    for (auto const & problem : problems) {
        auto const proof = prove(problem);
        ASSERT_TRUE(proof.has_value());
        EXPECT_TRUE(is_refutation(*proof, problem));
    }
}

TEST(DIMACS_Proof_RandomProblems) {
    // Clauses can repeat a literal, be a tautology or, rarely, have fewer than three literals
    std::mt19937 rng{1};
    auto const random_below = [&](int const n) { return std::uniform_int_distribution{0, n - 1}(rng); };
    int proof_count = 0;
    for (int i = 0; i < 400; ++i) {
        int const variable_count = 3 + random_below(30);
        int const clause_count = 6 * variable_count;
        std::string problem = std::format("p cnf {} {}\n", variable_count, clause_count);
        for (int j = 0; j < clause_count; ++j) {
            for (int size = random_below(50) == 0 ? random_below(3) : 3; size > 0; --size) {
                problem += std::format("{}{} ", random_below(2) == 0 ? "-" : "", 1 + random_below(variable_count));
            }
            problem += "0\n";
        }
        auto const proof = prove(problem);
        if (not proof) { continue; }
        ++proof_count;
        EXPECT_TRUE(is_refutation(*proof, problem));
    }
    EXPECT_TRUE(proof_count > 200);
}

TEST(DIMACS_Proof_WriteErrorGivesNoAnswer) {
    std::istringstream input{"p cnf 1 2\n1 0\n-1 0\n"};
    std::ostringstream output;
    FullDisk full_disk;
    std::ostream proof{&full_disk};
    auto const result = solve(input, output, {.proof_output = &proof});
    EXPECT_FALSE(result.has_value());
    EXPECT_TRUE(output.str().empty());
}
