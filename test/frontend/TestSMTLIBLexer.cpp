#include <TestFramework.hpp>

#include <frontend/smt/Lexer.hpp>

#include <string>
#include <sstream>

using namespace samet::frontend::smt;

TEST(Frontend_SMT_Lexer_OneCommand) {
    std::istringstream script{R"(
    (set-logic QF_LRA)
    )"
    };
    Lexer lexer(script);
    Token first = lexer.next();
    ASSERT_EQ(first.kind, TokenKind::LParen);

    Token second = lexer.next();
    ASSERT_EQ(second.kind, TokenKind::Symbol);
    EXPECT_EQ(second.text, "set-logic");

    Token third = lexer.next();
    ASSERT_EQ(third.kind, TokenKind::Symbol);
    EXPECT_EQ(third.text, "QF_LRA");

    Token forth = lexer.next();
    ASSERT_EQ(forth.kind, TokenKind::RParen);

    Token fifth = lexer.next();
    ASSERT_EQ(fifth.kind, TokenKind::End);
}

TEST(Frontend_SMT_Lexer_RejectMalformDecimal) {
    std::istringstream decimal{"123."};
    Lexer lexer(decimal);
    try {
        Token first = lexer.next();
        ASSERT_TRUE(false);
    } catch (LexerError const &) {
        // Error was expected
    }
}

TEST(Frontend_SMT_Lexer_TrailingNewLine) {
    std::istringstream decimal{"(exit)\n"};
    Lexer lexer(decimal);
    ASSERT_EQ(lexer.next().kind, TokenKind::LParen);
    ASSERT_EQ(lexer.next().kind, TokenKind::Symbol);
    ASSERT_EQ(lexer.next().kind, TokenKind::RParen);

    Token const last = lexer.next();
    ASSERT_EQ(last.kind, TokenKind::End);
}