#include "CommandLine.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>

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

} // namespace samet::cli
