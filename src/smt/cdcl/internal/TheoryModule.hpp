#ifndef SAMET_THEORYMODULE_HPP
#define SAMET_THEORYMODULE_HPP

#include <sat/Types.hpp>
#include <smt/Model.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <smt/arithmetic/Facade.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace samet::smt::cdcl::internal {
class TheoryModule {
public:
    explicit TheoryModule(terms::TermManager & tm);
    ~TheoryModule();
    void declare_atom(terms::term_t, sat::Variable);
    void new_variable(terms::term_t);
    [[nodiscard]]
    bool is_declared(sat::Variable) const;

    void assert_literal(sat::Literal);
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
    Result check_satisfiability();
    PartialConflictCheckResult partial_satisfiability_check();
    using Conflict = arithmetic::Facade::Conflict;
    Conflict get_conflict();
    std::optional<sat::Literal> decide_polarity(sat::Variable);
    /// Returns the next literal implied by the asserted literals, if one is left
    std::optional<sat::Literal> propagate();
    /// Returns the reason for a literal that propagate returned: a clause whose other literals were false then
    [[nodiscard]] std::vector<sat::Literal> explain(sat::Literal) const;
    /// Values of the theory variables; nothing if the current values violate an asserted literal
    [[nodiscard]] std::optional<Model::Values> get_variable_values() const;
    void collect_statistics(std::vector<Statistic> &) const;



private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace


#endif // SAMET_THEORYMODULE_HPP
