#ifndef SAMET_LEXER_HPP
#define SAMET_LEXER_HPP

#include <cstdint>
#include <istream>
#include <string>

namespace samet::frontend::smt {

enum class TokenKind
{
    End,

    LParen,
    RParen,

    Symbol,
    Keyword,

    Integer,
    Decimal,
    Binary,
    Hexadecimal,

    String
};

struct SourceLocation
{
    std::uint32_t line = 1;
    std::uint32_t column = 1;
};

struct Token
{
    TokenKind kind = TokenKind::End;

    // TODO: Can be string_view?
    std::string text;

    SourceLocation location;
};

class LexerError : public std::runtime_error
{
public:
    LexerError(SourceLocation loc, std::string const & message);

    [[nodiscard]]
    SourceLocation location() const
    {
        return m_location;
    }

private:
    SourceLocation m_location;
};

class Lexer
{
public:
    explicit Lexer(std::istream & input);

    Token next();

private:
    using traits_type = std::istream::traits_type;
    using int_type = std::istream::int_type;

    std::istream & m_input;
    int_type m_current = std::char_traits<char>::eof();
    SourceLocation m_location;

    void advance();

    void skip_whitespace_and_comments();

    [[nodiscard]]
    bool eof() const;

    [[nodiscard]]
    char current() const;

    [[nodiscard]]
    static bool is_whitespace(char c);

    [[nodiscard]]
    static bool is_digit(char c);

    [[nodiscard]]
    static bool is_symbol_start(char c);

    [[nodiscard]]
    static bool is_symbol_continuation(char c);

    static Token make_token(TokenKind kind, std::string text, SourceLocation loc);
    Token read_symbol_or_keyword();
    Token read_number();
    Token read_string();
    Token read_quoted_symbol();
};

} // namespace samet::frontend::smt

#endif //SAMET_LEXER_HPP
