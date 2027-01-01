#ifndef SAMET_COMMANDLINE_HPP
#define SAMET_COMMANDLINE_HPP

#include <expected>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace samet::cli {

enum class Mode { SAT, SMT };

/// A request to solve an input file
struct Arguments {
    Mode mode;
    std::string input_file;
    std::optional<std::string> proof_file;
    bool print_statistics = false;
    bool validate_models = false;
};

/// A request to print a help text
struct Help {
    std::string text;
};

/// Returns what the arguments, without the program name, ask for, or an error message with the usage.
/// The first argument selects the mode, the others are the input file and the options of the mode, in any order.
[[nodiscard]] std::expected<std::variant<Arguments, Help>, std::string> parse(std::span<std::string_view const> args);

/// Runs samet with the given arguments, without the program name, and returns the exit code
int run(std::span<std::string_view const> args, std::ostream & output, std::ostream & errors);

} // namespace samet::cli

#endif // SAMET_COMMANDLINE_HPP
