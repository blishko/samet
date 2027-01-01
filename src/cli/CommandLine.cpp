#include "CommandLine.hpp"

#include <frontend/dimacs/Driver.hpp>
#include <frontend/smt/Interpreter.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <array>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <ostream>
#include <ranges>
#include <string>
#include <system_error>
#include <variant>
#include <vector>

namespace samet::cli {

namespace {
using Flag = bool Arguments::*;
using File = std::optional<std::string> Arguments::*; // The option has a value, the name of the file

struct Option {
    std::string_view name;
    std::string_view description;
    std::variant<Flag, File> target;

    [[nodiscard]] std::string usage() const {
        return std::format("{}{}", name, std::holds_alternative<File>(target) ? " <file>" : "");
    }
};

/// Solves the input and returns the exit code, or an error message
using Solve = std::expected<int, std::string> (*)(Arguments const &, std::istream & input, std::ostream & output,
                                                  std::ostream & errors);

struct ModeDescription {
    Mode id;
    std::string_view name;
    std::string_view description;
    std::span<Option const> options;
    Solve solve;
};

std::expected<int, std::string> solve_sat(Arguments const & arguments, std::istream & input, std::ostream & output,
                                          std::ostream & errors) {
    std::ofstream proof;
    if (arguments.proof_file) {
        std::error_code error; // Ignored, because the proof file need not exist yet
        if (std::filesystem::equivalent(*arguments.proof_file, arguments.input_file, error)) {
            return std::unexpected("The proof would overwrite the input file");
        }
        proof.open(*arguments.proof_file);
        if (not proof.is_open()) {
            return std::unexpected(std::format("Cannot open file '{}'", *arguments.proof_file));
        }
    }
    return frontend::dimacs::solve(input, output,
                                   {.statistics_output = arguments.print_statistics ? &errors : nullptr,
                                    .proof_output = arguments.proof_file ? &proof : nullptr,
                                    .solver_options = {.validate_model = arguments.validate_models}})
        .transform([](sat::Result const result) {
            return result == sat::Result::SAT ? 10 : 20; // The exit codes of the SAT competitions
        });
}

std::expected<int, std::string> solve_smt(Arguments const & arguments, std::istream & input, std::ostream & output,
                                          std::ostream & errors) {
    auto const statistics_output = arguments.print_statistics ? &errors : nullptr;
    frontend::smt::Interpreter interpreter(statistics_output, {.validate_model = arguments.validate_models});
    return interpreter.interpret(input, output) ? 0 : 1;
}

// To add an option, add a field to Arguments, a constant here, and the constant to the modes that accept it
constexpr Option proof_option{"--proof", "Write the proof to a file in the LRAT format", &Arguments::proof_file};
constexpr Option statistics_option{"--stats", "Print statistics to stderr after each answer",
                                   &Arguments::print_statistics};
constexpr Option validate_models_option{
    "--validate-models", "Check that the model satisfies the input before answering", &Arguments::validate_models};

constexpr std::array sat_options{proof_option, statistics_option, validate_models_option};
constexpr std::array smt_options{statistics_option, validate_models_option};

constexpr std::array modes{
    ModeDescription{Mode::SAT, "sat", "Solve a formula in the DIMACS CNF format", sat_options, solve_sat},
    ModeDescription{Mode::SMT, "smt", "Run a script in the SMT-LIB format", smt_options, solve_smt},
};

// Not an Option, because it replaces solving and needs no mode
constexpr std::string_view help_argument = "--help";

/// Parses the arguments after the mode. The value of an option is the next argument.
/// Returns a description of the problem if the arguments are not valid.
std::expected<Arguments, std::string> parse_arguments(ModeDescription const & mode,
                                                      std::span<std::string_view const> const args) {
    Arguments result{.mode = mode.id};
    std::optional<std::string_view> input_file;
    for (auto arg = args.begin(); arg != args.end(); ++arg) {
        if (arg->starts_with('-')) {
            auto const option = std::ranges::find(mode.options, *arg, &Option::name);
            if (option == mode.options.end()) { return std::unexpected(std::format("Unknown option '{}'", *arg)); }
            if (auto const * const flag = std::get_if<Flag>(&option->target)) {
                result.**flag = true;
            } else {
                if (++arg == args.end() or arg->starts_with('-')) {
                    return std::unexpected(std::format("Missing file after option '{}'", option->name));
                }
                result.*std::get<File>(option->target) = *arg;
            }
            continue;
        }
        if (input_file) { return std::unexpected("Expected exactly one input file"); }
        input_file = *arg;
    }
    if (not input_file) { return std::unexpected("Missing input file"); }
    result.input_file = *input_file;
    return result;
}

struct Row {
    std::string name;
    std::string_view description;
};

std::string format_rows(std::vector<Row> const & rows) {
    auto const width = std::ranges::max(rows | std::views::transform([](Row const & row) { return row.name.size(); }));
    std::string text;
    for (Row const & row : rows) {
        text += std::format("  {:<{}}  {}\n", row.name, width, row.description);
    }
    return text;
}

std::string program_usage() {
    std::vector<Row> rows;
    for (ModeDescription const & mode : modes) {
        rows.emplace_back(std::string(mode.name), mode.description);
    }
    return std::format("Usage: samet <mode> [options] <file>\nModes:\n{}"
                       "Run 'samet <mode> {}' to see the options of a mode\n",
                       format_rows(rows), help_argument);
}

std::string mode_usage(ModeDescription const & mode) {
    std::vector<Row> rows{{std::string(help_argument), "Print this message and exit"}};
    for (Option const & option : mode.options) {
        rows.emplace_back(option.usage(), option.description);
    }
    return std::format("Usage: samet {} [options] <file>\nOptions:\n{}", mode.name, format_rows(rows));
}
} // namespace

std::expected<std::variant<Arguments, Help>, std::string> parse(std::span<std::string_view const> const args) {
    if (args.empty()) { return std::unexpected("Missing mode\n" + program_usage()); }
    if (args.front() == help_argument) { return Help{program_usage()}; }
    auto const mode = std::ranges::find(modes, args.front(), &ModeDescription::name);
    if (mode == modes.end()) {
        return std::unexpected(std::format("Unknown mode '{}'\n{}", args.front(), program_usage()));
    }
    auto const mode_args = args.subspan(1);
    if (std::ranges::contains(mode_args, help_argument)) { return Help{mode_usage(*mode)}; }
    return parse_arguments(*mode, mode_args).transform_error([&](std::string const & error) {
        return std::format("{}\n{}", error, mode_usage(*mode));
    });
}

int run(std::span<std::string_view const> const args, std::ostream & output, std::ostream & errors) {
    auto const request = parse(args);
    if (not request) {
        errors << request.error();
        return 1;
    }
    if (auto const * const help_request = std::get_if<Help>(&*request)) {
        output << help_request->text;
        return 0;
    }
    auto const & arguments = std::get<Arguments>(*request);
    std::ifstream input(arguments.input_file);
    if (not input.is_open()) {
        errors << std::format("Cannot open file '{}'\n", arguments.input_file);
        return 1;
    }
    auto const mode = std::ranges::find(modes, arguments.mode, &ModeDescription::id);
    VERIFY(mode != modes.end());
    auto const exit_code = mode->solve(arguments, input, output, errors);
    if (not exit_code) { errors << exit_code.error() << '\n'; }
    return exit_code.value_or(1);
}

} // namespace samet::cli
