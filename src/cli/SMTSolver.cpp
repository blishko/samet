#include <cli/CommandLine.hpp>
#include <frontend/smt/Interpreter.hpp>

#include <expected>
#include <iostream>
#include <string>

using namespace samet;

int main(int argc, char * argv[]) {
    auto const solve = [](cli::Options const & options, std::istream & input) -> std::expected<int, std::string> {
        if (options.proof_file) { return std::unexpected("The option '--proof' is only for samet-sat"); }
        auto const statistics_output = options.print_statistics ? &std::cerr : nullptr;
        frontend::smt::Interpreter interpreter(statistics_output, {.validate_model = options.validate_models});
        interpreter.interpret(input, std::cout);
        return 0;
    };
    return cli::run("samet", argc, argv, solve);
}
