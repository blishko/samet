#ifndef SAMET_COMMANDLINE_HPP
#define SAMET_COMMANDLINE_HPP

#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace samet::cli {

struct Options {
    std::optional<std::string> input_file; // Absent only if help is requested
    bool print_statistics = false;
    bool validate_models = false;
    bool show_help = false;
};

/// Parses the command-line arguments, without the program name.
/// Arguments starting with "-" are options; they may appear anywhere, before or after the input file.
/// Returns a description of the problem if the arguments are not valid.
[[nodiscard]] std::expected<Options, std::string> parse_command_line(std::span<std::string_view const> args);

/// Describes the command line of the program, including all options
[[nodiscard]] std::string usage(std::string_view program);

} // namespace samet::cli

#endif // SAMET_COMMANDLINE_HPP
