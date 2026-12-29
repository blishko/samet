#include <frontend/dimacs/Parser.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <istream>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace samet::frontend::dimacs {

namespace {
// Small enough that every variable fits into a sat::Literal
using number_t = std::int32_t;

struct Header {
    number_t variable_count;
    number_t clause_count;
};

/// Removes the first word from the text and returns it; the word is empty if there is none
std::string_view take_word(std::string_view & text) {
    constexpr std::string_view whitespace = " \t\r\v\f";
    text.remove_prefix(std::min(text.find_first_not_of(whitespace), text.size()));
    auto const word = text.substr(0, text.find_first_of(whitespace));
    text.remove_prefix(word.size());
    return word;
}

std::optional<number_t> parse_number(std::string_view const word) {
    number_t number = 0;
    auto const end = word.data() + word.size();
    auto const [parsed_end, error] = std::from_chars(word.data(), end, number);
    if (error != std::errc{} or parsed_end != end) { return std::nullopt; }
    return number;
}

std::optional<Header> parse_header(std::string_view line) {
    if (take_word(line) != "p" or take_word(line) != "cnf") { return std::nullopt; }
    auto const variable_count = parse_number(take_word(line));
    auto const clause_count = parse_number(take_word(line));
    if (not variable_count or *variable_count < 0) { return std::nullopt; }
    if (not clause_count or *clause_count < 0) { return std::nullopt; }
    if (not take_word(line).empty()) { return std::nullopt; }
    return Header{.variable_count = *variable_count, .clause_count = *clause_count};
}

sat::Literal to_literal(number_t const number) {
    sat::Variable const variable{static_cast<sat::index_t>(std::abs(number)) - 1};
    return {variable, number > 0 ? sat::Sign::POSITIVE : sat::Sign::NEGATIVE};
}
} // namespace

std::expected<Problem, std::string> parse(std::istream & input) {
    std::optional<Header> header;
    std::vector<sat::Clause> clauses;
    std::vector<sat::Literal> literals; // Of the clause that has not ended yet
    std::string line;
    std::size_t line_number = 0;
    auto const error = [&](std::string_view const message) {
        return std::unexpected(std::format("Line {}: {}", line_number, message));
    };

    while (std::getline(input, line)) {
        ++line_number;
        std::string_view rest = line;
        auto word = take_word(rest);
        if (word.empty() or word.starts_with('c')) { continue; }
        if (word.starts_with('%')) { break; } // Some SATLIB files end with the lines "%" and "0"
        if (not header) {
            header = parse_header(line);
            if (not header) { return error("Expected the header 'p cnf <variables> <clauses>'"); }
            continue;
        }
        for (; not word.empty(); word = take_word(rest)) {
            auto const max = header->variable_count;
            auto const number = parse_number(word);
            if (not number or *number < -max or *number > max) {
                return error(std::format("Expected an integer from {} to {}, found '{}'", -max, max, word));
            }
            if (*number == 0) {
                clauses.emplace_back(std::exchange(literals, {}));
            } else {
                literals.push_back(to_literal(*number));
            }
        }
    }
    if (input.bad()) { return std::unexpected("I/O error while reading input"); }
    if (not header) { return error("Missing header 'p cnf <variables> <clauses>'"); }
    if (not literals.empty()) { return error("The last clause does not end with 0"); }
    if (std::cmp_not_equal(clauses.size(), header->clause_count)) {
        return error(std::format("Expected {} clauses, found {}", header->clause_count, clauses.size()));
    }
    return Problem{.variable_count = static_cast<sat::index_t>(header->variable_count), .clauses = std::move(clauses)};
}

} // namespace samet::frontend::dimacs
