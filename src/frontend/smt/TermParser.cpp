#include <frontend/smt/TermParser.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

namespace samet::frontend::smt {

using namespace terms;

namespace {

struct LetBinding {
    std::string name;
    std::optional<term_t> value;
};

struct Stack {

    struct Frame {
        enum struct Kind { Application, Let};
        Kind kind;
        OpInfo op_info;
        std::vector<term_t> arguments;
        std::vector<LetBinding> bindings;
    };

    [[nodiscard]] bool is_empty() const { return frames.empty(); }
    Frame & last() { return frames.back(); }
    void pop() { frames.pop_back(); }

    std::vector<Frame> frames;
};

} // namespace

term_t TermParser::parse_term() {
    struct Context {
        explicit Context(TokenStream & token_stream, SemanticContext & semantic_context)
            : token_stream(token_stream), semantic_context(semantic_context) {}
        bool has_reduction() const { return reduction.has_value(); }
        term_t get_reduction() const { return reduction.value(); }
        bool has_unfinished_frame() const { return not ctx_stack.is_empty(); }
        void reduce() {
            ctx_stack.last().arguments.push_back(get_reduction());
            reduction.reset();
        }
        void shift_application() {
            token_stream.expect(TokenKind::LParen);
            Token op = token_stream.expect(TokenKind::Symbol);
            ctx_stack.frames.push_back(Stack::Frame{.kind = Stack::Frame::Kind::Application, .op_info = OpInfo{std::move(op.text)}});
        }
        void reduce_application() {
            VERIFY(not has_reduction());
            token_stream.expect(TokenKind::RParen);
            auto current_frame = std::move(ctx_stack.last());
            ctx_stack.pop();
            reduction = semantic_context.resolve_term(current_frame.op_info.name, std::move(current_frame.arguments));
        }

        void reduce_symbol() {
            Token const symbol = token_stream.expect(TokenKind::Symbol);
            reduction = semantic_context.get_term_for_symbol(symbol.text);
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
        Stack ctx_stack;
        std::optional<term_t> reduction{};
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
            return context.get_reduction();
        }
        Token const & token = token_stream.peek();
        switch (token.kind) {
        case TokenKind::LParen:
            context.shift_application();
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
            throw ParserError(token.location, "unexpected token in term");
        }
    }
}

terms::type_t TermParser::parse_sort() {
    auto const & next = token_stream.peek();
    if (next.kind == TokenKind::Symbol) {
        auto const result = semantic_context.get_type_for_symbol(next.text);
        token_stream.consume();
        return result;
    }
    TODO;
}

std::vector<terms::type_t> TermParser::parse_sort_list() {
    std::vector<terms::type_t> sorts;
    token_stream.expect(TokenKind::LParen);
    auto const & next = token_stream.peek();
    if (next.kind == TokenKind::RParen) {
        token_stream.consume();
        return sorts;
    }
    TODO;
}
} // namespace samet::frontend::smt