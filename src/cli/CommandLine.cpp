#include "CommandLine.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iostream>
#include <ranges>
#include <variant>
#include <vector>

namespace samet::cli {

namespace {
using Flag = bool Options::*;
using File = std::optional<std::string> Options::*; // The option has a value, the name of the file

struct Option {
    std::string_view name;
    std::string_view description;
    std::variant<Flag, File> target;

    [[nodiscard]] std::string usage() const {
        return std::format("{}{}", name, std::holds_alternative<File>(target) ? " <file>" : "");
    }
};

// To add an option, add a field to Options and a row here
constexpr std::array option_table{
    Option{"--help", "Print this message and exit", &Options::show_help},
    Option{"--proof", "Write the proof to a file in the LRAT format (only samet-sat)", &Options::proof_file},
    Option{"--stats", "Print statistics to stderr after each answer", &Options::print_statistics},
    Option{"--validate-models", "Check that the model satisfies the input before answering", &Options::validate_models},
};
} // namespace

std::expected<Options, std::string> parse_command_line(std::span<std::string_view const> const args) {
    Options options;
    for (auto arg = args.begin(); arg != args.end(); ++arg) {
        if (arg->starts_with('-')) {
            auto const option = std::ranges::find(option_table, *arg, &Option::name);
            if (option == option_table.end()) { return std::unexpected(std::format("Unknown option '{}'", *arg)); }
            if (auto const * const flag = std::get_if<Flag>(&option->target)) {
                options.**flag = true;
            } else {
                if (++arg == args.end() or arg->starts_with('-')) {
                    return std::unexpected(std::format("Missing file after option '{}'", option->name));
                }
                options.*std::get<File>(option->target) = *arg;
            }
            continue;
        }
        if (options.input_file) { return std::unexpected("Expected exactly one input file"); }
        options.input_file = *arg;
    }
    if (not options.input_file and not options.show_help) { return std::unexpected("Missing input file"); }
    return options;
}

std::string usage(std::string_view const program) {
    auto const width = std::ranges::max(option_table | std::views::transform([](Option const & option) {
        return option.usage().size();
    }));
    std::string text = std::format("Usage: {} [options] <file>\nOptions:\n", program);
    for (Option const & option : option_table) {
        text += std::format("  {:<{}}  {}\n", option.usage(), width, option.description);
    }
    return text;
}

int run(std::string_view const program, int const argc, char * argv[], Solve const & solve) {
    std::vector<std::string_view> const args(argv + std::min(argc, 1), argv + argc); // Skip the program name
    auto const options = parse_command_line(args);
    if (not options) {
        std::cerr << options.error() << '\n' << usage(program);
        return 1;
    }
    if (options->show_help) {
        std::cout << usage(program);
        return 0;
    }
    std::ifstream input(*options->input_file);
    if (not input.is_open()) {
        std::cerr << std::format("Cannot open file '{}'\n", *options->input_file);
        return 1;
    }
    auto const exit_code = solve(*options, input);
    if (not exit_code) { std::cerr << exit_code.error() << '\n'; }
    return exit_code.value_or(1);
}

} // namespace samet::cli
