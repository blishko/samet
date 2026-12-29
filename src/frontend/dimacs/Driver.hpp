#ifndef SAMET_DIMACS_DRIVER_HPP
#define SAMET_DIMACS_DRIVER_HPP

#include <sat/Solver.hpp>

#include <expected>
#include <iosfwd>
#include <string>

namespace samet::frontend::dimacs {

/// Solves a problem in the DIMACS CNF format and prints the answer in the format of the SAT competitions.
/// A model has a value for every declared variable. If `statistics_output` is not null, statistics are printed to it.
/// Returns SAT or UNSAT, or a description of the problem if the input is not valid.
[[nodiscard]] std::expected<sat::Result, std::string> solve(std::istream & input, std::ostream & output,
                                                            std::ostream * statistics_output = nullptr,
                                                            sat::SolverOptions solver_options = {});

/// Solves the problem in the file and prints the answer to the standard output
[[nodiscard]] std::expected<sat::Result, std::string> solve_file(std::string const & file_name,
                                                                 std::ostream * statistics_output = nullptr,
                                                                 sat::SolverOptions solver_options = {});

} // namespace samet::frontend::dimacs

#endif // SAMET_DIMACS_DRIVER_HPP
