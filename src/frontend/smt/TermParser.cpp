#include <frontend/smt/TermParser.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace samet::frontend::smt {

using namespace terms;

namespace {

struct LetBinding {
    std::string name;
    std::optional<ParsedTerm> value;
};

struct Stack {
    struct ApplicationFrame {
        Token op;
        std::vector<ParsedTerm> arguments;
    };

    struct LetFrame {
        enum struct State {
            ParsingBindingList,
            ParsingBody
        };

        State state;
        std::vector<LetBinding> bindings;
    };

    using Frame = std::variant<ApplicationFrame, LetFrame>;

    [[nodiscard]] bool is_empty() const { return frames.empty(); }
    Frame & last() { return frames.back(); }
    void pop() { frames.pop_back(); }

    std::vector<Frame> frames;
};

} // namespace

ParsedTerm TermParser::parse_term() {
    struct Context {
        explicit Context(TokenStream & token_stream, SemanticContext & semantic_context)
            : token_stream(token_stream), semantic_context(semantic_context) {}
        [[nodiscard]]
        bool has_reduction() const { return reduction.has_value(); }
        [[nodiscard]]
        ParsedTerm consume_reduction() { return std::exchange(reduction, std::nullopt).value(); }
        [[nodiscard]]
        bool has_unfinished_frame() const { return not ctx_stack.is_empty(); }

        void reduce() {
            VERIFY(has_reduction());
            if (auto const app_frame = std::get_if<Stack::ApplicationFrame>(&ctx_stack.last())) {
                app_frame->arguments.push_back(consume_reduction());
                return;
            }
            VERIFY(std::holds_alternative<Stack::LetFrame>(ctx_stack.last()));
            auto & let_frame = std::get<Stack::LetFrame>(ctx_stack.last());
            switch (let_frame.state) {
                case Stack::LetFrame::State::ParsingBindingList: {
                    VERIFY(not let_frame.bindings.empty());
                    VERIFY(not let_frame.bindings.back().value);
                    let_frame.bindings.back().value = consume_reduction();
                    token_stream.expect(TokenKind::RParen);
                    check_for_next_let_binding();
                    return;
                }
                case Stack::LetFrame::State::ParsingBody: {
                    // end the let frame, the parsed body is the returned term from this frame, so keep reduction
                    token_stream.expect(TokenKind::RParen);
                    ctx_stack.pop();
                    semantic_context.pop_let_bindings();
                    return;
                }
            }
        }

        void new_frame() {
            token_stream.expect(TokenKind::LParen);
            Token op = token_stream.expect(TokenKind::Symbol);
            if (op.text == "let") {
                ctx_stack.frames.push_back(Stack::LetFrame{.state = Stack::LetFrame::State::ParsingBindingList});
                // open binding list
                token_stream.expect(TokenKind::LParen);
                check_for_next_let_binding();
                return;
            }
            ctx_stack.frames.push_back(Stack::ApplicationFrame{.op = std::move(op)});
        }
        void reduce_application() {
            VERIFY(not has_reduction());
            auto const * const application =
                ctx_stack.is_empty() ? nullptr : std::get_if<Stack::ApplicationFrame>(&ctx_stack.last());
            if (not application or application->arguments.empty()) {
                throw ParserError(token_stream.peek().location, "Expected a term");
            }
            auto current_frame = std::move(ctx_stack.last());
            ctx_stack.pop();
            auto & app_frame = std::get<Stack::ApplicationFrame>(current_frame);
            token_stream.expect(TokenKind::RParen);
            reduction = semantic_context.resolve_term(app_frame.op, app_frame.arguments);
        }

        void reduce_symbol() {
            Token const symbol = token_stream.expect(TokenKind::Symbol);
            reduction = semantic_context.get_term_for_symbol(symbol);
        }
        void reduce_literal(TokenKind const literal_kind) {
            Token const literal = token_stream.expect(literal_kind);
            switch (literal_kind) {
                case TokenKind::Integer:
                    reduction = semantic_context.mk_numeral(literal.text);
                    break;
                case TokenKind::Decimal:
                    reduction = semantic_context.mk_decimal(literal.text);
                    break;
                case TokenKind::Binary:
                case TokenKind::Hexadecimal:
                    TODO;
                default:
                    SHOULD_BE_UNREACHABLE;
            }

        }
    private:
        void check_for_next_let_binding() {
            if (token_stream.expect_either_or(TokenKind::LParen, TokenKind::RParen)) {
                // another binding
                Token binding_name = token_stream.expect(TokenKind::Symbol);
                auto & let_frame = std::get<Stack::LetFrame>(ctx_stack.last());
                if (std::ranges::contains(let_frame.bindings, binding_name.text, &LetBinding::name)) {
                    throw ParserError(binding_name.location,
                                      std::format("Symbol {} is already bound", binding_name.text));
                }
                let_frame.bindings.push_back(LetBinding{.name = std::move(binding_name.text), .value = std::nullopt});
            } else {
                // no more binding, closing the binding list
                auto & let_frame = std::get<Stack::LetFrame>(ctx_stack.last());
                let_frame.state = Stack::LetFrame::State::ParsingBody;
                semantic_context.push_let_bindings(
                    let_frame.bindings,
                    [](LetBinding const & binding) { return binding.name; },
                    [](LetBinding const & binding) { VERIFY(binding.value.has_value()); return *binding.value; });
            }
        }

        Stack ctx_stack;
        std::optional<ParsedTerm> reduction{};
        TokenStream & token_stream;
        SemanticContext & semantic_context;
    };

    Context context(token_stream, semantic_context);
    while (true) {
        if (context.has_reduction()) {
            if (context.has_unfinished_frame()) {
                context.reduce();
                continue;
            }
            return context.consume_reduction();
        }
        Token const & token = token_stream.peek();
        switch (token.kind) {
            case TokenKind::LParen:
                context.new_frame();
                break;

            case TokenKind::RParen:
                context.reduce_application();
                break;

            case TokenKind::Symbol:
                context.reduce_symbol();
                break;

            case TokenKind::Integer:
            case TokenKind::Decimal:
            case TokenKind::Binary:
            case TokenKind::Hexadecimal:
                context.reduce_literal(token.kind);
                break;

            default:
                throw ParserError(token.location, "Unexpected token in term");
        }
    }
}

terms::type_t TermParser::parse_sort() {
    return semantic_context.get_type_for_symbol(token_stream.expect(TokenKind::Symbol));
}

std::vector<terms::type_t> TermParser::parse_sort_list() {
    std::vector<terms::type_t> sorts;
    token_stream.expect(TokenKind::LParen);
    while (token_stream.peek().kind != TokenKind::RParen) { sorts.push_back(parse_sort()); }
    token_stream.consume();
    return sorts;
}
} // namespace samet::frontend::smt