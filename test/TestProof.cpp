#include "TestFramework.hpp"

#include <numbers/Rationals.hpp>
#include <smt/Proof.hpp>
#include <smt/Result.hpp>
#include <smt/cdcl/CDCL.hpp>
#include <terms/TermManager.hpp>
#include <terms/TermTypes.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <random>
#include <ranges>
#include <set>
#include <variant>
#include <vector>

using namespace samet::terms;
using samet::Rational;
using samet::smt::Proof;
using samet::smt::Result;
using samet::smt::cdcl::CDCL;

namespace {
using Clause = std::set<term_t>;

Clause clause_of(Proof::Step const & step) {
    return std::visit([](auto const & s) { return s.clause | std::ranges::to<std::set>(); }, step);
}

/// Whether the clause is the formula; if that is false, the clause is empty
bool is_clause_for(TermManager const & tm, std::vector<term_t> const & clause, term_t const formula) {
    return formula == tm.get_false_term() ? clause.empty() : clause.size() == 1 and clause[0] == formula;
}

/// The clauses that together say what the term means
std::vector<Clause> defining_clauses(TermManager & tm, term_t const t) {
    auto const args = tm.get_args(t) | std::ranges::to<std::vector>();
    switch (tm.get_kind(t)) {
        case Kind::OR_TERM: {
            std::vector<Clause> clauses{args | std::ranges::to<std::set>()};
            clauses[0].insert(opposite_term(t));
            for (term_t const arg : args) { clauses.push_back({t, opposite_term(arg)}); }
            return clauses;
        }
        case Kind::ITE_TERM:
            return {{opposite_term(args[0]), tm.mk_arithmetic_leq(t, args[1])},
                    {opposite_term(args[0]), tm.mk_arithmetic_geq(t, args[1])},
                    {args[0], tm.mk_arithmetic_leq(t, args[2])},
                    {args[0], tm.mk_arithmetic_geq(t, args[2])}};
        case Kind::ARITH_EQ_ATOM:
        case Kind::ARITH_BINARY_EQ_ATOM: {
            term_t const rhs = args.size() == 2 ? args[1] : tm.mk_rational_constant(0);
            term_t const leq = tm.mk_arithmetic_leq(args[0], rhs);
            term_t const geq = tm.mk_arithmetic_geq(args[0], rhs);
            return {{opposite_term(t), leq}, {opposite_term(t), geq}, {t, opposite_term(leq), opposite_term(geq)}};
        }
        default:
            return {};
    }
}

/// Whether the negated literals, multiplied by the coefficients, add up to a contradiction.
/// Each atom is a term p >= 0, so its negation is -p > 0.
bool is_farkas_lemma(TermManager & tm, std::vector<term_t> const & clause, std::vector<Rational> const & coefficients) {
    if (coefficients.size() != clause.size() or not std::ranges::all_of(coefficients, samet::is_positive)) {
        return false;
    }
    term_t const zero = tm.mk_rational_constant(0);
    term_t sum = zero;
    bool is_strict = false;
    for (std::size_t i = 0; i < clause.size(); ++i) {
        if (tm.get_kind(clause[i]) != Kind::ARITH_GE_ATOM) { return false; }
        bool const is_atom = not is_negated(clause[i]);
        term_t const factor = tm.mk_rational_constant(is_atom ? -coefficients[i] : coefficients[i]);
        sum = tm.mk_arithmetic_plus(sum, tm.mk_arithmetic_times(factor, tm.get_args(clause[i])[0]));
        is_strict |= is_atom;
    }
    return (is_strict ? tm.mk_arithmetic_gt(sum, zero) : tm.mk_arithmetic_geq(sum, zero)) == tm.get_false_term();
}

/// Whether the clause of the step is what its antecedents give, with one pivot in each resolution
bool is_resolvent(Proof const & proof, std::size_t const step, std::vector<std::size_t> const & antecedents) {
    if (antecedents.empty() or std::ranges::max(antecedents) >= step) { return false; }
    auto resolvent = clause_of(proof.steps[antecedents[0]]);
    for (std::size_t const antecedent : antecedents | std::views::drop(1)) {
        auto other = clause_of(proof.steps[antecedent]);
        auto const is_pivot = [&](term_t const l) { return resolvent.contains(opposite_term(l)); };
        if (std::ranges::count_if(other, is_pivot) != 1) { return false; }
        auto const pivot = std::ranges::find_if(other, is_pivot);
        resolvent.erase(opposite_term(*pivot));
        other.erase(pivot);
        resolvent.merge(other);
    }
    return resolvent == clause_of(proof.steps[step]);
}

/// Random formulas over a few variables, with ORs, inequalities, equalities and ites
class RandomFormulas {
public:
    RandomFormulas(TermManager & tm, std::mt19937 & rng) : tm(tm), rng(rng) {
        for (int i = 0; i < 3; ++i) {
            booleans.push_back(tm.mk_boolean_uninterpreted_constant());
            reals.push_back(tm.mk_uninterpreted_constant(type_t::real_type()));
        }
        booleans.push_back(tm.get_false_term());
    }

    [[nodiscard]] term_t formula(int const depth) {
        switch (depth == 0 ? 0 : between(1, 5)) {
            case 0:
                return any_of(booleans);
            case 1:
                return tm.mk_arithmetic_geq(any_of(reals), constant());
            case 2:
                return tm.mk_arithmetic_geq(sum(depth - 1), constant());
            case 3:
                return tm.mk_arithmetic_eq(sum(depth - 1), constant());
            default: // Consists of ORs and negations, like all Boolean operators
                return tm.mk_iff(formula(depth - 1), formula(depth - 1));
        }
    }
private:
    int between(int const min, int const max) { return std::uniform_int_distribution{min, max}(rng); }

    term_t constant() { return tm.mk_rational_constant(between(-3, 3)); }

    term_t any_of(std::vector<term_t> const & terms) { return terms[between(0, static_cast<int>(terms.size()) - 1)]; }

    term_t sum(int const depth) {
        term_t result = tm.mk_rational_constant(0);
        for (term_t const x : reals) {
            term_t const summand = between(0, 3) == 0 ? tm.mk_ite(formula(depth), x, constant()) : x;
            term_t const factor = tm.mk_rational_constant(between(-2, 2));
            result = tm.mk_arithmetic_plus(result, tm.mk_arithmetic_times(factor, summand));
        }
        return result;
    }

    TermManager & tm;
    std::mt19937 & rng;
    std::vector<term_t> booleans;
    std::vector<term_t> reals;
};
} // namespace

TEST(SMT_Proof_RandomFormulas) {
    std::mt19937 rng{1};
    std::set<Kind> defined_kinds;
    bool has_other_coefficients_than_one = false;
    for (int problem = 0; problem < 200; ++problem) {
        TermManager tm;
        RandomFormulas random{tm, rng};
        std::vector<term_t> formulas;
        auto result = Result::SAT;
        std::optional<Proof> proof;
        while (result == Result::SAT) {
            for (int i = 0; i < 3; ++i) { formulas.push_back(random.formula(3)); }
            CDCL cdcl(tm, {.validate_model = true, .produce_proof = true});
            result = cdcl.check_sat(formulas);
            proof = cdcl.get_proof();
            EXPECT_EQ(proof.has_value(), result == Result::UNSAT);
        }
        ASSERT_TRUE(proof.has_value() and not proof->steps.empty());

        std::set<std::size_t> used;
        for (std::size_t i = 0; i < proof->steps.size(); ++i) {
            auto const & step = proof->steps[i];
            bool is_correct = false;
            if (auto const * const resolution = std::get_if<Proof::ResolutionStep>(&step)) {
                is_correct = is_resolvent(*proof, i, resolution->antecedents);
                used.insert(resolution->antecedents.begin(), resolution->antecedents.end());
            } else {
                auto const & [clause, origin] = std::get<Proof::InputClause>(step);
                if (auto const * const assertion = std::get_if<Proof::Assertion>(&origin)) {
                    is_correct = assertion->index < formulas.size() and
                                 is_clause_for(tm, clause, formulas[assertion->index]);
                } else if (auto const * const definition = std::get_if<Proof::Definition>(&origin)) {
                    is_correct = std::ranges::contains(defining_clauses(tm, definition->term), clause_of(step));
                    defined_kinds.insert(tm.get_kind(definition->term));
                } else {
                    auto const & coefficients = std::get<Proof::Farkas>(origin).coefficients;
                    is_correct = is_farkas_lemma(tm, clause, coefficients);
                    has_other_coefficients_than_one |= not std::ranges::all_of(coefficients, samet::is_one);
                }
            }
            EXPECT_TRUE(is_correct);
        }
        EXPECT_TRUE(clause_of(proof->steps.back()).empty());
        EXPECT_EQ(used.size(), proof->steps.size() - 1); // All steps but the last are used
    }
    // The formulas reach all kinds of definitions, and lemmas for which the coefficients matter
    std::set const expected_kinds{Kind::OR_TERM, Kind::ITE_TERM, Kind::ARITH_EQ_ATOM, Kind::ARITH_BINARY_EQ_ATOM};
    EXPECT_TRUE(defined_kinds == expected_kinds);
    EXPECT_TRUE(has_other_coefficients_than_one);
}

TEST(SMT_Proof_OnlyAfterUnsatAndIfRequested) {
    TermManager tm;
    term_t const b = tm.mk_boolean_uninterpreted_constant();
    CDCL with_proof(tm, {.produce_proof = true});
    auto const proof_before_check = with_proof.get_proof();
    CDCL without_proof(tm);
    auto const unsat = without_proof.check_sat({b, tm.mk_not(b)});
    auto const proof_not_requested = without_proof.get_proof();
    EXPECT_FALSE(proof_before_check.has_value());
    EXPECT_EQ(unsat, Result::UNSAT);
    EXPECT_FALSE(proof_not_requested.has_value());
}
