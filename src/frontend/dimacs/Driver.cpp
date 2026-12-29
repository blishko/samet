#include <frontend/dimacs/Driver.hpp>

#include <frontend/dimacs/Parser.hpp>
#include <smt/Statistics.hpp>
#include <utils/Macros.hpp>

#include <cstddef>
#include <format>
#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>

namespace samet::frontend::dimacs {

namespace {
// The model may lack the last variables; they occur in no clause, so any value will do
void print_model(std::ostream & output, std::vector<sat::Literal> const & model, sat::index_t const variable_count) {
    constexpr std::size_t max_line_length = 78;
    std::string line = "v";
    auto const append = [&](std::string_view const word) {
        if (line.size() + 1 + word.size() > max_line_length) {
            output << line << '\n';
            line = "v";
        }
        line += ' ';
        line += word;
    };
    for (sat::index_t i = 0; i < variable_count; ++i) {
        bool const is_true = i < model.size() and not model[i].is_negated();
        append(std::format("{}{}", is_true ? "" : "-", i + 1));
    }
    append("0");
    output << line << '\n';
}
} // namespace

std::expected<sat::Result, std::string> solve(std::istream & input, std::ostream & output,
                                              std::ostream * const statistics_output,
                                              sat::SolverOptions const solver_options) {
    auto const problem = parse(input);
    if (not problem) { return std::unexpected(problem.error()); }

    sat::ExternalSolver solver(solver_options);
    auto const result = solver.check(problem->clauses);
    VERIFY(result == sat::Result::SAT or result == sat::Result::UNSAT);
    if (result == sat::Result::SAT) {
        output << "s SATISFIABLE\n";
        print_model(output, solver.get_model().value(), problem->variable_count);
    } else {
        output << "s UNSATISFIABLE\n";
    }
    output.flush();
    if (statistics_output) {
        std::vector<samet::smt::Statistic> statistics;
        samet::smt::collect(statistics, "sat", solver.statistics());
        samet::smt::print_statistics(*statistics_output, statistics);
    }
    return result;
}

std::expected<sat::Result, std::string> solve_file(std::string const & file_name,
                                                   std::ostream * const statistics_output,
                                                   sat::SolverOptions const solver_options) {
    std::ifstream file_stream(file_name);
    if (not file_stream.is_open()) { return std::unexpected(std::format("Cannot open file '{}'", file_name)); }
    return solve(file_stream, std::cout, statistics_output, solver_options);
}

} // namespace samet::frontend::dimacs
