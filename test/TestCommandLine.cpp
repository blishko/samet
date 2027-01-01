#include "TestFramework.hpp"

#include <cli/CommandLine.hpp>

#include <expected>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <stdlib.h>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>
#include <vector>

using samet::cli::Arguments;
using samet::cli::Help;
using samet::cli::Mode;

namespace {
auto parse(std::vector<std::string_view> const & args) {
    return samet::cli::parse(args);
}

/// Throws if the arguments do not ask to solve a file
Arguments parse_arguments(std::vector<std::string_view> const & args) {
    return std::get<Arguments>(parse(args).value());
}

/// Throws if the arguments do not ask for help
std::string parse_help(std::vector<std::string_view> const & args) {
    return std::get<Help>(parse(args).value()).text;
}

constexpr std::string_view satisfiable_cnf = "p cnf 2 2\n1 2 0\n-1 0\n";
constexpr std::string_view unsatisfiable_cnf = "p cnf 1 2\n1 0\n-1 0\n";
constexpr std::string_view unsatisfiable_script = "(set-logic QF_LRA)\n"
                                                  "(declare-fun x () Real)\n"
                                                  "(assert (< x x))\n"
                                                  "(check-sat)\n";

/// A new directory, deleted at the end of the test
class TemporaryDirectory {
public:
    TemporaryDirectory() : path((std::filesystem::temp_directory_path() / "samet-XXXXXX").string()) {
        if (not mkdtemp(path.data())) { throw std::runtime_error("Cannot create a temporary directory"); }
    }
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    TemporaryDirectory(TemporaryDirectory const &) = delete;
    TemporaryDirectory & operator=(TemporaryDirectory const &) = delete;

    /// The path of a file in the directory, which need not exist
    [[nodiscard]] std::string file(std::string_view const name) const { return path + '/' + std::string(name); }

    /// Creates a file and returns its path
    std::string create(std::string_view const name, std::string_view const content) const {
        std::ofstream(file(name)) << content;
        return file(name);
    }
private:
    std::string path;
};

struct Outcome {
    int exit_code;
    std::string output;
    std::string errors;
};

Outcome run(std::vector<std::string_view> const & args) {
    std::ostringstream output;
    std::ostringstream errors;
    int const exit_code = samet::cli::run(args, output, errors);
    return {exit_code, output.str(), errors.str()};
}
} // namespace

TEST(CLI_InputFileOnly) {
    auto const sat = parse_arguments({"sat", "input"});
    auto const smt = parse_arguments({"smt", "input"});
    EXPECT_TRUE(sat.mode == Mode::SAT);
    EXPECT_TRUE(smt.mode == Mode::SMT);
    for (auto const & arguments : {sat, smt}) {
        EXPECT_EQ(arguments.input_file, "input");
        EXPECT_FALSE(arguments.proof_file.has_value());
        EXPECT_FALSE(arguments.print_statistics);
        EXPECT_FALSE(arguments.validate_models);
    }
}

TEST(CLI_OptionsBeforeAndAfterInputFile) {
    auto const before = parse_arguments({"sat", "--stats", "--proof", "proof.lrat", "input.cnf"});
    auto const after = parse_arguments({"sat", "input.cnf", "--proof", "proof.lrat", "--stats"});
    for (auto const & arguments : {before, after}) {
        EXPECT_EQ(arguments.input_file, "input.cnf");
        EXPECT_EQ(arguments.proof_file, "proof.lrat");
        EXPECT_TRUE(arguments.print_statistics);
        EXPECT_FALSE(arguments.validate_models);
    }
}

TEST(CLI_ValidateModels) {
    auto const sat = parse_arguments({"sat", "--validate-models", "input.cnf"});
    auto const smt = parse_arguments({"smt", "--validate-models", "input.smt2"});
    for (auto const & arguments : {sat, smt}) {
        EXPECT_TRUE(arguments.validate_models);
        EXPECT_FALSE(arguments.print_statistics);
    }
}

TEST(CLI_ProofIsOnlyForSatMode) {
    auto const smt = parse({"smt", "--proof", "proof", "input.smt2"});
    auto const sat_help = parse_help({"sat", "--help"});
    auto const smt_help = parse_help({"smt", "--help"});
    ASSERT_FALSE(smt.has_value());
    EXPECT_TRUE(smt.error().contains("Unknown option '--proof'"));
    EXPECT_TRUE(sat_help.contains("--proof <file>"));
    EXPECT_FALSE(smt_help.contains("--proof"));
}

TEST(CLI_HelpOfProgramListsModes) {
    auto const help = parse_help({"--help"});
    EXPECT_TRUE(help.contains("samet <mode>"));
    EXPECT_TRUE(help.contains("sat"));
    EXPECT_TRUE(help.contains("smt"));
}

TEST(CLI_HelpOfModeListsOptions) {
    for (std::string const mode : {"sat", "smt"}) {
        auto const help = parse_help({mode, "--help"});
        EXPECT_TRUE(help.contains("samet " + mode));
        EXPECT_TRUE(help.contains("--help"));
        EXPECT_TRUE(help.contains("--stats"));
        EXPECT_TRUE(help.contains("--validate-models"));
    }
}

TEST(CLI_HelpWinsOverInvalidArguments) {
    auto const after_unknown_option = parse_help({"sat", "--unknown", "--help"});
    auto const instead_of_value = parse_help({"sat", "--proof", "--help"});
    for (auto const & help : {after_unknown_option, instead_of_value}) {
        EXPECT_TRUE(help.contains("Usage: samet sat"));
    }
}

TEST(CLI_MissingOrUnknownMode) {
    auto const missing = parse({});
    auto const unknown = parse({"input.smt2"});
    auto const option_first = parse({"--stats", "smt", "input.smt2"});
    for (auto const & result : {missing, unknown, option_first}) {
        ASSERT_FALSE(result.has_value());
        EXPECT_TRUE(result.error().contains("Usage: samet <mode>"));
    }
    EXPECT_TRUE(missing.error().contains("Missing mode"));
    EXPECT_TRUE(unknown.error().contains("Unknown mode 'input.smt2'"));
    EXPECT_TRUE(option_first.error().contains("Unknown mode '--stats'"));
}

TEST(CLI_InvalidArgumentsOfMode) {
    std::vector<std::vector<std::string_view>> const invalid{
        {"sat"},
        {"sat", "--stats"},
        {"sat", "first.cnf", "second.cnf"},
        {"sat", "", "input.cnf"}, // An empty name is still a name
        {"sat", "--unknown", "input.cnf"},
        {"sat", "-stats"}, // A typo must not be taken for the input file
        {"sat", "input.cnf", "--proof"},
        {"sat", "--proof", "--stats", "input.cnf"}, // An option is not a value
    };
    for (auto const & args : invalid) {
        auto const result = parse(args);
        ASSERT_FALSE(result.has_value());
        EXPECT_TRUE(result.error().contains("Usage: samet sat"));
    }
}

TEST(CLI_RunPrintsHelp) {
    auto const outcome = run({"--help"});
    EXPECT_EQ(outcome.exit_code, 0);
    EXPECT_NEQ(outcome.output, "");
    EXPECT_EQ(outcome.errors, "");
}

TEST(CLI_RunReportsErrors) {
    auto const invalid_arguments = run({});
    auto const missing_file = run({"sat", "no/such/directory/input"});
    for (auto const & outcome : {invalid_arguments, missing_file}) {
        EXPECT_EQ(outcome.exit_code, 1);
        EXPECT_EQ(outcome.output, "");
        EXPECT_NEQ(outcome.errors, "");
    }
    EXPECT_TRUE(missing_file.errors.contains("no/such/directory/input"));
}

TEST(CLI_RunSatMode) {
    TemporaryDirectory const directory;
    auto const satisfiable = directory.create("sat.cnf", satisfiable_cnf);
    auto const unsatisfiable = directory.create("unsat.cnf", unsatisfiable_cnf);
    auto const sat = run({"sat", satisfiable});
    auto const unsat = run({"sat", unsatisfiable});
    auto const with_statistics = run({"sat", "--stats", unsatisfiable});
    EXPECT_EQ(sat.exit_code, 10);
    EXPECT_TRUE(sat.output.starts_with("s SATISFIABLE\n"));
    EXPECT_EQ(sat.errors, "");
    EXPECT_EQ(unsat.exit_code, 20);
    EXPECT_EQ(unsat.output, "s UNSATISFIABLE\n");
    EXPECT_EQ(unsat.errors, "");
    EXPECT_EQ(with_statistics.output, unsat.output);
    EXPECT_NEQ(with_statistics.errors, "");
}

TEST(CLI_RunSmtMode) {
    TemporaryDirectory const directory;
    auto const script = directory.create("input.smt2", unsatisfiable_script);
    auto const unsat = run({"smt", script});
    auto const with_statistics = run({"smt", "--stats", script});
    EXPECT_EQ(unsat.exit_code, 0);
    EXPECT_EQ(unsat.output, "unsat\n");
    EXPECT_EQ(unsat.errors, "");
    EXPECT_EQ(with_statistics.output, unsat.output);
    EXPECT_NEQ(with_statistics.errors, "");
}

TEST(CLI_RunReportsErrorsInScript) {
    TemporaryDirectory const directory;
    auto const syntax_error = directory.create("syntax.smt2", "(check-sat))");
    auto const no_model = directory.create("model.smt2", "(get-model)");
    auto const stopped = run({"smt", syntax_error});
    auto const continued = run({"smt", no_model});
    EXPECT_EQ(stopped.exit_code, 1);
    EXPECT_TRUE(stopped.output.starts_with("sat\n(error \"line 1, column 12: "));
    EXPECT_EQ(stopped.errors, "");
    EXPECT_EQ(continued.exit_code, 0);
    EXPECT_TRUE(continued.output.starts_with("(error "));
    EXPECT_EQ(continued.errors, "");
}

TEST(CLI_RunWritesProof) {
    TemporaryDirectory const directory;
    auto const input = directory.create("input.cnf", unsatisfiable_cnf);
    auto const proof = directory.file("proof.lrat");
    auto const outcome = run({"sat", "--proof", proof, input});
    EXPECT_EQ(outcome.exit_code, 20);
    ASSERT_TRUE(std::filesystem::exists(proof));
    EXPECT_TRUE(std::filesystem::file_size(proof) > 0);
}

TEST(CLI_RunDoesNotOverwriteInputFile) {
    TemporaryDirectory const directory;
    auto const input = directory.create("input.cnf", unsatisfiable_cnf);
    auto const outcome = run({"sat", "--proof", input, input});
    std::ostringstream content;
    content << std::ifstream(input).rdbuf();
    EXPECT_EQ(outcome.exit_code, 1);
    EXPECT_EQ(outcome.output, "");
    EXPECT_NEQ(outcome.errors, "");
    EXPECT_EQ(content.str(), unsatisfiable_cnf);
}
