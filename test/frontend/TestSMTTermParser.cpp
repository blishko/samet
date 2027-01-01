#include <TestFramework.hpp>

#include <frontend/smt/TermParser.hpp>

#include <algorithm>
#include <string>
#include <sstream>
#include <vector>

using namespace samet::frontend::smt;
using namespace samet::terms;

namespace {
ParsedTerm parse(SemanticContext & semantic_context, std::string const & text) {
    std::istringstream input{text};
    TokenStream token_stream(Lexer{input});
    return TermParser(token_stream, semantic_context).parse_term();
}
} // namespace

TEST(Frontend_SMT_SimpleLet) {
    TermManager tm;
    SemanticContext semantic_context(tm);
    semantic_context.declare_uninterpreted_function("x", {}, type_t::real_type());
    auto const term = parse(semantic_context, "(let ((y x)) (not (= x y)))");
    ASSERT_EQ(term.normal_form, tm.get_false_term());
}

TEST(Frontend_SMT_OriginalTerms) {
    TermManager tm;
    SemanticContext semantic_context(tm);
    semantic_context.record_original_terms(true);
    semantic_context.declare_uninterpreted_function("x", {}, type_t::real_type());
    semantic_context.declare_uninterpreted_function("y", {}, type_t::real_type());
    term_t const x = parse(semantic_context, "x").original.value();
    term_t const y = parse(semantic_context, "y").original.value();
    term_t const less = parse(semantic_context, "(< x y)").original.value();
    term_t const negation = parse(semantic_context, "(not (< x y))").original.value();
    auto const & operators = semantic_context.get_original_terms()->operator_symbols();
    EXPECT_EQ(tm.get_fnc_symbol(less), operators.at("<"));
    EXPECT_TRUE(std::ranges::equal(tm.get_args(less), std::vector{x, y}));
    EXPECT_EQ(tm.get_fnc_symbol(negation), operators.at("not"));
    EXPECT_TRUE(std::ranges::equal(tm.get_args(negation), std::vector{less}));
}

TEST(Frontend_SMT_OriginalTerms_Unchanged) {
    TermManager tm;
    SemanticContext semantic_context(tm);
    semantic_context.record_original_terms(true);
    semantic_context.declare_uninterpreted_function("a", {}, type_t::bool_type());
    semantic_context.declare_uninterpreted_function("b", {}, type_t::bool_type());
    auto const is_unchanged = [&](std::string const & text) {
        auto const term = parse(semantic_context, text);
        return term.original.value() == term.normal_form;
    };
    // TermManager can choose the order of the arguments
    EXPECT_NEQ(is_unchanged("(or a (not b))"), is_unchanged("(or (not b) a)"));
    EXPECT_FALSE(is_unchanged("(or a (not (not b)))") or is_unchanged("(or (not (not b)) a)"));
    EXPECT_FALSE(is_unchanged("(or a b a)") or is_unchanged("(or b a b)"));
    EXPECT_FALSE(is_unchanged("(and a b)") or is_unchanged("(and b a)"));
}
