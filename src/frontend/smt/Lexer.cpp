#include <frontend/smt/Lexer.hpp>

#include <utils/Macros.hpp>

#include <cctype>
#include <cstring>

namespace samet::frontend::smt {

LexerError::LexerError(SourceLocation const loc, std::string const & message)
    : std::runtime_error(message), m_location(loc) {}

Lexer::Lexer(std::istream & input) : m_input(input) {
    m_current = m_input.get();
    if (m_input.bad()) { throw LexerError(m_location, "I/O error while reading input"); }
}

void Lexer::advance() {
    if (eof()) { return; }
    if (m_current == '\n') {
        ++m_location.line;
        m_location.column = 1;
    } else {
        ++m_location.column;
    }
    m_current = m_input.get();
    if (m_input.bad()) { throw LexerError(m_location, "I/O error while reading input"); }
}

bool Lexer::eof() const {
    return traits_type::eq_int_type(m_current, traits_type::eof());
}

char Lexer::current() const {
    VERIFY(not eof());
    return traits_type::to_char_type(m_current);
}

void Lexer::skip_whitespace_and_comments() {
    while (not eof()) {
        if (is_whitespace(current())) {
            advance();
            continue;
        }
        if (current() == ';') {
            while (not eof() and current() != '\n') { advance(); }
            continue;
        }
        break;
    }
}

bool Lexer::is_whitespace(char const c) {
    return std::isspace(static_cast<unsigned char>(c));
}

bool Lexer::is_digit(char const c) {
    return std::isdigit(static_cast<unsigned char>(c));
}

bool Lexer::is_symbol_start(char const c) {
    return std::isalpha(static_cast<unsigned char>(c))
        or std::strchr("~!@$%^&*+=<>.?/_-", c);
}

bool Lexer::is_symbol_continuation(char const c) {
    return is_symbol_start(c) or is_digit(c);
}

Token Lexer::next() {
    skip_whitespace_and_comments();
    SourceLocation const loc = m_location;

    if (eof()) { return make_token(TokenKind::End, "", loc); }
    switch (current()) {
        case '(':
            advance();
            return make_token(TokenKind::LParen, "(", loc);
        case ')':
            advance();
            return make_token(TokenKind::RParen, ")", loc);
        case '"':
            return read_string();
        case '|':
            return read_quoted_symbol();
        case ':':
            return read_symbol_or_keyword();
        default:
            break;
    }
    if (is_digit(current())) { return read_number(); }
    if (is_symbol_start(current())) { return read_symbol_or_keyword(); }
    throw LexerError(loc, "Unexpected character");
}

Token Lexer::read_number() {
    SourceLocation const loc = m_location;
    std::string text;
    while (not eof() and is_digit(current())) {
        text.push_back(current());
        advance();
    }

    if (not eof() and current() == '.') {
        text.push_back('.');
        advance();

        if (eof() or not is_digit(current())) { throw LexerError(loc, "Expected digit after '.'"); }

        do {
            text.push_back(current());
            advance();
        } while (not eof() and is_digit(current()));
        return make_token(TokenKind::Decimal, std::move(text), loc);
    }
    return make_token(TokenKind::Integer, std::move(text), loc);
}

Token Lexer::read_quoted_symbol() {
    SourceLocation const loc = m_location;
    std::string text;
    advance();
    while (not eof() and current() != '|') {
        text.push_back(current());
        advance();
    }
    if (eof()) {
        throw LexerError(loc, "Unterminated quoted symbol");
    }
    advance();
    return make_token(TokenKind::Symbol, std::move(text), loc);
}

Token Lexer::read_symbol_or_keyword() {
    auto const loc = m_location;
    bool const keyword = current() == ':';
    std::string text;
    if (keyword) {
        text.push_back(current());
        advance();
    }
    while (not eof() and is_symbol_continuation(current())) {
        text.push_back(current());
        advance();
    }

    return make_token(
        keyword ? TokenKind::Keyword : TokenKind::Symbol,
        std::move(text),
        loc);
}

Token Lexer::read_string() {
    auto const loc = m_location;
    std::string text;
    advance();
    while (not eof()) {
        if (current() == '"') {
            advance();
            if (not eof() and current() == '"') {
                text.push_back('"');
                advance();
                continue;
            }
            return make_token(TokenKind::String, std::move(text), loc);
        }
        text.push_back(current());
        advance();
    }
    throw LexerError(loc, "Unterminated string");
}

Token Lexer::make_token(TokenKind const kind, std::string text, SourceLocation const loc) {
   return {.kind = kind, .text = std::move(text), .location = loc};
}

} // namespace samet::frontend::smt