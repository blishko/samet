#ifndef SAMET_TOKENSTREAM_HPP
#define SAMET_TOKENSTREAM_HPP

#include <frontend/smt/Lexer.hpp>

#include <utility>

namespace samet::frontend::smt {

class TokenStream {
public:
    explicit TokenStream(Lexer lexer) : m_lexer(std::move(lexer)), m_current(m_lexer.next()) {}

    [[nodiscard]]
    Token const & peek() const { return m_current; }

    Token consume() { return std::exchange(m_current, m_lexer.next()); }

    bool consumeIf(TokenKind const kind) {
        if (m_current.kind != kind) { return false; }
        consume();
        return true;
    }
    Token expect(TokenKind const kind) {
        if (m_current.kind != kind) {
            // TODO: ParserError
            throw LexerError(m_current.location, "Unexpected token");
        }
        return consume();
    }
private:
    Lexer m_lexer;
    Token m_current;
};
}

#endif //SAMET_TOKENSTREAM_HPP
