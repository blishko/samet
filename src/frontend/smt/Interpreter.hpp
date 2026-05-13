#ifndef SAMET_INTERPRETER_HPP
#define SAMET_INTERPRETER_HPP

#include <iosfwd>
#include <string>

namespace samet::frontend::smt {
class Interpreter {
public:
    void interpret_file(std::string const & file_name);
    void interpret(std::istream & input, std::ostream & output);
};
}

#endif //SAMET_INTERPRETER_HPP
