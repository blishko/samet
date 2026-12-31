#include <frontend/smt/OriginalTerms.hpp>

#include <utils/Macros.hpp>

namespace samet::frontend::smt {

using namespace samet::terms;

term_t OriginalTerms::record_application(std::string const & op, std::span<ParsedTerm const> const args,
                                         term_t const normal_form) {
    std::vector<term_t> original_args;
    for (ParsedTerm const & arg : args) {
        VERIFY(arg.original and this->normal_form(*arg.original) == arg.normal_form);
        original_args.push_back(*arg.original);
    }
    auto const [it, is_new] = operators.try_emplace(op);
    if (is_new) { it->second = term_manager.mk_uninterpreted_constant(operator_type); }
    term_t const original = term_manager.mk_app(it->second, term_manager.get_type(normal_form), original_args);
    auto const [recorded, _] = normal_forms.emplace(original, normal_form);
    VERIFY(recorded->second == normal_form);
    return original;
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
    auto const it = normal_forms.find(original);
    if (it != normal_forms.end()) { return it->second; }
    VERIFY(not is_negated(original)); // As written, not is an operator
    VERIFY(term_manager.get_kind(original) != Kind::APP_TERM and term_manager.get_args(original).empty());
    return original;
}

} // namespace samet::frontend::smt
