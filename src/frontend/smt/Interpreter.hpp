#ifndef SAMET_INTERPRETER_HPP
#define SAMET_INTERPRETER_HPP

#include <expected>
#include <iosfwd>
#include <string>

namespace samet::frontend::smt {
class Interpreter {
public:
    /// If `statistics_output` is not null, statistics are printed to it after each check-sat.
    /// They cover only that check-sat; they do not accumulate over the whole script.
    explicit Interpreter(std::ostream * statistics_output = nullptr) : statistics_output(statistics_output) {}

    /// Returns a description of the problem if the file cannot be opened
    [[nodiscard]] std::expected<void, std::string> interpret_file(std::string const & file_name);
    void interpret(std::istream & input, std::ostream & output);
private:
    std::ostream * statistics_output;
};
}

#endif //SAMET_INTERPRETER_HPP
