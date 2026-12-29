#include <cli/CommandLine.hpp>
#include <frontend/smt/Interpreter.hpp>

#include <iostream>

using namespace samet;

int main(int argc, char * argv[]) {
    return cli::run("samet", argc, argv, [](cli::Options const & options, std::istream & input) {
        auto const statistics_output = options.print_statistics ? &std::cerr : nullptr;
        frontend::smt::Interpreter interpreter(statistics_output, {.validate_model = options.validate_models});
        interpreter.interpret(input, std::cout);
        return 0;
    });
}
