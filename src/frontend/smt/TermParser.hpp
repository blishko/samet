#ifndef SAMET_TERMPARSER_HPP
#define SAMET_TERMPARSER_HPP

#include <frontend/smt/SemanticContext.hpp>
#include <frontend/smt/TokenStream.hpp>

#include <string>

namespace samet::frontend::smt {

struct OpInfo
{
    std::string name;
};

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

class TermParser {

public:
    explicit TermParser(TokenStream & token_stream, SemanticContext & ctx)
        : token_stream(token_stream), semantic_context(ctx) {}

    terms::term_t parse_term();
    terms::type_t parse_sort();
    std::vector<terms::type_t> parse_sort_list();
private:
    TokenStream & token_stream;
    SemanticContext & semantic_context;
};

} // namespace samet::frontend::smt

#endif //SAMET_TERMPARSER_HPP
