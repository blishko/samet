#ifndef SAMET_BOOLEANMODULE_HPP
#define SAMET_BOOLEANMODULE_HPP

#include <sat/ExternalPropagator.hpp>
#include <sat/ProofListener.hpp>
#include <sat/Types.hpp>
#include <sat/Solver.hpp>
#include <smt/Model.hpp>
#include <smt/Result.hpp>
#include <smt/Statistics.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <optional>
#include <vector>

namespace samet::smt::cdcl::internal {
class BooleanModule {
public:
    void assert_clause(sat::Clause const & clause);
    sat::Literal new_bool_term(terms::term_t);
    sat::Literal get_sat_literal(terms::term_t);
    [[nodiscard]] terms::term_t get_term(sat::Literal) const;
    sat::Literal get_or_create_sat_literal(terms::term_t);

    Result check_sat();

    void set_sat_hook(sat::ExternalPropagator *);
    /// Precondition: the SAT solver has no clauses yet
    void connect_proof_listener(sat::ProofListener &);

    /// Values of the Boolean variables; nothing unless the last answer was SAT
    [[nodiscard]] std::optional<Model::Values> get_variable_values(terms::TermManager const &) const;
    void collect_statistics(std::vector<Statistic> &) const;
private:
    std::unordered_map<terms::term_t, sat::Variable> term_to_sat_var;
    std::vector<terms::term_t> sat_var_to_term; // By the index of the variable
    std::vector<sat::Clause> clauses;
    sat::ExternalSolver solver;

};
} // namespace


#endif // SAMET_BOOLEANMODULE_HPP
