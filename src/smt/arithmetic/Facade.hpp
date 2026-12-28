#ifndef SAMET_FACADE_HPP
#define SAMET_FACADE_HPP

#include <sat/Types.hpp>
#include <smt/Model.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermTypes.hpp>
#include <terms/TermManager.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace samet::smt::arithmetic {
class Facade {
public:
    explicit Facade(terms::TermManager &);
    ~Facade();
    void declare_atom(terms::term_t t, sat::Variable l);
    void activate_literal(sat::Literal l);
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
    Result check_satisfiability();
    PartialConflictCheckResult partial_satisfiability_check();
    std::vector<sat::Literal> get_conflict();
    std::optional<sat::Literal> decide_polarity(sat::Variable);
    /// Returns the next literal implied by an activated one, if there is one; activating it can imply more
    std::optional<sat::Literal> propagate();
    /// Returns the reason for a literal that propagate returned; no atom may be declared in between
    [[nodiscard]] std::vector<sat::Literal> explain(sat::Literal l) const;
    /// Values of the variables that satisfy the activated inequalities; nothing if the current values violate one
    [[nodiscard]] std::optional<Model::Values> get_variable_values() const;
    void collect_statistics(std::vector<Statistic> &) const;
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace





#endif //SAMET_FACADE_HPP
