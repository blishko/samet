#ifndef SAMET_DIMACS_PARSER_HPP
#define SAMET_DIMACS_PARSER_HPP

#include <sat/Types.hpp>

#include <expected>
#include <iosfwd>
#include <string>
#include <vector>

namespace samet::frontend::dimacs {

struct Problem {
    sat::index_t variable_count; // As declared in the header; some variables may occur in no clause
    std::vector<sat::Clause> clauses;

    bool operator==(Problem const &) const = default;
};

/// Parses a problem in the DIMACS CNF format. The DIMACS variable n becomes the variable with index n - 1.
/// Returns a description of the problem if the input is not valid.
[[nodiscard]] std::expected<Problem, std::string> parse(std::istream & input);

} // namespace samet::frontend::dimacs

#endif // SAMET_DIMACS_PARSER_HPP
