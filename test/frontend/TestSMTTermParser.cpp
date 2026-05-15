#include <TestFramework.hpp>

#include <frontend/smt/TermParser.hpp>

#include <string>
#include <sstream>

using namespace samet::frontend::smt;
using namespace samet::terms;

TEST(Frontend_SMT_SimpleLet) {
    TermManager tm;
    SemanticContext semantic_context(tm);
    semantic_context.declare_uninterpreted_function("x", {}, type_t::real_type());
    std::istringstream term{R"(
    (let ((y x)) (not (= x y)))
    )"};
    TokenStream token_stream(Lexer{term});
    TermParser term_parser(token_stream, semantic_context);
    term_t const parsed_term = term_parser.parse_term();
    ASSERT_EQ(parsed_term, tm.get_false_term());
}