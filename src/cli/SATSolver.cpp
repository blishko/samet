#include <cli/CommandLine.hpp>
#include <frontend/dimacs/Driver.hpp>

#include <iostream>

using namespace samet;

int main(int argc, char * argv[]) {
    return cli::run("samet-sat", argc, argv, [](cli::Options const & options, std::istream & input) {
        return frontend::dimacs::solve(input, std::cout,
                                       {.statistics_output = options.print_statistics ? &std::cerr : nullptr,
                                        .solver_options = {.validate_model = options.validate_models}})
            .transform([](sat::Result const result) {
                return result == sat::Result::SAT ? 10 : 20; // The exit codes of the SAT competitions
            });
    });
}
