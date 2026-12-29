#include <frontend/dimacs/Driver.hpp>

#include <frontend/dimacs/LratWriter.hpp>
#include <frontend/dimacs/Parser.hpp>
#include <smt/Statistics.hpp>
#include <utils/Macros.hpp>

#include <optional>
#include <ostream>
#include <vector>

namespace samet::frontend::dimacs {

namespace {
// The model may lack the last variables; they occur in no clause, so any value will do
void print_model(std::ostream & output, std::vector<sat::Literal> const & model, sat::index_t const variable_count) {
    output << 'v';
    for (sat::index_t i = 0; i < variable_count; ++i) {
        if (i > 0 and i % 10 == 0) { output << "\nv"; }
        bool const is_true = i < model.size() and not model[i].is_negated();
        output << (is_true ? " " : " -") << i + 1;
    }
    output << " 0\n";
}
} // namespace

std::expected<sat::Result, std::string> solve(std::istream & input, std::ostream & output, Options const & options) {
    auto const problem = parse(input);
    if (not problem) { return std::unexpected(problem.error()); }

    std::optional<LratWriter> proof;
    sat::ExternalSolver solver(options.solver_options);
    if (options.proof_output) {
        solver.connect_proof_listener(proof.emplace(*options.proof_output, problem->clauses.size()));
    }
    auto const result = solver.check(problem->clauses);
    VERIFY(result == sat::Result::SAT or result == sat::Result::UNSAT);
    if (options.proof_output and not options.proof_output->flush()) {
        return std::unexpected("I/O error while writing the proof");
    }
    if (result == sat::Result::SAT) {
        output << "s SATISFIABLE\n";
        print_model(output, solver.get_model().value(), problem->variable_count);
    } else {
        output << "s UNSATISFIABLE\n";
    }
    output.flush();
    if (options.statistics_output) {
        std::vector<samet::smt::Statistic> statistics;
        samet::smt::collect(statistics, "sat", solver.statistics());
        samet::smt::print_statistics(*options.statistics_output, statistics);
    }
    return result;
}

} // namespace samet::frontend::dimacs
