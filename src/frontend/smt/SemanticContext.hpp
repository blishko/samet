#ifndef SAMET_PARSERCONTEXT_HPP
#define SAMET_PARSERCONTEXT_HPP

#include <frontend/smt/Lexer.hpp>
#include <frontend/smt/OriginalTerms.hpp>
#include <terms/TermManager.hpp>

#include <memory>
#include <string>
#include <vector>

namespace samet::frontend::smt {

class LetBinder {
    ParsedTerm current_value;
    std::vector<ParsedTerm> shadowed_values;
public:
    explicit LetBinder(ParsedTerm const t) : current_value(t) {}
    LetBinder(LetBinder const &) = delete;
    LetBinder & operator=(LetBinder const &) = delete;
    LetBinder(LetBinder &&) = default;
    LetBinder & operator=(LetBinder &&) = default;
    ParsedTerm get_value() const { return current_value; }
    bool has_shadow_value() const { return not shadowed_values.empty(); }
    void restore_shadowed_value() { current_value = shadowed_values.back(); shadowed_values.pop_back(); }
    void add_value(ParsedTerm const val) {
        shadowed_values.push_back(current_value);
        current_value = val;
    }
};

class LetRecords {
public:
    std::optional<ParsedTerm> get(std::string const & let_symbol) const {
        auto const it = let_binders.find(let_symbol);
        if (it != let_binders.end()) {
            return it->second.get_value();
        }
        return std::nullopt;
    }
    void push_frame() { frame_limits.push_back(known_binders.size()); }

    void pop_frame() {
        auto const limit = frame_limits.back();
        frame_limits.pop_back();
        while (known_binders.size() > limit) {
            std::string binder = std::move(known_binders.back());
            known_binders.pop_back();
            assert(this->has(binder));
            auto & values = let_binders.at(binder);
            if (values.has_shadow_value()) {
                values.restore_shadowed_value();
            } else {
                let_binders.erase(binder);
            }
        }
    }

    void add_binding(std::string name, ParsedTerm const term) {
        if (not this->has(name)) {
            let_binders.insert({name, LetBinder(term)});
        } else {
            let_binders.at(name).add_value(term);
        }
        known_binders.push_back(std::move(name));
    }
private:
    std::unordered_map<std::string, LetBinder> let_binders;
    std::vector<std::string> known_binders;
    std::vector<std::size_t> frame_limits;

    bool has(std::string const & name) const { return let_binders.contains(name); }
};

struct TypedSymbol
{
    std::string symbol_name;
    terms::type_t type;
};

struct FunctionTemplate {
    std::string name;
    std::vector<terms::term_t> args;
    terms::type_t return_type;
    ParsedTerm body;
};

struct FunctionDeclaration {
    std::string name;
    std::vector<terms::type_t> argument_types;
    terms::type_t return_type;
    terms::term_t symbol_term;
};

class FunctionTable {
public:
    [[nodiscard]]
    bool contains(std::string const &) const;

    void insert(FunctionDeclaration declaration);

    [[nodiscard]]
    FunctionDeclaration const & get(std::string const &) const;

    [[nodiscard]] auto begin() const { return functions.begin(); }
    [[nodiscard]] auto end() const { return functions.end(); }

private:
    std::unordered_map<std::string, FunctionDeclaration> functions;
};

class FunctionTemplates {
public:
    [[nodiscard]]
    bool has(std::string const & name) const { return templates.contains(name); }

    void insert(std::string const & name, FunctionTemplate && templ);

    [[nodiscard]]
    FunctionTemplate const & get(std::string const & name) const;
private:
    std::unordered_map<std::string, FunctionTemplate> templates;
};

class SortTable {
public:
    [[nodiscard]]
    terms::type_t resolve(std::string const&) const;

     void insert(std::string name, terms::type_t type);
private:
    std::unordered_map<std::string, terms::type_t> sorts;
};

class SemanticContext {
public:
    explicit SemanticContext(terms::TermManager & term_manager) : term_manager(term_manager) {}

    /// Off by default. Can change only before the first term is parsed.
    void record_original_terms(bool const enable) {
        original_terms = enable ? std::make_unique<OriginalTerms>(term_manager) : nullptr;
    }
    /// Null if original terms are not recorded
    [[nodiscard]] OriginalTerms * get_original_terms() { return original_terms.get(); }

    template<typename Range, typename P1, typename P2>
    void push_let_bindings(Range && bindings, P1 get_name, P2 get_term) {
        let_records.push_frame();
        for (auto const & binding_pair : bindings) {
            let_records.add_binding(get_name(binding_pair), get_term(binding_pair));
        }
    }
    void pop_let_bindings() { let_records.pop_frame(); }

    // These throw a ParserError if the symbol is unknown
    ParsedTerm resolve_term(Token const & op, std::span<ParsedTerm const> args);
    ParsedTerm get_term_for_symbol(Token const & symbol);
    terms::type_t get_type_for_symbol(Token const & symbol);

    /// Whether the name is declared or defined in the script, or is true or false
    [[nodiscard]] bool is_declared(std::string const & name) const;

    void declare_uninterpreted_function(std::string const & name, std::vector<terms::type_t> && arg_sorts, terms::type_t ret_type);

    /// Without functions from define-fun
    [[nodiscard]] FunctionTable const & declared_functions() const { return function_table; }

    ParsedTerm mk_numeral(std::string const& numeric_string);
    ParsedTerm mk_decimal(std::string const& decimal_string);

    void push_binding_scope() { let_records.push_frame(); }
    void pop_binding_scope() { let_records.pop_frame(); }

    std::vector<terms::term_t> bind_vars(std::span<TypedSymbol> sorted_vars);

    void store_defined_fun(std::string const& name, ParsedTerm const definition, std::vector<terms::term_t> && formal_args, terms::type_t const ret_sort) {
        function_templates.insert(name, FunctionTemplate{.name = name, .args = std::move(formal_args), .return_type = ret_sort, .body = definition});
    }


private:
    LetRecords let_records;
    terms::TermManager & term_manager;
    std::unique_ptr<OriginalTerms> original_terms; // Null if they are not recorded
    SortTable sort_table;
    FunctionTable function_table;
    FunctionTemplates function_templates;

    ParsedTerm resolve_defined_function(std::string const& name, std::span<ParsedTerm const> args);
};
} // namespace samet::frontend::smt

#endif //SAMET_PARSERCONTEXT_HPP
