#include <frontend/smt/OriginalTerms.hpp>

#include <frontend/smt/Printing.hpp>
#include <terms/TermTypes.hpp>
#include <utils/Macros.hpp>

#include <algorithm>

namespace samet::frontend::smt {

using namespace samet::terms;

term_t OriginalTerms::record_application(std::string const & op, std::span<ParsedTerm const> const args,
                                         term_t const normal_form) {
    std::vector<term_t> original_args;
    for (ParsedTerm const & arg : args) {
        VERIFY(arg.original and this->normal_form(*arg.original) == arg.normal_form);
        original_args.push_back(*arg.original);
    }
    if (is_unchanged(op, original_args, normal_form)) { return normal_form; }
    auto const [it, is_new] = operators.try_emplace(op);
    if (is_new) { it->second = term_manager.mk_uninterpreted_constant(operator_type); }
    term_t const original = term_manager.mk_app(it->second, term_manager.get_type(normal_form), original_args);
    auto const [recorded, _] = normal_forms.emplace(original, normal_form);
    VERIFY(recorded->second == normal_form);
    return original;
}

bool OriginalTerms::is_unchanged(std::string const & op, std::span<term_t const> const original_args,
                                 term_t const normal_form) const {
    auto const args = term_manager.get_args(normal_form);
    if (args.empty() or is_negated(normal_form)) { return false; }
    // As written, not is an operator, but in the normal form, it is the sign of an argument
    auto const is_same = [&](term_t const original, term_t const arg) {
        if (not is_negated(arg)) { return original == arg; }
        return is_negation(original) and term_manager.get_args(original).front() == opposite_term(arg);
    };
    return op == to_smtlib(term_manager.get_kind(normal_form)) and std::ranges::equal(original_args, args, is_same);
}

bool OriginalTerms::is_negation(term_t const original) const {
    auto const it = operators.find("not");
    return it != operators.end() and term_manager.get_kind(original) == Kind::APP_TERM and
           term_manager.get_fnc_symbol(original) == it->second;
}

term_t OriginalTerms::without_not(term_t term) const {
    bool is_opposite = is_negated(term);
    term = positive_term(term);
    while (is_negation(term)) {
        term = term_manager.get_args(term).front();
        is_opposite = not is_opposite;
    }
    return is_opposite ? opposite_term(term) : term;
}

void OriginalTerms::record_assertion(ParsedTerm const & assertion) {
    VERIFY(assertion.original and normal_form(*assertion.original) == assertion.normal_form);
    assertions.push_back(*assertion.original);
}

term_t OriginalTerms::assertion(std::size_t const index) const {
    VERIFY(index < assertions.size());
    return assertions[index];
}

term_t OriginalTerms::normal_form(term_t const original) const {
    if (is_negated(original)) { return opposite_term(normal_form(opposite_term(original))); }
    auto const it = normal_forms.find(original);
    if (it != normal_forms.end()) { return it->second; }
    VERIFY(term_manager.get_kind(original) != Kind::APP_TERM);
    return original;
}

} // namespace samet::frontend::smt
