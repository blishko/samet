#ifndef SAMET_MODEL_HPP
#define SAMET_MODEL_HPP

#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <optional>
#include <unordered_map>

namespace samet::smt {

/// Evaluates terms under the given values of variables
class Model {
public:
    using Values = std::unordered_map<terms::term_t, terms::term_t>;
    /// Variables without a value are either rejected, or get a default value of their type
    enum class UnknownVariableTreatment { REJECT, USE_DEFAULT };
    /// Takes the values of variables, as constant terms of the same type
    Model(terms::TermManager &, Values, UnknownVariableTreatment);
    /// Returns the constant that the term is equal to in the model; nothing if the term contains a rejected variable
    [[nodiscard]] std::optional<terms::term_t> evaluate(terms::term_t);
private:
    [[nodiscard]] std::optional<terms::term_t> known_value(terms::term_t) const;

    terms::TermManager & tm;
    Values values; // Of variables and of all terms evaluated so far; the keys are never negated
    UnknownVariableTreatment const unknown_variable_treatment;
};

/// The value given to variables that can have any value
[[nodiscard]] terms::term_t default_value(terms::TermManager &, terms::type_t);

} // namespace samet::smt

#endif // SAMET_MODEL_HPP
