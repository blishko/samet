#ifndef SAMET_FACADE_HPP
#define SAMET_FACADE_HPP

#include <sat/Types.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermTypes.hpp>
#include <terms/TermManager.hpp>

#include <memory>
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
    void collect_statistics(std::vector<Statistic> &) const;
private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
} // namespace





#endif //SAMET_FACADE_HPP
