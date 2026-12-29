#ifndef SAMET_COMMANDLINE_HPP
#define SAMET_COMMANDLINE_HPP

#include <expected>
#include <functional>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace samet::cli {

struct Options {
    std::optional<std::string> input_file; // Absent only if help is requested
    std::optional<std::string> proof_file;
    bool print_statistics = false;
    bool validate_models = false;
    bool show_help = false;
};

/// Parses the command-line arguments, without the program name.
/// Arguments starting with "-" are options; they may appear anywhere, before or after the input file.
/// The value of an option is the next argument.
/// Returns a description of the problem if the arguments are not valid.
[[nodiscard]] std::expected<Options, std::string> parse_command_line(std::span<std::string_view const> args);

/// Describes the command line of the program, including all options
[[nodiscard]] std::string usage(std::string_view program);

/// Solves the input and returns the exit code, or an error message
using Solve = std::function<std::expected<int, std::string>(Options const &, std::istream &)>;

/// The main function of a program: runs `solve` on the input file and returns the exit code; it is 1 after an error
int run(std::string_view program, int argc, char * argv[], Solve const & solve);

} // namespace samet::cli

#endif // SAMET_COMMANDLINE_HPP
