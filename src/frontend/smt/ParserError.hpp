#ifndef SAMET_PARSERERROR_HPP
#define SAMET_PARSERERROR_HPP

#include <frontend/smt/Lexer.hpp>

#include <stdexcept>
#include <string>

namespace samet::frontend::smt {

class ParserError : public std::runtime_error
{
public:
    ParserError(SourceLocation loc, std::string const & message) : std::runtime_error(message), m_location(loc) {}

    [[nodiscard]]
    SourceLocation location() const
    {
        return m_location;
    }

private:
    SourceLocation m_location;
};

} // namespace samet::frontend::smt

#endif //SAMET_PARSERERROR_HPP
