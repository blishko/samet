#ifndef SAMET_INTERPRETER_HPP
#define SAMET_INTERPRETER_HPP

#include <smt/cdcl/CDCL.hpp>

#include <iosfwd>

namespace samet::frontend::smt {
class Interpreter {
public:
    /// If `statistics_output` is not null, statistics are printed to it after each check-sat.
    /// They cover only that check-sat; they do not accumulate over the whole script.
    explicit Interpreter(std::ostream * statistics_output = nullptr,
                         samet::smt::cdcl::SolverOptions const solver_options = {})
        : statistics_output(statistics_output), solver_options(solver_options) {}

    void interpret(std::istream & input, std::ostream & output);
private:
    std::ostream * statistics_output;
    samet::smt::cdcl::SolverOptions solver_options;
};
}

#endif //SAMET_INTERPRETER_HPP
