#include <frontend/smt/SemanticContext.hpp>

#include <utils/Macros.hpp>
#include <utils/Todo.hpp>

#include <string_view>

using namespace std::literals::string_view_literals;

namespace samet::frontend::smt {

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

terms::term_t SemanticContext::mk_numeral(std::string const & numeric_string) {
    return term_manager.mk_integer_constant(numeric_string);
}

terms::term_t SemanticContext::mk_decimal(std::string const & decimal_string) {
    return term_manager.mk_rational_constant(decimal_string);
}

terms::term_t SemanticContext::resolve_term(std::string const & name, std::vector<terms::term_t> && args) {
    if (function_table.contains(name)) {
        auto const & fun = function_table.get(name);
        if (args.empty()) {
            return fun.symbol_term;
        }
        TODO;
    }
    return term_manager.mk_term(name, args);
}

terms::term_t SemanticContext::get_term_for_symbol(std::string const & symbol) {
    // first check local context
    if (auto const maybe_term = let_records.get(symbol)) {
        return maybe_term.value();
    }
    // check built-in symbols
    // TODO: Make an abstraction?
    if (symbol == "true"sv) { return term_manager.get_true_term(); }
    if (symbol == "false"sv) { return term_manager.get_false_term(); }
    // check declared identifiers
    if (function_table.contains(symbol)) {
        return function_table.get(symbol).symbol_term;
    }
    TODO;
}

terms::type_t SemanticContext::get_type_for_symbol(std::string const & symbol) {
    if (symbol == "Bool") {
        return terms::type_t::bool_type();
    }
    if (symbol == "Real") {
        return terms::type_t::real_type();
    }
    TODO;
}

void SemanticContext::declare_uninterpreted_function(std::string const & name, std::vector<terms::type_t> && arg_sorts,
                                                     terms::type_t ret_type) {
    // TODO: Check that the name does not exist yet
    if (arg_sorts.empty()) {
        auto const term = term_manager.mk_uninterpreted_constant(ret_type);
        VERIFY(not function_table.contains(name));
        function_table.insert(FunctionDeclaration{.name = name, .argument_types = {}, .return_type = ret_type, .symbol_term = term});
        return;
    }
    TODO;
}

} // namespace samet::frontend::smt
