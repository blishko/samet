#include <frontend/smt/Interpreter.hpp>

#include "utils/Macros.hpp"

#include <frontend/smt/SemanticContext.hpp>
#include <frontend/smt/TermParser.hpp>
#include <frontend/smt/TokenStream.hpp>

#include <numbers/Rationals.hpp>
#include <smt/Model.hpp>
#include <smt/Statistics.hpp>
#include <smt/cdcl/CDCL.hpp>
#include <terms/TermManager.hpp>
#include <utils/Todo.hpp>

#include <expected>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace samet::frontend::smt {

namespace {
std::string to_smtlib(terms::type_t const type) {
    if (type == terms::type_t::bool_type()) {
        return "Bool";
    } else if (type == terms::type_t::real_type()) {
        return "Real";
    } else {
        TODO;
    }
}

// SMT-LIB has no literals for negative numbers and fractions
std::string to_smtlib(Rational const & value) {
    auto const magnitude = std::format("{}.0", abs(value.num()).pp());
    auto const numerator = is_negative(value) ? std::format("(- {})", magnitude) : magnitude;
    return value.den().is_one() ? numerator : std::format("(/ {} {}.0)", numerator, value.den().pp());
}

std::string to_smtlib(terms::TermManager const & term_manager, terms::term_t const constant) {
    if (constant == term_manager.get_true_term()) { return "true"; }
    if (constant == term_manager.get_false_term()) { return "false"; }
    VERIFY(term_manager.is_arithmetic_constant(constant));
    return to_smtlib(term_manager.arithmetic_constant_value(constant));
}

class Session {
public:
    Session(std::istream & input, std::ostream & output, std::ostream * statistics_output,
            samet::smt::cdcl::SolverOptions const solver_options)
        : input(input), output(output), statistics_output(statistics_output), solver_options(solver_options),
          term_manager(), token_stream(Lexer(input)), semantic_context(term_manager),
          term_parser(token_stream, semantic_context) {}
    void execute();
private:
    bool execute_command();

    void handle_set_logic();
    void handle_declare_fun();
    void handle_define_fun();
    void handle_assert();
    void handle_check_sat();
    void handle_get_model();
    void handle_set_info();
    void handle_set_option();

    std::vector<TypedSymbol> parse_typed_var_list();

    void print(samet::smt::Result) const;
    void print_statistics(std::span<samet::smt::Statistic const>) const;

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
};

void Session::execute() {
    while (execute_command()) {/* empty */}
}

bool Session::execute_command() {
    Token const & token = token_stream.peek();
    if (token.kind == TokenKind::End) { return false; }
    token_stream.expect(TokenKind::LParen);
    Token command = token_stream.expect(TokenKind::Symbol);
    if (command.text == "assert") {
        handle_assert();
    } else if (command.text == "exit") {
        token_stream.expect(TokenKind::RParen);
        return false;
    } else if (command.text == "check-sat") {
        handle_check_sat();
    } else if (command.text == "get-model") {
        handle_get_model();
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
    Token symbol_name = token_stream.expect(TokenKind::Symbol);
    auto arg_types = term_parser.parse_sort_list();
    auto const return_type = term_parser.parse_sort();
    semantic_context.declare_uninterpreted_function(std::move(symbol_name.text), std::move(arg_types), return_type);
    answer_is_current = false;
}

void Session::handle_define_fun() {
    Token const symbol_name = token_stream.expect(TokenKind::Symbol);
    auto typed_var_list = parse_typed_var_list();
    auto const return_type = term_parser.parse_sort();
    semantic_context.push_binding_scope();
    auto bound_vars = semantic_context.bind_vars(typed_var_list);
    terms::term_t const function_body = term_parser.parse_term();
    semantic_context.pop_binding_scope();
    semantic_context.store_defined_fun(symbol_name.text, function_body, std::move(bound_vars), return_type);
    answer_is_current = false;
}

void Session::handle_assert() {
    terms::term_t const fla = term_parser.parse_term();
    assertions.push_back(fla);
    answer_is_current = false;
}

void Session::handle_check_sat() {
    solver.emplace(term_manager, solver_options);
    auto answer = solver->check_sat(assertions);
    answer_is_current = true;
    print(answer);
    if (statistics_output) { print_statistics(solver->statistics()); }
}

void Session::handle_get_model() {
    auto model = answer_is_current ? solver->get_model(samet::smt::Model::UnknownVariableTreatment::USE_DEFAULT)
                                   : std::nullopt;
    if (not model) {
        output << R"((error "get-model is allowed only in sat mode"))" << std::endl;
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

// Uses the format of the response to (get-info :all-statistics)
void Session::print_statistics(std::span<samet::smt::Statistic const> const statistics) const {
    VERIFY(statistics_output);
    std::ostream & out = *statistics_output;
    out << '(';
    std::string_view separator;
    for (auto const & [component, name, value] : statistics) {
        out << separator << ':' << component << '-' << name << ' ' << value;
        separator = " ";
    }
    out << ')' << std::endl;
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

std::expected<void, std::string> Interpreter::interpret_file(std::string const & file_name) {
    std::ifstream file_stream(file_name);
    if (not file_stream.is_open()) { return std::unexpected(std::format("Cannot open file '{}'", file_name)); }

    interpret(file_stream, std::cout);
    return {};
}

void Interpreter::interpret(std::istream & input, std::ostream & output) {
    Session session(input, output, statistics_output, solver_options);
    session.execute();
}

} // namespace samet::frontend::smt