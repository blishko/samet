#include "CommandLine.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <iostream>
#include <ranges>
#include <vector>

namespace samet::cli {

namespace {
struct Flag {
    std::string_view name;
    std::string_view description;
    bool Options::* target;
};

// To add a flag, add a field to Options and a row here
constexpr std::array flags{
    Flag{"--help", "Print this message and exit", &Options::show_help},
    Flag{"--stats", "Print statistics to stderr after each answer", &Options::print_statistics},
    Flag{"--validate-models", "Check that the model satisfies the input before answering", &Options::validate_models},
};
} // namespace

std::expected<Options, std::string> parse_command_line(std::span<std::string_view const> const args) {
    Options options;
    for (std::string_view const arg : args) {
        if (arg.starts_with('-')) {
            auto const it = std::ranges::find(flags, arg, &Flag::name);
            if (it == flags.end()) { return std::unexpected(std::format("Unknown option '{}'", arg)); }
            options.*(it->target) = true;
            continue;
        }
        if (options.input_file) { return std::unexpected("Expected exactly one input file"); }
        options.input_file = arg;
    }
    if (not options.input_file and not options.show_help) { return std::unexpected("Missing input file"); }
    return options;
}

std::string usage(std::string_view const program) {
    auto const name_width = std::ranges::max(flags | std::views::transform([](Flag const & flag) {
        return flag.name.size();
    }));
    std::string text = std::format("Usage: {} [options] <file>\nOptions:\n", program);
    for (Flag const & flag : flags) {
        text += std::format("  {:<{}}  {}\n", flag.name, name_width, flag.description);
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
