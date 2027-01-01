#ifndef SAMET_SMT_ORIGINALTERMS_HPP
#define SAMET_SMT_ORIGINALTERMS_HPP

#include <terms/TermManager.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace samet::frontend::smt {

struct ParsedTerm {
    terms::term_t normal_form;
    std::optional<terms::term_t> original{}; // As written. Applications have it only if original terms are recorded.
};

/// The terms as written in the input, because TermManager normalizes the terms it creates
class OriginalTerms {
public:
    explicit OriginalTerms(terms::TermManager & term_manager)
        : term_manager(term_manager), operator_type(term_manager.mk_new_type("Operator")) {}

    /// Returns the operator applied to the original arguments, which is the normal form itself if TermManager did not
    /// change anything. The constants true and false are operators without arguments.
    terms::term_t record_application(std::string const & op, std::span<ParsedTerm const> args,
                                     terms::term_t normal_form);
    void record_assertion(ParsedTerm const &);

    /// The recorded assertion with this index, as written
    [[nodiscard]] terms::term_t assertion(std::size_t index) const;

    /// Declared constants, bound variables, numbers and unchanged applications are their own normal forms. Other
    /// applications must be recorded. The normal form of a negated term is negated, too.
    [[nodiscard]] terms::term_t normal_form(terms::term_t original) const;

    /// Applications of not at the top become the sign of the term
    [[nodiscard]] terms::term_t without_not(terms::term_t) const;

    /// The function symbols of the recorded applications
    [[nodiscard]] std::unordered_map<std::string, terms::term_t> const & operator_symbols() const { return operators; }
private:
    /// Whether the normal form is the operator applied to the same arguments
    [[nodiscard]] bool is_unchanged(std::string const & op, std::span<terms::term_t const> original_args,
                                    terms::term_t normal_form) const;
    /// Whether the term as written is an application of not
    [[nodiscard]] bool is_negation(terms::term_t original) const;

    terms::TermManager & term_manager;
    terms::type_t const operator_type; // Operators such as + and ite have no single function type
    std::unordered_map<terms::term_t, terms::term_t> normal_forms; // Of the recorded applications
    std::vector<terms::term_t> assertions;
    std::unordered_map<std::string, terms::term_t> operators;
};

} // namespace samet::frontend::smt

#endif // SAMET_SMT_ORIGINALTERMS_HPP
