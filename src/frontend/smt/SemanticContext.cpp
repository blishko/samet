#include <frontend/smt/SemanticContext.hpp>

#include <frontend/smt/ParserError.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <format>
#include <string_view>

using namespace std::literals::string_view_literals;

namespace samet::frontend::smt {

namespace {
ParserError undeclared(Token const & symbol) {
    return ParserError(symbol.location, std::format("Undeclared symbol {}", symbol.text));
}
} // namespace

bool FunctionTable::contains(std::string const & name) const {
    return functions.contains(name);
}

FunctionDeclaration const & FunctionTable::get(std::string const & name) const {
    auto const it = functions.find(name);
    VERIFY(it != functions.end());
    return it->second;
}

void FunctionTable::insert(FunctionDeclaration declaration) {
    auto copy = declaration.name;
    auto [_,inserted] = functions.insert({std::move(copy), std::move(declaration)});
    VERIFY(inserted);
}

FunctionTemplate const & FunctionTemplates::get(std::string const & name) const {
    auto const it = templates.find(name);
    VERIFY(it != templates.end());
    return it->second;
}

void FunctionTemplates::insert(std::string const & name, FunctionTemplate && templ) {
    auto [_,inserted] = templates.insert({name, std::move(templ)});
    VERIFY(inserted);
}

ParsedTerm SemanticContext::mk_numeral(std::string const & numeric_string) {
    terms::term_t const number = term_manager.mk_integer_constant(numeric_string);
    return {.normal_form = number, .original = number};
}

ParsedTerm SemanticContext::mk_decimal(std::string const & decimal_string) {
    terms::term_t const number = term_manager.mk_rational_constant(decimal_string);
    return {.normal_form = number, .original = number};
}

ParsedTerm SemanticContext::resolve_term(Token const & op, std::span<ParsedTerm const> const args) {
    std::string const & name = op.text;
    if (function_table.contains(name)) {
        auto const & fun = function_table.get(name);
        if (args.empty()) {
            return {.normal_form = fun.symbol_term, .original = fun.symbol_term};
        }
        TODO;
    }
    if (function_templates.has(name)) {
        return resolve_defined_function(name, args);
    }
    std::vector<terms::term_t> normal_args;
    normal_args.reserve(args.size());
    for (ParsedTerm const & arg : args) { normal_args.push_back(arg.normal_form); }
    auto const normal_form = term_manager.mk_term(name, normal_args);
    if (not normal_form) { throw undeclared(op); }
    ParsedTerm term{.normal_form = *normal_form};
    if (original_terms) { term.original = original_terms->record_application(name, args, term.normal_form); }
    return term;
}

ParsedTerm SemanticContext::get_term_for_symbol(Token const & token) {
    std::string const & symbol = token.text;
    // first check local context
    if (auto const maybe_term = let_records.get(symbol)) {
        return maybe_term.value();
    }
    // check built-in symbols
    // TODO: Make an abstraction?
    if (symbol == "true"sv or symbol == "false"sv) {
        ParsedTerm term{.normal_form =
                            symbol == "true"sv ? term_manager.get_true_term() : term_manager.get_false_term()};
        if (original_terms) { term.original = original_terms->record_application(symbol, {}, term.normal_form); }
        return term;
    }
    // check declared identifiers
    if (function_table.contains(symbol)) {
        terms::term_t const constant = function_table.get(symbol).symbol_term;
        return {.normal_form = constant, .original = constant};
    }
    // check defined functions with no arguments
    if (function_templates.has(symbol)) {
        auto const & fun_template = function_templates.get(symbol);
        VERIFY(fun_template.args.empty());
        return fun_template.body;
    }
    throw undeclared(token);
}

terms::type_t SemanticContext::get_type_for_symbol(Token const & symbol) {
    if (symbol.text == "Bool") {
        return terms::type_t::bool_type();
    }
    if (symbol.text == "Real") {
        return terms::type_t::real_type();
    }
    throw ParserError(symbol.location, std::format("Unknown sort {}", symbol.text));
}

bool SemanticContext::is_declared(std::string const & name) const {
    return name == "true" or name == "false" or function_table.contains(name) or function_templates.has(name);
}

void SemanticContext::declare_uninterpreted_function(std::string const & name, std::vector<terms::type_t> && arg_sorts,
                                                     terms::type_t ret_type) {
    if (arg_sorts.empty()) {
        auto const term = term_manager.mk_uninterpreted_constant(ret_type);
        VERIFY(not function_table.contains(name));
        function_table.insert(FunctionDeclaration{.name = name, .argument_types = {}, .return_type = ret_type, .symbol_term = term});
        return;
    }
    TODO;
}

std::vector<terms::term_t> SemanticContext::bind_vars(std::span<TypedSymbol> const sorted_vars) {
    std::vector<terms::term_t> ret;
    ret.reserve(sorted_vars.size());
    for (auto && [name, type] : sorted_vars)
    {
        terms::term_t var = term_manager.mk_uninterpreted_constant(type);
        let_records.add_binding(name, {.normal_form = var, .original = var});
        ret.push_back(var);
    }
    return ret;
}

ParsedTerm SemanticContext::resolve_defined_function(std::string const & name, std::span<ParsedTerm const> args) {
    TODO;
}

} // namespace samet::frontend::smt
