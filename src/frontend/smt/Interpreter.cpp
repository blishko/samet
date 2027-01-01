#include <frontend/smt/Interpreter.hpp>

#include "utils/Macros.hpp"

#include <frontend/smt/Lexer.hpp>
#include <frontend/smt/ParserError.hpp>
#include <frontend/smt/Printing.hpp>
#include <frontend/smt/SemanticContext.hpp>
#include <frontend/smt/TermParser.hpp>
#include <frontend/smt/TokenStream.hpp>
#include <frontend/smt/proof/alethe/ProofWriter.hpp>

#include <smt/Model.hpp>
#include <smt/Statistics.hpp>
#include <smt/cdcl/CDCL.hpp>
#include <terms/TermManager.hpp>
#include <utils/Todo.hpp>

#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

namespace samet::frontend::smt {

namespace {
/// In a string of SMT-LIB, a quote is written twice
void print_error(std::ostream & output, std::string_view const message) {
    output << "(error \"";
    for (char const c : message) {
        output << c;
        if (c == '"') { output << c; }
    }
    output << "\")" << std::endl;
}

class Session {
public:
    Session(std::istream & input, std::ostream & output, std::ostream * statistics_output,
            samet::smt::cdcl::SolverOptions const solver_options)
        : input(input), output(output), statistics_output(statistics_output), solver_options(solver_options),
          term_manager(), token_stream(Lexer(input)), semantic_context(term_manager),
          term_parser(token_stream, semantic_context) {
        semantic_context.record_original_terms(solver_options.produce_proof);
    }
    void execute();
private:
    bool execute_command();

    void handle_set_logic();
    void handle_declare_fun();
    void handle_define_fun();
    void handle_assert();
    void handle_check_sat();
    void handle_get_model();
    void handle_get_proof();
    void handle_set_info();
    void handle_set_option();

    Token parse_new_symbol();
    std::vector<TypedSymbol> parse_typed_var_list();

    void print(samet::smt::Result) const;

    std::istream & input;
    std::ostream & output;
    std::ostream * statistics_output;
    samet::smt::cdcl::SolverOptions solver_options;
    terms::TermManager term_manager;
    TokenStream token_stream;
    SemanticContext semantic_context;
    TermParser term_parser;
    std::vector<terms::term_t> assertions;
    std::optional<samet::smt::cdcl::CDCL> solver; // Of the last check-sat
    bool answer_is_current = false; // The assertion stack has not changed since the last check-sat
    bool in_start_mode = true; // Of SMT-LIB: only options and information have been set so far
};

void Session::execute() {
    while (execute_command()) {/* empty */}
}

bool Session::execute_command() {
    Token const & token = token_stream.peek();
    if (token.kind == TokenKind::End) { return false; }
    token_stream.expect(TokenKind::LParen);
    Token command = token_stream.expect(TokenKind::Symbol);
    if (command.text != "set-option" and command.text != "set-info") { in_start_mode = false; }
    if (command.text == "assert") {
        handle_assert();
    } else if (command.text == "exit") {
        token_stream.expect(TokenKind::RParen);
        return false;
    } else if (command.text == "check-sat") {
        handle_check_sat();
    } else if (command.text == "get-model") {
        handle_get_model();
    } else if (command.text == "get-proof") {
        handle_get_proof();
    } else if (command.text == "declare-fun") {
        handle_declare_fun();
    } else if (command.text == "set-logic") {
        handle_set_logic();
    } else if (command.text == "set-info") {
        handle_set_info();
    } else if (command.text == "define-fun") {
        handle_define_fun();
    } else if (command.text == "set-option") {
        handle_set_option();
    } else {
        TODO;
    }
    token_stream.expect(TokenKind::RParen);
    return true;
}

void Session::handle_declare_fun() {
    Token symbol_name = parse_new_symbol();
    auto arg_types = term_parser.parse_sort_list();
    auto const return_type = term_parser.parse_sort();
    semantic_context.declare_uninterpreted_function(std::move(symbol_name.text), std::move(arg_types), return_type);
    answer_is_current = false;
}

void Session::handle_define_fun() {
    Token const symbol_name = parse_new_symbol();
    auto typed_var_list = parse_typed_var_list();
    auto const return_type = term_parser.parse_sort();
    semantic_context.push_binding_scope();
    auto bound_vars = semantic_context.bind_vars(typed_var_list);
    ParsedTerm const function_body = term_parser.parse_term();
    semantic_context.pop_binding_scope();
    semantic_context.store_defined_fun(symbol_name.text, function_body, std::move(bound_vars), return_type);
    answer_is_current = false;
}

void Session::handle_assert() {
    ParsedTerm const fla = term_parser.parse_term();
    if (auto * const original_terms = semantic_context.get_original_terms()) { original_terms->record_assertion(fla); }
    assertions.push_back(fla.normal_form);
    answer_is_current = false;
}

void Session::handle_check_sat() {
    solver.emplace(term_manager, solver_options);
    auto answer = solver->check_sat(assertions);
    answer_is_current = true;
    print(answer);
    if (statistics_output) { samet::smt::print_statistics(*statistics_output, solver->statistics()); }
}

void Session::handle_get_model() {
    auto model = answer_is_current ? solver->get_model(samet::smt::Model::UnknownVariableTreatment::USE_DEFAULT)
                                   : std::nullopt;
    if (not model) {
        print_error(output, "get-model is allowed only in sat mode");
        return;
    }
    output << "(\n";
    for (auto const & [name, function] : semantic_context.declared_functions()) {
        auto const value = model->evaluate(function.symbol_term);
        VERIFY(value.has_value());
        output << std::format("  (define-fun |{}| () {} {})\n", name, to_smtlib(function.return_type),
                              to_smtlib(term_manager, *value));
    }
    output << ')' << std::endl;
}

void Session::handle_get_proof() {
    auto const proof = answer_is_current ? solver->get_proof() : std::nullopt;
    if (not proof) {
        print_error(output, "get-proof is allowed only in unsat mode with the option :produce-proofs");
        return;
    }
    auto const * const original_terms = semantic_context.get_original_terms();
    VERIFY(original_terms); // Recorded whenever the solver produces proofs
    proof::alethe::write_proof(output, term_manager, semantic_context.declared_functions(), *original_terms, *proof);
    output << std::flush;
}

void Session::handle_set_logic() {
    Token const logic_name = token_stream.expect(TokenKind::Symbol);
    if (logic_name.text == "QF_LRA") {
        // OK
    } else {
        TODO;
    }
}

void Session::handle_set_info() {
    Token const keyword = token_stream.expect(TokenKind::Keyword);
    Token const & next = token_stream.peek();
    // TODO: Store the provided information
    switch (next.kind) {
        case TokenKind::RParen:
            return;
        case TokenKind::Symbol:
        case TokenKind::Binary:
        case TokenKind::Decimal:
        case TokenKind::Hexadecimal:
        case TokenKind::Integer:
        case TokenKind::String:
            token_stream.consume();
            return;
        default:
            throw ParserError(next.location, "Unexpected token in 'set-info'");
    }
}

void Session::handle_set_option() {
    Token const keyword = token_stream.expect(TokenKind::Keyword);
    if (keyword.text == ":produce-proofs") {
        Token const value = token_stream.expect(TokenKind::Symbol);
        if (value.text != "true" and value.text != "false") {
            throw ParserError(value.location, "Expected 'true' or 'false'");
        }
        if (not in_start_mode) {
            print_error(output, "the option :produce-proofs must be set at the start of the script");
            return;
        }
        solver_options.produce_proof = value.text == "true";
        semantic_context.record_original_terms(solver_options.produce_proof);
        return;
    }
    Token const & next = token_stream.peek();
    // TODO: Store the provided option
    switch (next.kind) {
        case TokenKind::RParen:
            return;
        case TokenKind::Symbol:
        case TokenKind::Binary:
        case TokenKind::Decimal:
        case TokenKind::Hexadecimal:
        case TokenKind::Integer:
        case TokenKind::String:
            token_stream.consume();
            return;
        default:
            throw ParserError(next.location, "Unexpected token in 'set-option'");
    }
}

void Session::print(samet::smt::Result result) const {
    auto const answer_string = [result](){
        switch (result) {
            case samet::smt::Result::SAT:
                return "sat";
            case samet::smt::Result::UNSAT:
                return "unsat";
            case samet::smt::Result::UNKNOWN:
                return "unknown";
            case samet::smt::Result::ERROR:
                return "error";
        }
        std::unreachable();
    }();
    output << answer_string << std::endl;
}

Token Session::parse_new_symbol() {
    Token symbol = token_stream.expect(TokenKind::Symbol);
    if (symbol.text.starts_with('@') or symbol.text.starts_with('.')) {
        throw ParserError(symbol.location, "Symbols that start with '@' or '.' are reserved for solvers");
    }
    if (semantic_context.is_declared(symbol.text)) {
        throw ParserError(symbol.location, std::format("Symbol {} is already declared", symbol.text));
    }
    return symbol;
}

std::vector<TypedSymbol> Session::parse_typed_var_list() {
    std::vector<TypedSymbol> parsed_list;
    token_stream.expect(TokenKind::LParen);
    while (token_stream.expect_either_or(TokenKind::LParen, TokenKind::RParen)) {
        auto const name_token = token_stream.expect(TokenKind::Symbol);
        auto const type = term_parser.parse_sort();
        parsed_list.emplace_back(name_token.text, type);
        token_stream.expect(TokenKind::RParen);
    }
    return parsed_list;
}

} // namespace

bool Interpreter::interpret(std::istream & input, std::ostream & output) {
    auto const report = [&output](auto const & error) {
        auto const [line, column] = error.location();
        print_error(output, std::format("line {}, column {}: {}", line, column, error.what()));
    };
    try {
        Session session(input, output, statistics_output, solver_options);
        session.execute();
        return true;
    } catch (LexerError const & error) {
        report(error);
    } catch (ParserError const & error) {
        report(error);
    }
    return false;
}

} // namespace samet::frontend::smt