#ifndef SAMET_THEORYMODULE_HPP
#define SAMET_THEORYMODULE_HPP

#include <sat/Types.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <memory>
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
    using Conflict = std::vector<sat::Literal>;
    Conflict get_conflict();
    std::optional<sat::Literal> decide_polarity(sat::Variable);
    void collect_statistics(std::vector<Statistic> &) const;



private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace


#endif // SAMET_THEORYMODULE_HPP
