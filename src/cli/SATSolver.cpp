#include <cli/CommandLine.hpp>
#include <frontend/dimacs/Driver.hpp>

#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

using namespace samet;

int main(int argc, char * argv[]) {
    auto const solve = [](cli::Options const & options, std::istream & input) -> std::expected<int, std::string> {
        std::ofstream proof;
        if (options.proof_file) {
            std::error_code error; // Ignored, because the proof file need not exist yet
            if (std::filesystem::equivalent(*options.proof_file, *options.input_file, error)) {
                return std::unexpected("The proof would overwrite the input file");
            }
            proof.open(*options.proof_file);
            if (not proof.is_open()) {
                return std::unexpected(std::format("Cannot open file '{}'", *options.proof_file));
            }
        }
        return frontend::dimacs::solve(input, std::cout,
                                       {.statistics_output = options.print_statistics ? &std::cerr : nullptr,
                                        .proof_output = options.proof_file ? &proof : nullptr,
                                        .solver_options = {.validate_model = options.validate_models}})
            .transform([](sat::Result const result) {
                return result == sat::Result::SAT ? 10 : 20; // The exit codes of the SAT competitions
            });
    };
    return cli::run("samet-sat", argc, argv, solve);
}
