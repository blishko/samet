#include "TestFramework.hpp"

#include <sat/Solver.hpp>
#include <sat/ExternalPropagator.hpp>
#include <sat/ProofListener.hpp>
#include <utils/StrongTypes.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <format>
#include <functional>
#include <iterator>
#include <optional>
#include <random>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace samet::sat;

namespace {
/// Checks each step of a proof from the clauses alone, by resolution, and keeps the first error
class ProofChecker : public ProofListener {
public:
    /// The last clause of the theory can change during the proof
    ProofChecker(std::vector<Clause> const & input, std::vector<Literal> const & last_theory_clause)
        : input(input), last_theory_clause(last_theory_clause) {}

    void notify_input(step_t const step, std::span<Literal const> const clause) override {
        add_step(step, clause);
        require(input_count < input.size() and std::ranges::equal(clause, input[input_count]),
                "is not the next clause of the input");
        ++input_count;
    }
    void notify_lemma(step_t const step, std::span<Literal const> const clause) override {
        add_step(step, clause);
        require(std::ranges::equal(clause, last_theory_clause), "is not the last clause of the theory");
    }
    void notify_derived(step_t const step, std::span<Literal const> const clause,
                        std::span<step_t const> const antecedents) override {
        add_step(step, clause);
        require(not antecedents.empty(), "has no antecedents");
        std::optional<Literals> resolvent;
        for (step_t const antecedent : antecedents) {
            require(antecedent < step and clauses.contains(antecedent), "has an antecedent that is not known");
            resolvent = resolvent ? resolve(std::move(*resolvent), clauses[antecedent]) : clauses[antecedent];
        }
        require(resolvent == clauses[step], "does not follow from its antecedents");
        refuted = clause.empty();
    }
    void notify_deleted(step_t const step, std::span<Literal const> const clause) override {
        require(clauses.contains(step) and clauses[step] == Literals(clause.begin(), clause.end()),
                std::format("is followed by a wrong deletion of step {}", step));
        clauses.erase(step);
    }

    /// Returns the first error in the whole proof, or nothing
    [[nodiscard]] std::optional<std::string> finish(Result const answer) {
        require(refuted or input_count == input.size(), "is the last, but the input has more clauses");
        require(refuted == (answer == Result::UNSAT), "is the last, but does not fit the answer");
        return error;
    }

private:
    using Literals = std::set<Literal>;

    void add_step(step_t const step, std::span<Literal const> const clause) {
        ++step_count;
        require(step == step_count - 1, std::format("has the number {}", step));
        refuted = false;
        clauses[step] = Literals(clause.begin(), clause.end());
    }
    [[nodiscard]] Literals resolve(Literals clause, Literals const & other) {
        auto const is_pivot = [&](Literal const lit) { return clause.contains(~lit); };
        require(std::ranges::count_if(other, is_pivot) == 1, "has a resolution without exactly one pivot");
        if (error) { return clause; }
        Literal const pivot = *std::ranges::find_if(other, is_pivot);
        clause.erase(~pivot);
        std::ranges::copy_if(other, std::inserter(clause, clause.end()), [&](Literal const lit) { return lit != pivot; });
        return clause;
    }
    void require(bool const condition, std::string_view const message) {
        if (not condition and not error) { error = std::format("step {} {}", step_count - 1, message); }
    }

    std::vector<Clause> const & input;
    std::vector<Literal> const & last_theory_clause;
    std::unordered_map<step_t, Literals> clauses; // Without the deleted ones
    step_t step_count = 0;
    std::size_t input_count = 0;
    bool refuted = false; // Whether the last step is a derived empty clause
    std::optional<std::string> error;
};
} // namespace

/// Also checks the model or the proof. The last argument is the clause that the propagator returned last.
Result solve(std::vector<Clause> const & clauses, ExternalPropagator * propagator = nullptr,
             std::vector<Literal> const & last_theory_clause = {}) {
    ExternalSolver solver{{.validate_model = true}};
    ProofChecker checker{clauses, last_theory_clause};
    solver.connect_proof_listener(checker);
    solver.connect_external_propagator(propagator);
    auto const res = solver.check(clauses);
    if (auto const error = checker.finish(res)) { throw TestFailure("Wrong proof: " + *error); }
    return res;
}

// struct Pigeons : samet::StrongType<std::size_t, Pigeons> {};
// struct Holes : samet::StrongType<std::size_t, Holes>{};
using Pigeons = samet::StrongType<std::size_t, struct PigeonTag>;
using Holes = samet::StrongType<std::size_t, struct HoleTag>;
using Pigeon = Pigeons;
using Hole = Holes;

struct PigeonHoleProblem {
    Pigeons pigeons;
    Holes holes;

    [[nodiscard]] Literal literal(Pigeon pigeon, Hole hole) const {
        index_t const var_index = pigeon.value * holes.value + hole.value;
        return Literal{Variable{var_index}, Sign::POSITIVE};
    }

    [[nodiscard]] std::vector<Clause> generate() const {
        std::vector<Clause> clauses;

        // Ensure each pigeon is in at least one hole
        for (Pigeon p{0u}; p.value < pigeons.value; ++p.value) {
            std::vector<Literal> clause;
            for (Hole h{0}; h.value < holes.value; ++h.value) {
                clause.push_back(literal(p, h));
            }
            clauses.emplace_back(clause);
        }

        // Ensure each pigeon is in at most one hole
        for (Pigeon p{0u}; p.value < pigeons.value; ++p.value) {
            for (Hole h1{0u}; h1.value < holes.value; ++h1.value) {
                for (Hole h2{h1.value + 1}; h2.value < holes.value; ++h2.value) {
                    clauses.emplace_back(std::vector{~literal(p, h1), ~literal(p, h2)});
                }
            }
        }

        // Ensure each hole has at most one pigeon
        for (Hole h{0u}; h.value < holes.value; ++h.value) {
            for (Pigeon p1{0u}; p1.value < pigeons.value; ++p1.value) {
                for (Pigeon p2{p1.value + 1}; p2.value < pigeons.value; ++p2.value) {
                    clauses.emplace_back(std::vector{~literal(p1, h), ~literal(p2, h)});
                }
            }
        }
        return clauses;
    }
};

Result solve_pigeon_hole(Pigeons p, Holes h) {
    return solve(PigeonHoleProblem{p, h}.generate());
}

TEST(SAT_PigeonHole_TwoPigeons_OneHole) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{1});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_TwoPigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{2}, Holes{2});
    ASSERT_EQ(res, Result::SAT);
}

TEST(SAT_PigeonHole_ThreePigeons_TwoHoles) {
    auto const res = solve_pigeon_hole(Pigeons{3}, Holes{2});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_NinePigeons_EightHoles) {
    auto const res = solve_pigeon_hole(Pigeons{9}, Holes{8});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_PigeonHole_ElevenPigeons_ElevenHoles) {
    auto const res = solve_pigeon_hole(Pigeons{11}, Holes{11});
    ASSERT_EQ(res, Result::SAT);
}

Literal dimacs_literal(int const lit) {
    assert(lit != 0);
    bool const positive = lit > 0;
    unsigned const var = (positive ? lit : -lit) - 1;
    return Literal{Variable{var}, positive ? Sign::POSITIVE : Sign::NEGATIVE};
}

std::vector<Clause> from_dimacs(std::vector<std::vector<int>> const & dimacs_clauses) {
    std::vector<Clause> clauses;
    clauses.reserve(dimacs_clauses.size());
    for (auto const & clause : dimacs_clauses) {
        if (clause.empty() || clause.back() != 0) {
            throw std::logic_error("Invalid dimacs format");
        }
        std::vector<Literal> literals;
        literals.reserve(clause.size());
        std::ranges::transform(std::span(clause.data(), clause.size() - 1), std::back_inserter(literals), dimacs_literal);
        clauses.emplace_back(std::move(literals));
    }
    return clauses;
}

TEST(SAT_Model_Sat) {
    // Only 1 and -2 satisfy the clauses
    ExternalSolver solver;
    auto const res = solver.check(from_dimacs({{1, 2, 0}, {1, -2, 0}, {-1, -2, 0}}));
    auto const model = solver.get_model();
    ASSERT_EQ(res, Result::SAT);
    EXPECT_EQ(model, (std::vector{dimacs_literal(1), dimacs_literal(-2)}));
}

TEST(SAT_Model_Unsat) {
    ExternalSolver solver;
    auto const res = solver.check(from_dimacs({{1, 0}, {-1, 0}}));
    auto const model = solver.get_model();
    ASSERT_EQ(res, Result::UNSAT);
    EXPECT_EQ(model, std::nullopt);
}

TEST(SAT_ExternalPropagator_CountDecisions) {
struct DecisionCountingPropagator : public ExternalPropagator {
    void notify_new_decision_level() override {
        ++decisions_made;
    }
    std::size_t decisions_made{0};
};
    DecisionCountingPropagator propagator;
    auto const res = solve(from_dimacs({{1,2,0}}), &propagator);
    ASSERT_EQ(res, Result::SAT);
    EXPECT_TRUE(propagator.decisions_made > 0);
}

TEST(SAT_ExternalPropagator_DecisionsFollowSuggestedPolarity) {
    // The propagator suggests the negative polarity for every variable. Propagations assign positive values too, and
    // the solver backtracks often, but every decision must still be negative.
    struct NegativePolarityPropagator : public ExternalPropagator {
        std::optional<Literal> cb_decide_polarity(Variable const v) override { return Literal{v, Sign::NEGATIVE}; }
        void notify_new_decision_level() override { decision_next = true; }
        void notify_assignment(std::vector<Literal> const & lits) override {
            if (decision_next) {
                ++decisions;
                all_decisions_negative = all_decisions_negative and lits.front().is_negated();
                decision_next = false;
            }
        }
        bool decision_next = false;
        std::size_t decisions = 0;
        bool all_decisions_negative = true;
    };
    NegativePolarityPropagator propagator;
    ExternalSolver solver;
    solver.connect_external_propagator(&propagator);
    ASSERT_EQ(solver.check(PigeonHoleProblem{Pigeons{8}, Holes{7}}.generate()), Result::UNSAT);
    EXPECT_TRUE(propagator.decisions > 0);
    ASSERT_TRUE(propagator.all_decisions_negative);
}

TEST(SAT_ExternalPropagator_ForbidPositiveSolutions) {
    struct ForbiddingPropagator : public ExternalPropagator {
        bool cb_check_found_model(const std::vector<Literal> & model) override {
            for (Literal lit : model) {
                if (not lit.is_negated()) {
                    to_forbid.push_back(lit);
                    return false;
                }
            }
            return true;
        }

        bool cb_has_external_clause() override {
            return not to_forbid.empty();
        }
        ExternalClause cb_add_external_clause() override {
            if (to_forbid.empty())
                throw ExternalPropagatorError{"Unexpected call to cb_add_external_clause"};
            Literal const lit = to_forbid.front();
            to_forbid.pop_front();
            return {.literals = {~lit}};
        }

        std::deque<Literal> to_forbid;
    };
    ForbiddingPropagator propagator;
    ExternalSolver solver;
    solver.connect_external_propagator(&propagator);
    auto const res = solver.check(from_dimacs({{1,2,0}}));
    ASSERT_EQ(res, Result::UNSAT);
    // The clauses alone are satisfiable, so only clauses from the propagator, which are in conflict with the model
    // found so far, can make the problem unsatisfiable
    EXPECT_TRUE(solver.statistics().external_clauses > 0);
    EXPECT_TRUE(solver.statistics().conflicts > 0);
}

namespace {
/// A theory of implications between literals. It propagates the conclusion of each implication whose premises are true,
/// explains the propagated literals, and rejects models that violate an implication.
/// It can also make the solver decide the given literals first, and send each lemma once: when its trigger is true,
/// or when a model violates it. It can propagate conclusions that are false, too, and then relies on propagation alone:
/// it does not reject models that violate an implication.
class ImplicationTheory : public ExternalPropagator {
public:
    struct Implication {
        std::vector<Literal> premises;
        Literal conclusion;

        [[nodiscard]] std::vector<Literal> as_clause() const {
            std::vector<Literal> clause;
            std::ranges::transform(premises, std::back_inserter(clause), [](Literal const lit) { return ~lit; });
            clause.push_back(conclusion);
            return clause;
        }
    };
    struct Lemma {
        std::vector<Literal> trigger;
        std::vector<Literal> clause;
    };

    explicit ImplicationTheory(std::vector<Implication> implications, std::vector<Literal> decisions = {},
                               std::vector<Lemma> lemmas = {})
        : implications(std::move(implications)), decisions(std::move(decisions)), lemmas(std::move(lemmas)) {}

    bool propagates_false_conclusions = false;
    bool changes_reasons = false; // Whether a literal can get another reason when the solver asks again
    std::vector<Literal> last_clause; // The clause that it returned last

    void notify_assignment(std::vector<Literal> const & lits) override {
        trail.insert(trail.end(), lits.begin(), lits.end());
    }
    void notify_new_decision_level() override { decision_levels.push_back(trail.size()); }
    void notify_backtrack(std::size_t const level) override {
        if (level >= decision_levels.size()) { return; }
        trail.erase(trail.begin() + static_cast<std::ptrdiff_t>(decision_levels[level]), trail.end());
        decision_levels.resize(level);
    }

    std::optional<Literal> cb_decide() override {
        auto const it = std::ranges::find_if(decisions, [this](Literal const lit) { return not is_assigned(lit); });
        return it == decisions.end() ? std::nullopt : std::optional{*it};
    }
    std::optional<Literal> cb_propagate() override {
        for (auto const & [premises, conclusion] : implications) {
            bool const skipped = propagates_false_conclusions ? is_true(conclusion) : is_assigned(conclusion);
            if (not skipped and all_true(premises)) { return conclusion; }
        }
        return std::nullopt;
    }
    std::vector<Literal> cb_add_reason_clause(Literal const propagated) override {
        // Only premises assigned before the propagated literal explain it.
        // The trail is the part of the solver's trail the theory has been told about, so it may not contain the literal yet.
        std::span const before_propagated{trail.begin(), std::ranges::find(trail, propagated)};
        if (changes_reasons) { std::ranges::rotate(implications, implications.begin() + 1); }
        for (auto const & implication : implications) {
            if (implication.conclusion == propagated and all_in(implication.premises, before_propagated)) {
                return last_clause = implication.as_clause(); // The propagated literal does not have to come first
            }
        }
        throw ExternalPropagatorError("Asked for the reason of a literal the theory did not propagate");
    }
    bool cb_check_found_model(std::vector<Literal> const & model) override {
        for (auto const & implication : implications) {
            // Skipped when false conclusions are propagated, so that a solver that ignores a false propagated literal
            // gives a wrong answer; the check would block the violating model later and hide the bug.
            if (not propagates_false_conclusions and all_in(implication.premises, model)
                and std::ranges::contains(model, ~implication.conclusion)) {
                // Forgettable: the theory rejects every model that violates the implication
                violated.push_back({.literals = implication.as_clause(), .forgettable = true});
                return false;
            }
        }
        auto const lemma = std::ranges::find_if(lemmas, [&](Lemma const & lemma) {
            return std::ranges::all_of(lemma.clause, [&](Literal const lit) { return std::ranges::contains(model, ~lit); });
        });
        if (lemma == lemmas.end()) { return true; }
        violated.push_back({.literals = std::move(lemma->clause)});
        lemmas.erase(lemma);
        return false;
    }
    bool cb_has_external_clause() override { return not violated.empty() or triggered_lemma() != lemmas.end(); }
    ExternalClause cb_add_external_clause() override {
        if (not violated.empty()) {
            auto clause = std::move(violated.back());
            violated.pop_back();
            last_clause = clause.literals;
            return clause;
        }
        auto const lemma = triggered_lemma();
        if (lemma == lemmas.end()) { throw ExternalPropagatorError("Unexpected call to cb_add_external_clause"); }
        last_clause = std::move(lemma->clause);
        lemmas.erase(lemma);
        return {.literals = last_clause};
    }

private:
    [[nodiscard]] static bool all_in(std::span<Literal const> const lits, std::span<Literal const> const assigned) {
        return std::ranges::all_of(lits, [&](Literal const lit) { return std::ranges::contains(assigned, lit); });
    }
    [[nodiscard]] bool all_true(std::span<Literal const> const lits) const { return all_in(lits, trail); }
    [[nodiscard]] bool is_true(Literal const lit) const { return std::ranges::contains(trail, lit); }
    [[nodiscard]] bool is_assigned(Literal const lit) const { return is_true(lit) or is_true(~lit); }
    [[nodiscard]] std::vector<Lemma>::iterator triggered_lemma() {
        return std::ranges::find_if(lemmas, [this](Lemma const & lemma) { return all_true(lemma.trigger); });
    }

    std::vector<Implication> implications;
    std::vector<Literal> decisions;
    std::vector<Lemma> lemmas;
    std::vector<Literal> trail;
    std::vector<std::size_t> decision_levels;
    std::vector<ExternalClause> violated;
};
} // namespace

std::vector<Literal> dimacs_literals(std::vector<int> const & lits) {
    std::vector<Literal> res;
    std::ranges::transform(lits, std::back_inserter(res), dimacs_literal);
    return res;
}

Result solve_with_theory(ImplicationTheory & theory, std::vector<std::vector<int>> const & dimacs_clauses) {
    return solve(from_dimacs(dimacs_clauses), &theory, theory.last_clause);
}

TEST(SAT_ExternalPropagator_PropagationLeadsToConflict) {
    // The clauses force -2, so the theory's implication 1 -> 2 forces -1, and then (1 or 4) forces 4.
    // The theory makes the solver decide 1 first, so that propagating 2 leads to a conflict.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-2, 3, 0}, {-2, -3, 0}, {1, 4, 0}}), Result::SAT);
}

TEST(SAT_ExternalPropagator_PropagationLeadsToConflict_Unsat) {
    // As above, but the clause (1 or -4) makes the problem unsatisfiable, while the clauses alone are satisfiable.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-2, 3, 0}, {-2, -3, 0}, {1, 4, 0}, {1, -4, 0}}), Result::UNSAT);
}

TEST(SAT_ExternalPropagator_ConflictDependsOnPropagation) {
    // 1 forces 3 by a clause and 2 by the theory, and then 4 and -4, so -1 is forced.
    // The conflict depends on both 2 and 3, so to find its cause, the solver needs the theory's reason for 2.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 3, 0}, {-2, -3, 4, 0}, {-2, -3, -4, 0}}), Result::SAT);
}

TEST(SAT_ExternalPropagator_ConflictDependsOnPropagation_Unsat) {
    // As above, but the clauses (1 or 5) and (1 or -5) force 1, so the problem is unsatisfiable,
    // while the clauses alone are satisfiable.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 3, 0}, {-2, -3, 4, 0}, {-2, -3, -4, 0}, {1, 5, 0}, {1, -5, 0}}),
              Result::UNSAT);
}

TEST(SAT_ExternalPropagator_RejectedModelDependsOnPropagation) {
    // 1 forces 3 by a clause and 2 by the theory, which also says 3 -> -2, so -1 is forced.
    // The theory finds the violation of 3 -> -2 only when it checks a model, after the solver has made decisions
    // above the level of 1. The solver then backtracks to that level, and to find the cause of the conflict, it needs
    // the theory's reason for 2.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}, {{dimacs_literal(3)}, dimacs_literal(-2)}},
                             {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 3, 0}, {4, 5, 0}}), Result::SAT);
}

TEST(SAT_ExternalPropagator_RejectedModelDependsOnPropagation_Unsat) {
    // As above, but the clauses (1 or 6) and (1 or -6) force 1, so the problem is unsatisfiable,
    // while the clauses alone are satisfiable.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}, {{dimacs_literal(3)}, dimacs_literal(-2)}},
                             {dimacs_literal(1)});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 3, 0}, {4, 5, 0}, {1, 6, 0}, {1, -6, 0}}), Result::UNSAT);
}

TEST(SAT_ExternalPropagator_PropagatesFalseLiteral) {
    // The theory makes the solver decide -2, so the clause (1 or 2) forces 1, and the theory then propagates 2
    // from 1 -> 2 while 2 is false: a conflict.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(-2)});
    theory.propagates_false_conclusions = true;
    ASSERT_EQ(solve_with_theory(theory, {{1, 2, 0}}), Result::SAT);
}

TEST(SAT_ExternalPropagator_PropagatesFalseLiteral_Unsat) {
    // As above, but the clauses (-2 or 3) and (-2 or -3) force -2, so the problem is unsatisfiable,
    // while the clauses alone are satisfiable.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(-2)});
    theory.propagates_false_conclusions = true;
    ASSERT_EQ(solve_with_theory(theory, {{1, 2, 0}, {-2, 3, 0}, {-2, -3, 0}}), Result::UNSAT);
}

TEST(SAT_ExternalPropagator_PropagatesLiteralFalseBeforePremise) {
    // The theory makes the solver decide -2 and then 1, and propagates 2 from 1 -> 2 while 2 is false from the lower
    // level. Its reason (-1 or 2) then forces -1 at that level, and the clause (1 or 2 or 3) forces 3.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, dimacs_literals({-2, 1}));
    theory.propagates_false_conclusions = true;
    ASSERT_EQ(solve_with_theory(theory, {{1, 2, 3, 0}}), Result::SAT);
}

TEST(SAT_ExternalPropagator_PropagatesLiteralFalseBeforePremise_Unsat) {
    // As above, but the clauses force 1 and -2, so the problem is unsatisfiable,
    // while the clauses alone are satisfiable.
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, dimacs_literals({-2, 1}));
    theory.propagates_false_conclusions = true;
    ASSERT_EQ(solve_with_theory(theory, {{1, 3, 0}, {1, -3, 0}, {-2, 4, 0}, {-2, -4, 0}}), Result::UNSAT);
}

TEST(SAT_ExternalPropagator_LemmaForcesLiteral) {
    // The clauses force -1, -2 and -3, so the lemma (1 or 2 or 3) makes the problem unsatisfiable.
    // The theory makes the solver decide -1 and -2, then sends the lemma once, which then forces 3.
    ImplicationTheory theory({}, dimacs_literals({-1, -2, -3}), {{dimacs_literals({-1, -2}), dimacs_literals({1, 2, 3})}});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 4, 0}, {-1, -4, 0}, {-2, 5, 0}, {-2, -5, 0}, {-3, 6, 0}, {-3, -6, 0}}),
              Result::UNSAT);
}

TEST(SAT_ExternalPropagator_SatisfiedLemmaBecomesFalse) {
    // The clauses force -1 and -2, so the lemmas (1 or 2 or 3) and (2 or -3) make the problem unsatisfiable.
    // The theory makes the solver decide -1, -2 and 3, then sends both lemmas once: the first is satisfied by 3,
    // the second is false and makes the solver backtrack and assign -3, which falsifies the first.
    ImplicationTheory theory({}, dimacs_literals({-1, -2, 3}),
                             {{dimacs_literals({-1, -2, 3}), dimacs_literals({1, 2, 3})},
                              {dimacs_literals({-1, -2, 3}), dimacs_literals({2, -3})}});
    ASSERT_EQ(solve_with_theory(theory, {{-1, 4, 0}, {-1, -4, 0}, {-2, 5, 0}, {-2, -5, 0}}), Result::UNSAT);
}

TEST(SAT_ExternalPropagator_FalseLemmaIsKept) {
    // The clauses force -1, -3 and -4, so the lemma (1 or 3 or 4) makes the problem unsatisfiable.
    // The theory makes the solver decide -1 and -2, which forces -3 and -4, and sends the lemma once, when it is false.
    // The solver learns (1 or 2) from it and backtracks. It must keep the lemma: when the theory then makes it decide -3,
    // the lemma forces 4.
    ImplicationTheory theory({}, dimacs_literals({-1, -2, -3, -4}),
                             {{dimacs_literals({-1, -3, -4}), dimacs_literals({1, 3, 4})}});
    ASSERT_EQ(solve_with_theory(theory, {{2, -3, 0}, {2, -4, 0}, {-1, 5, 0}, {-1, -5, 0}, {-3, 6, 0}, {-3, -6, 0},
                                         {-4, 7, 0}, {-4, -7, 0}}),
              Result::UNSAT);
}

TEST(SAT_LearntClause_KeepsNeededLiterals) {
    // The solver decides 1 and 2, which force 3, and then 4, which leads to a conflict that depends on 2, 3 and 4.
    // The clause learnt from it needs -3, since 2 alone does not force 3: every model has 2, -3 and 4.
    ImplicationTheory theory({}, dimacs_literals({1, 2, 4}));
    ASSERT_EQ(solve_with_theory(theory, {{-1, -2, 3, 0}, {-2, -3, -4, 5, 0}, {-2, -3, -4, -5, 0}, {2, 6, 0}, {2, -6, 0},
                                         {4, 7, 0}, {4, -7, 0}}),
              Result::SAT);
}

TEST(SAT_LearntClause_LongImplicationChain) {
    // The solver decides 1, which forces 2, 3, ..., n, and then y, which leads to a conflict that depends on n and y.
    // The clause learnt from it needs both: every model has y, and so not n.
    int const n = 100'000;
    int const y = n + 1;
    std::vector<std::vector<int>> clauses{{-n, -y, n + 2, 0}, {-n, -y, -(n + 2), 0}, {y, n + 3, 0}, {y, -(n + 3), 0}};
    for (int i = 1; i < n; ++i) { clauses.push_back({-i, i + 1, 0}); }
    ImplicationTheory theory({}, dimacs_literals({1, y}));
    ASSERT_EQ(solve_with_theory(theory, clauses), Result::SAT);
}

// In the following tests, solve() checks the proof

TEST(SAT_Proof_ConflictWhileAddingInput) {
    auto const res = solve(from_dimacs({{1, 0}, {-1, 0}, {2, 3, 0}}));
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_EmptyInputClause) {
    auto const res = solve(from_dimacs({{1, 2, 0}, {0}, {3, 0}}));
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_ShortenedInputClause) {
    // 1 is known when the clause (-1 or 2 or 3) is added
    auto const res = solve(from_dimacs({{1, 0}, {-1, 2, 3, 0}, {-2, 3, 0}, {2, -3, 0}, {-2, -3, 0}}));
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_RepeatedLiteralsInInput) {
    auto const res = solve(from_dimacs({{1, 1, 0}, {-1, 2, 2, 3, 0}, {2, -3, 2, 0}, {-2, 3, 3, 0}, {-2, -3, -2, 0}}));
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_Tautology) {
    auto const res = solve(from_dimacs({{1, -1, 2, 0}, {1, 2, 0}, {1, -2, 0}, {-1, 2, 0}, {-1, -2, 0}}));
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_UnitLemma) {
    // The theory makes the solver decide 3 and then sends the lemma -1, while the clauses force 1
    ImplicationTheory theory({}, dimacs_literals({3}), {{dimacs_literals({3}), dimacs_literals({-1})}});
    auto const res = solve_with_theory(theory, {{1, 2, 0}, {1, -2, 0}, {3, 4, 0}});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_RepeatedLiteralsInLemma) {
    // The clauses force -1. The lemma becomes a unit clause only without the repeated literal.
    ImplicationTheory theory({}, {}, {{{}, dimacs_literals({1, 1})}});
    auto const res = solve_with_theory(theory, {{-1, 3, 0}, {-1, -3, 0}});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_PropagationFromTheoryWithoutDecisions) {
    // 1 forces 2 and then 3 by the theory, before the solver makes a decision
    ImplicationTheory theory({{dimacs_literals({1}), dimacs_literal(2)}, {dimacs_literals({1, 2}), dimacs_literal(3)}});
    auto const res = solve_with_theory(theory, {{1, 0}, {-2, -3, 4, 0}, {-3, -4, 0}});
    ASSERT_EQ(res, Result::UNSAT);
}

TEST(SAT_Proof_TheoryChangesReason) {
    // The solver decides 2 and then 1, which forces 5 and 6. The theory then propagates 3, which leads to a conflict.
    // 3 has two reasons, and they lead to different learnt clauses: only one of them contains -2.
    std::vector<ImplicationTheory::Implication> const implications{{dimacs_literals({2, 6}), dimacs_literal(3)},
                                                                   {dimacs_literals({1}), dimacs_literal(3)}};
    ImplicationTheory theory(implications, dimacs_literals({2, 1}));
    theory.changes_reasons = true;
    auto const res = solve_with_theory(theory, {{-1, 5, 0}, {-1, 6, 0}, {-3, -5, 4, 0}, {-3, -5, -4, 0}});
    ASSERT_EQ(res, Result::SAT);
}

TEST(SAT_Proof_DeletedClause) {
    // The solver deletes the first clause, because it is satisfied without decisions. solve() checks only the deletions
    // that are reported, not that there are any.
    struct DeletionListener : public ProofListener {
        void notify_deleted(step_t, std::span<Literal const>) override { is_notified = true; }
        bool is_notified = false;
    };
    DeletionListener listener;
    ExternalSolver solver;
    solver.connect_proof_listener(listener);
    auto const res = solver.check(from_dimacs({{1, 2, 0}, {2, 3, 0}, {1, 0}}));
    ASSERT_EQ(res, Result::SAT);
    ASSERT_TRUE(listener.is_notified);
}

TEST(SAT_Proof_DoesNotChangeSearch) {
    // Only the theory knows every third clause with two literals. For the proof, the solver asks it for more reasons.
    std::vector<Clause> clauses;
    std::vector<ImplicationTheory::Implication> implications;
    std::size_t short_clauses = 0;
    for (auto const & clause : PigeonHoleProblem{Pigeons{7}, Holes{6}}.generate()) {
        if (clause.size() == 2 and ++short_clauses % 3 == 0) {
            implications.push_back({{~clause[0]}, clause[1]});
        } else {
            clauses.push_back(clause);
        }
    }
    auto const statistics = [&](std::span<ProofListener * const> const listeners) {
        ImplicationTheory theory(implications);
        theory.propagates_false_conclusions = true;
        ExternalSolver solver;
        solver.connect_external_propagator(&theory);
        for (auto * const listener : listeners) { solver.connect_proof_listener(*listener); }
        solver.check(clauses);
        return solver.statistics();
    };
    ProofListener listener;
    ProofListener * const listeners[] = {&listener, &listener};
    auto const without_listeners = statistics({});
    auto const with_listeners = statistics(listeners);
    ASSERT_TRUE(without_listeners.conflicts > 0 and without_listeners.external_propagations > 0);
    ASSERT_TRUE(with_listeners == without_listeners);
}

TEST(SAT_RandomFormulas) {
    // Random clauses, and random implications and lemmas that only the theory knows, compared with brute force.
    // solve_with_theory also checks the models and the proofs.
    int const var_count = 10;
    std::mt19937 rng{1};
    auto const random_below = [&](int const n) { return std::uniform_int_distribution{0, n - 1}(rng); };
    auto const random_literal = [&] { return (1 + random_below(var_count)) * (random_below(2) == 0 ? 1 : -1); };
    auto const random_literals = [&](int const count) {
        std::vector<int> literals;
        for (int i = 0; i < count; ++i) { literals.push_back(random_literal()); }
        return literals;
    };
    // Can repeat a literal or be a tautology. Unit clauses are rare, because with many of them, the solver needs no search.
    auto const random_clause = [&](int const size) { return random_literals(random_below(100) == 0 ? 1 : size); };
    std::vector<int> all_variables{-1}; // A tautology, so that the solver knows the variables of all lemmas
    for (int var = 1; var <= var_count; ++var) { all_variables.push_back(var); }
    for (int formula = 0; formula < 3000; ++formula) {
        std::vector<std::vector<int>> clauses{all_variables};
        for (int i = 30 + random_below(20); i > 0; --i) { clauses.push_back(random_clause(3)); }
        auto all_clauses = clauses;
        std::vector<ImplicationTheory::Implication> implications;
        for (int i = random_below(8); i > 0; --i) {
            auto clause = random_clause(2 + random_below(2));
            all_clauses.push_back(clause);
            int const conclusion = clause.back();
            clause.pop_back();
            std::ranges::transform(clause, clause.begin(), std::negate{});
            implications.push_back({dimacs_literals(clause), dimacs_literal(conclusion)});
        }
        std::vector<ImplicationTheory::Lemma> lemmas;
        for (int i = random_below(8); i > 0; --i) {
            auto const clause = random_clause(3);
            all_clauses.push_back(clause);
            lemmas.push_back({dimacs_literals(random_literals(random_below(4))), dimacs_literals(clause)});
        }
        auto const is_model = [&](int const values) { // Bit i is the value of variable i + 1
            return std::ranges::all_of(all_clauses, [&](auto const & clause) {
                return std::ranges::any_of(clause, [&](int const lit) {
                    return ((values >> (std::abs(lit) - 1)) & 1) == (lit > 0 ? 1 : 0);
                });
            });
        };
        bool const satisfiable = std::ranges::any_of(std::views::iota(0, 1 << var_count), is_model);
        for (auto & clause : clauses) { clause.push_back(0); }
        ImplicationTheory theory(implications, {}, lemmas);
        theory.propagates_false_conclusions = random_below(2) == 0;
        auto const res = solve_with_theory(theory, clauses);
        ASSERT_EQ(res, satisfiable ? Result::SAT : Result::UNSAT);
    }
}

TEST(SAT_Statistics_ExternalPropagations) {
    // The theory makes the solver decide 1, and only the theory's implication 1 -> 2 can assign 2
    ImplicationTheory theory({{{dimacs_literal(1)}, dimacs_literal(2)}}, {dimacs_literal(1)});
    ExternalSolver solver;
    solver.connect_external_propagator(&theory);
    ASSERT_EQ(solver.check(from_dimacs({{1, 3, 0}})), Result::SAT);
    EXPECT_TRUE(solver.statistics().external_propagations > 0);
}

TEST(SAT_Statistics_PigeonHole) {
    // Unit propagation alone cannot refute the pigeonhole problem, so the solver must search
    ExternalSolver solver;
    auto const res = solver.check(PigeonHoleProblem{Pigeons{3}, Holes{2}}.generate());
    ASSERT_EQ(res, Result::UNSAT);
    auto const & stats = solver.statistics();
    EXPECT_TRUE(stats.decisions > 0);
    EXPECT_TRUE(stats.propagations > 0);
    EXPECT_TRUE(stats.conflicts > 0);
    EXPECT_TRUE(stats.learnt_literals > 0);
}

