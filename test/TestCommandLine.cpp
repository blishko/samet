#include "TestFramework.hpp"

#include <cli/CommandLine.hpp>

#include <array>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

using namespace samet::cli;

namespace {
auto parse(std::vector<std::string_view> const & args) {
    return parse_command_line(args);
}
} // namespace

TEST(CLI_InputFileOnly) {
    auto const options = parse({"input.smt2"});
    ASSERT_TRUE(options.has_value());
    EXPECT_EQ(options->input_file, "input.smt2");
    EXPECT_FALSE(options->print_statistics);
}

TEST(CLI_FlagBeforeInputFile) {
    auto const options = parse({"--stats", "input.smt2"});
    ASSERT_TRUE(options.has_value());
    EXPECT_EQ(options->input_file, "input.smt2");
    EXPECT_TRUE(options->print_statistics);
}

TEST(CLI_FlagAfterInputFile) {
    auto const options = parse({"input.smt2", "--stats"});
    ASSERT_TRUE(options.has_value());
    EXPECT_EQ(options->input_file, "input.smt2");
    EXPECT_TRUE(options->print_statistics);
}

TEST(CLI_ValidateModels) {
    auto const options = parse({"--validate-models", "input.smt2"});
    ASSERT_TRUE(options.has_value());
    EXPECT_TRUE(options->validate_models);
    EXPECT_FALSE(options->print_statistics);
}

TEST(CLI_OptionWithValue) {
    auto const before = parse({"--proof", "proof.lrat", "input.cnf"});
    auto const after = parse({"input.cnf", "--proof", "proof.lrat"});
    for (auto const & options : {before, after}) {
        ASSERT_TRUE(options.has_value());
        EXPECT_EQ(options->input_file, "input.cnf");
        EXPECT_EQ(options->proof_file, "proof.lrat");
    }
}

TEST(CLI_HelpWithoutInputFile) {
    auto const options = parse({"--help"});
    ASSERT_TRUE(options.has_value());
    EXPECT_TRUE(options->show_help);
    EXPECT_FALSE(options->input_file.has_value());
}

TEST(CLI_InvalidArguments) {
    EXPECT_FALSE(parse({}).has_value());
    EXPECT_FALSE(parse({"--stats"}).has_value());
    EXPECT_FALSE(parse({"first.smt2", "second.smt2"}).has_value());
    EXPECT_FALSE(parse({"--unknown", "input.smt2"}).has_value());
    EXPECT_FALSE(parse({"-stats", "input.smt2"}).has_value()); // A typo must not be taken for the input file
    EXPECT_FALSE(parse({"input.cnf", "--proof"}).has_value());
    EXPECT_FALSE(parse({"--proof", "--stats", "input.cnf"}).has_value()); // An option is not a value
}

TEST(CLI_UsageListsProgramAndOptions) {
    auto const text = usage("program");
    EXPECT_TRUE(text.contains("program"));
    EXPECT_TRUE(text.contains("--help"));
    EXPECT_TRUE(text.contains("--stats"));
    EXPECT_TRUE(text.contains("--proof <file>"));
}

TEST(CLI_MissingFileIsAnError) {
    std::string program = "program";
    std::string file = "no/such/directory/input";
    std::array args{program.data(), file.data()};
    bool is_called = false;
    int const exit_code = run(program, args.size(), args.data(), [&](Options const &, std::istream &) {
        is_called = true;
        return 0;
    });
    EXPECT_EQ(exit_code, 1);
    EXPECT_FALSE(is_called);
}
