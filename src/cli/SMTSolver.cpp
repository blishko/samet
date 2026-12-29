#include <cli/CommandLine.hpp>
#include <frontend/smt/Interpreter.hpp>

#include <algorithm>
#include <iostream>
#include <string_view>
#include <vector>

using namespace samet;

int main( int argc, char * argv[] ) {
    std::vector<std::string_view> const args(argv + std::min(argc, 1), argv + argc); // Skip the program name
    auto const options = cli::parse_command_line(args);
    if (not options) {
        std::cerr << options.error() << '\n' << cli::usage("samet");
        return 1;
    }
    if (options->show_help) {
        std::cout << cli::usage("samet");
        return 0;
    }

    auto const statistics_output = options->print_statistics ? &std::cerr : nullptr;
    frontend::smt::Interpreter interpreter(statistics_output, {.validate_model = options->validate_models});
    auto const result = interpreter.interpret_file(options->input_file.value());
    if (not result) {
        std::cerr << result.error() << '\n';
        return 1;
    }
    return 0;
}
