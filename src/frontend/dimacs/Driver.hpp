#ifndef SAMET_DIMACS_DRIVER_HPP
#define SAMET_DIMACS_DRIVER_HPP

#include <sat/Solver.hpp>

#include <expected>
#include <iosfwd>
#include <string>

namespace samet::frontend::dimacs {

struct Options {
    std::ostream * statistics_output = nullptr; // If not null, statistics are printed to it
    sat::SolverOptions solver_options = {};
};

/// Solves a problem in the DIMACS CNF format and prints the answer in the format of the SAT competitions.
/// A model has a value for every declared variable.
/// Returns SAT or UNSAT, or a description of the problem if the input is not valid.
[[nodiscard]] std::expected<sat::Result, std::string> solve(std::istream & input, std::ostream & output,
                                                            Options const & options = {});

} // namespace samet::frontend::dimacs

#endif // SAMET_DIMACS_DRIVER_HPP
