#include <frontend/smt/AletheNormalForms.hpp>

#include <frontend/smt/AletheArithmetic.hpp>
#include <terms/TermTypes.hpp>
#include <terms/TermVisitor.hpp>
#include <utils/Macros.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <ostream>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace samet::frontend::smt {

using namespace samet::terms;

namespace {
/// Collects the visited terms, including atoms, that the rule la_generic reads in the same way as TermManager
class LinearTerms : public DefaultVisitorConfig {
public:
    LinearTerms(AletheTermWriter const & term_writer, TermManager const & tm) : term_writer(term_writer), tm(tm) {}

    void visit(term_t const term) override {
        auto const op = operator_of(term);
        auto const args = tm.get_args(term);
        bool const has_linear_args = std::ranges::all_of(args, [this](term_t const arg) { return contains(arg); });
        // The operator is empty for variables, numbers, and terms that are their own normal forms
        if (op.empty() or (has_linear_args and can_read(op, args))) { linear_terms.insert(positive_term(term)); }
    }

    [[nodiscard]] bool contains(term_t const term) const { return linear_terms.contains(positive_term(term)); }

    /// Whether la_generic reads this operator if it can read the arguments
    [[nodiscard]] bool can_read(std::string const & op, std::span<term_t const> const args) const {
        if (op == "+" or op == "-") { return true; }
        if (args.size() != 2) { return false; }
        if (op == "*") { return is_number(args[0]) or is_number(args[1]); }
        if (op == "/") { return is_constant(args[0]) and is_constant(args[1]); }
        bool const is_comparison = op == "<" or op == "<=" or op == ">" or op == ">=" or op == "=";
        return is_comparison and tm.get_type(args[0]) == type_t::real_type();
    }
private:
    /// Empty if the term is not an application as written
    [[nodiscard]] std::string operator_of(term_t const term) const {
        return tm.get_kind(term) == Kind::APP_TERM ? term_writer.text(tm.get_fnc_symbol(term)) : "";
    }

    /// Whether the term is a constant or a fraction, such as 2.0, (- 2.0), (/ (- 2.0) 3.0) or (- (/ 2.0 3.0))
    [[nodiscard]] bool is_number(term_t const term) const {
        term_t const fraction = without_minus(term);
        return is_constant(term) or (operator_of(fraction) == "/" and can_read("/", tm.get_args(fraction)));
    }

    /// Whether the term is a constant such as 2.0 or (- 2.0)
    [[nodiscard]] bool is_constant(term_t const term) const { return tm.is_arithmetic_constant(without_minus(term)); }

    [[nodiscard]] term_t without_minus(term_t const term) const {
        auto const args = tm.get_args(term);
        return operator_of(term) == "-" and args.size() == 1 ? args[0] : term;
    }

    AletheTermWriter const & term_writer;
    TermManager const & tm;
    std::unordered_set<term_t> linear_terms;
};

using Literals = std::vector<term_t>;

/// A rule of Alethe that gives (cl (not o) literals) for a formula o. The literals are terms as written or their
/// negations.
struct Axiom {
    std::string rule;
    Literals literals;
};

/// The literals that a step has besides (not o)
struct DerivedClause {
    std::string step;
    std::set<term_t> literals;
};

/// The derivation of (cl (not o) n) for one formula o that is not an atom
class Derivation {
public:
    Derivation(AletheTermWriter const &, TermManager const &, OriginalTerms const &, term_t formula);

    [[nodiscard]] std::string text() const;
    /// The arguments whose steps this derivation uses
    [[nodiscard]] Literals const & used_arguments() const { return arguments; }
private:
    void derive();
    /// The axioms that say what the operator of the formula means; none if there is no derivation for it yet
    [[nodiscard]] std::vector<Axiom> axioms() const;
    /// The axioms that are needed to derive the normal form
    [[nodiscard]] std::vector<Axiom> select(std::vector<Axiom> const & axioms) const;
    /// Derives the clause of the axiom with the normal forms of its literals
    DerivedClause derive_with_normal_forms(Axiom const &);
    /// The normal form of an ite, = or xor without simplifications is an AND of two ORs or an OR of two ANDs. This
    /// derives them, one from each clause.
    std::vector<DerivedClause> derive_parts(DerivedClause const & first, DerivedClause const & second);
    /// Resolves the clauses in this order. If the term is not a constant or one of their literals, it is a new OR or
    /// AND, which then replaces its arguments in the result.
    DerivedClause derive_term(term_t term, std::vector<DerivedClause> clauses);
    /// Resolves the clauses in this order
    DerivedClause add_resolution(std::vector<DerivedClause> const & clauses);
    DerivedClause add_clause(std::set<term_t> const & literals, std::string const & rule);
    std::string add_step(std::string const & literals, std::string const & rule);

    [[nodiscard]] std::set<term_t> without_false(std::set<term_t> literals) const;

    struct Step {
        std::string name;
        std::string literals;
        std::string rule;
    };

    AletheTermWriter const & term_writer;
    TermManager const & tm;
    OriginalTerms const & original_terms;
    term_t const formula;
    term_t const not_formula;
    term_t const normal_form;
    std::vector<Step> steps; // The last one is the step for the formula
    Literals arguments;
};

Derivation::Derivation(AletheTermWriter const & term_writer, TermManager const & tm,
                       OriginalTerms const & original_terms, term_t const formula)
    : term_writer(term_writer), tm(tm), original_terms(original_terms), formula(formula),
      not_formula(opposite_term(formula)), normal_form(original_terms.normal_form(formula)) {
    VERIFY(formula == original_terms.without_not(formula) and formula != normal_form);
    derive();
    steps.back().name = normal_form_step(formula);
}

std::string Derivation::text() const {
    std::string result;
    for (auto const & [name, literals, rule] : steps) { result += alethe_step(name, literals, rule); }
    return result;
}

void Derivation::derive() {
    auto const axioms = this->axioms();
    if (axioms.empty()) {
        add_clause(without_false({normal_form}), "hole");
        return;
    }
    std::vector<DerivedClause> clauses;
    for (Axiom const & axiom : select(axioms)) { clauses.push_back(derive_with_normal_forms(axiom)); }
    // For (or c e) and (not c), the resolution must end with (not c), because the other clause adds c
    auto const size_of = [](DerivedClause const & clause) { return clause.literals.size(); };
    std::ranges::sort(clauses, std::greater{}, size_of);
    // Without simplifications, an ite, = or xor has two clauses with two literals. So does (ite c t t), which is t.
    if (clauses.size() == 2 and size_of(clauses[1]) == 2 and not clauses[1].literals.contains(normal_form)) {
        clauses = derive_parts(clauses[0], clauses[1]);
    }
    auto const literals = derive_term(normal_form, clauses).literals;
    bool const is_false = normal_form == tm.get_false_term();
    VERIFY(is_false ? literals.empty() : literals.size() == 1 and literals.contains(normal_form));
}

std::vector<Axiom> Derivation::axioms() const {
    term_t const original = positive_term(formula);
    VERIFY(tm.get_kind(original) == Kind::APP_TERM); // Any other term is its own normal form
    auto const op = term_writer.text(tm.get_fnc_symbol(original));
    Literals const args(std::from_range, tm.get_args(original));
    Literals const not_args(std::from_range, args | std::views::transform(opposite_term));
    bool const is_binary = args.size() == 2;
    bool const is_implies = op == "=>" and is_binary;
    bool const is_xor = op == "xor" and is_binary;
    bool const is_iff = op == "=" and is_binary and tm.get_type(args[0]) == type_t::bool_type();
    auto const for_each_arg = [](std::string_view const rule, Literals const & literals) {
        std::vector<Axiom> axioms;
        for (std::size_t i = 0; i < literals.size(); ++i) {
            axioms.push_back({std::format("{} :args ({})", rule, i), {literals[i]}});
        }
        return axioms;
    };
    if (not is_negated(formula)) {
        if (op == "false") { return {{"false", {}}}; }
        if (op == "or") { return {{"or_pos", args}}; }
        if (op == "and") { return for_each_arg("and_pos", args); }
        if (is_implies) { return {{"implies_pos", {not_args[0], args[1]}}}; }
        if (op == "ite") { return {{"ite_pos1", {args[0], args[2]}}, {"ite_pos2", {not_args[0], args[1]}}}; }
        if (is_xor) { return {{"xor_pos1", {args[0], args[1]}}, {"xor_pos2", {not_args[0], not_args[1]}}}; }
        if (is_iff) { return {{"equiv_pos1", {args[0], not_args[1]}}, {"equiv_pos2", {not_args[0], args[1]}}}; }
    } else {
        if (op == "true") { return {{"true", {}}}; }
        if (op == "or") { return for_each_arg("or_neg", not_args); }
        if (op == "and") { return {{"and_neg", not_args}}; }
        if (is_implies) { return {{"implies_neg1", {args[0]}}, {"implies_neg2", {not_args[1]}}}; }
        if (op == "ite") { return {{"ite_neg1", {args[0], not_args[2]}}, {"ite_neg2", {not_args[0], not_args[1]}}}; }
        if (is_xor) { return {{"xor_neg1", {args[0], not_args[1]}}, {"xor_neg2", {not_args[0], args[1]}}}; }
        if (is_iff) { return {{"equiv_neg1", {not_args[0], not_args[1]}}, {"equiv_neg2", {args[0], args[1]}}}; }
    }
    return {};
}

std::vector<Axiom> Derivation::select(std::vector<Axiom> const & axioms) const {
    std::map<std::set<term_t>, Axiom> needed; // By the normal forms of the literals
    for (Axiom const & axiom : axioms) {
        std::set<term_t> literals;
        for (term_t const literal : axiom.literals) { literals.insert(original_terms.normal_form(literal)); }
        literals.erase(tm.get_false_term());
        auto const has_opposite = [&](term_t const literal) { return literals.contains(opposite_term(literal)); };
        if (literals.contains(tm.get_true_term()) or std::ranges::any_of(literals, has_opposite)) { continue; }
        // If the formula is false, one axiom without literals or two with opposite literals are enough
        if (literals.empty()) { return {axiom}; }
        if (literals.size() == 1) {
            auto const opposite = needed.find({opposite_term(*literals.begin())});
            if (opposite != needed.end()) { return {opposite->second, axiom}; }
        }
        needed.emplace(literals, axiom);
    }
    return {std::from_range, needed | std::views::values};
}

DerivedClause Derivation::derive_with_normal_forms(Axiom const & axiom) {
    std::set<term_t> literals;
    for (term_t const literal : axiom.literals) { literals.insert(original_terms.without_not(literal)); }
    Literals clause{not_formula};
    clause.append_range(axiom.literals);
    std::vector<DerivedClause> clauses{{add_step(term_writer.text(clause), axiom.rule), literals}};
    for (term_t const argument : literals) {
        term_t const argument_normal_form = original_terms.normal_form(argument);
        if (argument == argument_normal_form) { continue; }
        arguments.push_back(argument);
        clauses.push_back({normal_form_step(argument), without_false({opposite_term(argument), argument_normal_form})});
    }
    return add_resolution(clauses);
}

std::vector<DerivedClause> Derivation::derive_parts(DerivedClause const & first, DerivedClause const & second) {
    Literals parts(std::from_range, tm.get_args(normal_form));
    VERIFY(parts.size() == 2);
    if (is_negated(normal_form)) { parts = {opposite_term(parts[0]), opposite_term(parts[1])}; }
    auto const is_in_first = [&](term_t const literal) { return first.literals.contains(literal); };
    if (std::ranges::none_of(tm.get_args(parts[0]), is_in_first)) { std::swap(parts[0], parts[1]); }
    return {derive_term(parts[0], {first}), derive_term(parts[1], {second})};
}

DerivedClause Derivation::derive_term(term_t const term, std::vector<DerivedClause> clauses) {
    bool const is_literal =
        std::ranges::any_of(clauses, [&](DerivedClause const & clause) { return clause.literals.contains(term); });
    if (tm.get_kind(term) != Kind::OR_TERM or is_literal) { return add_resolution(clauses); }
    auto const args = tm.get_args(term);
    if (is_negated(term)) {
        Literals or_pos{term};
        or_pos.append_range(args);
        clauses.insert(clauses.begin(), {add_step(term_writer.text(or_pos), "or_pos"), {or_pos.begin(), or_pos.end()}});
    } else {
        for (std::size_t i = 0; i < args.size(); ++i) {
            // For an argument (not a), the rule needs (not (not a)), which is a in the clause
            auto const or_neg = std::format("{} (not {})", term_writer.text(term), term_writer.text(args[i]));
            clauses.push_back({add_step(or_neg, std::format("or_neg :args ({})", i)), {term, opposite_term(args[i])}});
        }
    }
    return add_resolution(clauses);
}

DerivedClause Derivation::add_resolution(std::vector<DerivedClause> const & clauses) {
    VERIFY(not clauses.empty());
    if (clauses.size() == 1) { return clauses.front(); }
    auto literals = clauses.front().literals;
    for (DerivedClause const & clause : clauses | std::views::drop(1)) {
        auto const pivot = std::ranges::find_if(
            clause.literals, [&](term_t const literal) { return literals.contains(opposite_term(literal)); });
        VERIFY(pivot != clause.literals.end());
        literals.erase(opposite_term(*pivot));
        for (term_t const literal : clause.literals) {
            if (literal != *pivot) { literals.insert(literal); }
        }
    }
    auto const names = join(clauses, [](DerivedClause const & clause) { return clause.step; });
    return add_clause(literals, std::format("resolution :premises ({})", names));
}

DerivedClause Derivation::add_clause(std::set<term_t> const & literals, std::string const & rule) {
    Literals clause{not_formula};
    clause.append_range(literals);
    return {add_step(term_writer.text(clause), rule), literals};
}

std::string Derivation::add_step(std::string const & literals, std::string const & rule) {
    auto const name = std::format("{}.{}", normal_form_step(formula), steps.size() + 1);
    steps.push_back({.name = name, .literals = literals, .rule = rule});
    return name;
}

std::set<term_t> Derivation::without_false(std::set<term_t> literals) const {
    literals.erase(tm.get_false_term());
    return literals;
}

/// The derivation of (cl (= t n)) for one real term t, or of (cl (not o) n) for one o that is an atom or its negation
class ArithmeticDerivation {
public:
    ArithmeticDerivation(AletheTermWriter const &, TermManager const &, OriginalTerms const &, LinearTerms const &,
                         term_t);

    [[nodiscard]] std::string const & text() const { return steps; }
    /// The arguments whose steps this derivation uses
    [[nodiscard]] Literals const & used_arguments() const { return arguments; }
private:
    void derive();
    /// Derives (= c n), where n is the normal form of c, the condition of an ite
    void derive_condition(std::string const & name, term_t condition);
    /// Derives the conclusion for the term written as this text with these arguments, by the rule for its operator
    void derive_operator(std::string const & name, std::string const & text, Literals const & args);

    /// The clause that says that the term, written as this text, has its normal form
    [[nodiscard]] std::string conclusion(std::string const & text) const;
    void add_step(std::string const & name, std::string const & literals, std::string const & rule);

    AletheTermWriter const & term_writer;
    TermManager const & tm;
    OriginalTerms const & original_terms;
    LinearTerms const & linear_terms;
    AletheArithmetic const arithmetic;
    term_t const term;
    term_t const normal_form;
    std::string const op;
    std::string steps;
    Literals arguments;
};

ArithmeticDerivation::ArithmeticDerivation(AletheTermWriter const & term_writer, TermManager const & tm,
                                           OriginalTerms const & original_terms, LinearTerms const & linear_terms,
                                           term_t const term)
    : term_writer(term_writer), tm(tm), original_terms(original_terms), linear_terms(linear_terms),
      arithmetic(term_writer, tm, original_terms), term(term), normal_form(original_terms.normal_form(term)),
      op(term_writer.text(tm.get_fnc_symbol(term))) {
    VERIFY(normal_form != tm.get_true_term()); // Nothing to derive
    derive();
}

void ArithmeticDerivation::derive() {
    auto const name = normal_form_step(term);
    auto const text = term_writer.text(positive_term(term));
    Literals args(std::from_range, tm.get_args(term));
    std::vector<std::string> equalities; // The steps for the arguments that are replaced by their normal forms
    for (term_t & arg : args) {
        term_t const normal_arg = original_terms.normal_form(arg);
        // Nothing has to be replaced if la_generic can read the term as written, nor for (not c) in an ite
        if (linear_terms.contains(term) or original_terms.without_not(arg) == normal_arg) { continue; }
        if (tm.has_bool_type(arg)) {
            equalities.push_back(name + ".c");
            derive_condition(equalities.back(), arg);
        } else {
            equalities.push_back(normal_form_step(arg));
            arguments.push_back(arg);
        }
        arg = normal_arg;
    }
    if (equalities.empty()) {
        derive_operator(name, text, args);
        return;
    }
    auto const replaced = std::format("({} {})", op, term_writer.text(args));
    add_step(name + ".1", std::format("(= {} {})", text, replaced),
             std::format("cong :premises ({})", join(equalities, std::identity{})));
    derive_operator(name + ".2", replaced, args);
    if (not tm.has_bool_type(term)) {
        add_step(name, conclusion(text), std::format("trans :premises ({0}.1 {0}.2)", name));
        return;
    }
    if (is_negated(term)) {
        add_step(name + ".3", std::format("{} (not {})", text, replaced), std::format("equiv2 :premises ({}.1)", name));
    } else {
        add_step(name + ".3", std::format("(not {}) {}", text, replaced), std::format("equiv1 :premises ({}.1)", name));
    }
    add_step(name, conclusion(text), std::format("resolution :premises ({0}.3 {0}.2)", name));
}

void ArithmeticDerivation::derive_condition(std::string const & name, term_t const condition) {
    auto const c = term_writer.text(condition);
    auto const n = term_writer.text(original_terms.normal_form(condition));
    auto const equality = std::format("(= {} {})", c, n);
    // Each rule gives a clause with c and n or with their negations. The step for the formula replaces c by n.
    auto const derive_side = [&](std::string const & side, std::string const & rule, std::string const & literals,
                                 term_t const formula) {
        term_t const normal_formula = original_terms.normal_form(formula);
        if (normal_formula == tm.get_true_term()) { // The formula has no step
            add_step(side, "true", "true");
            return;
        }
        add_step(side + ".1", std::format("{} {}", equality, literals), rule);
        add_step(side, std::format("{} {}", equality, term_writer.text(normal_formula)),
                 std::format("resolution :premises ({}.1 {})", side, normal_form_step(formula)));
        arguments.push_back(formula);
    };
    term_t const formula = original_terms.without_not(condition);
    derive_side(name + ".1", "equiv_neg1", std::format("(not {}) (not {})", c, n), opposite_term(formula));
    derive_side(name + ".2", "equiv_neg2", std::format("{} {}", c, n), formula);
    add_step(name, equality, std::format("resolution :premises ({0}.1 {0}.2)", name));
}

void ArithmeticDerivation::derive_operator(std::string const & name, std::string const & text, Literals const & args) {
    auto const clause = conclusion(text);
    bool const is_false = normal_form == tm.get_false_term();
    if (op == "ite") {
        add_step(name, clause, "ite_simplify");
    } else if (not linear_terms.can_read(op, args)) {
        add_step(name, clause, "hole");
    } else if (not tm.has_bool_type(term)) {
        steps += arithmetic.equality_steps(name, {clause, text, term_writer.text(normal_form)}, {});
    } else if (op != "=") { // la_generic cannot derive an equality
        auto const factor = is_false ? "" : ' ' + to_alethe(abs(arithmetic.ratio(term, normal_form)));
        add_step(name, clause, std::format("la_generic :args (1.0{})", factor));
    } else if (is_negated(term)) {
        // The equality as written follows from its normal form
        std::vector<NegatedAtom> premises;
        if (not is_false) { premises.push_back({term_writer.text(normal_form), arithmetic.ratio(term, normal_form)}); }
        Equality const equality{text, term_writer.text(args[0]), term_writer.text(args[1])};
        steps += arithmetic.equality_steps(name, equality, premises);
    } else if (is_false) {
        // The equality is 0 = d for a number d, and the rule needs a factor that makes the right-hand side positive
        auto const d = arithmetic.constant(term);
        VERIFY(not is_zero(d));
        add_step(name, clause, std::format("la_generic :args ({})", to_alethe(d)));
    } else {
        // The normal form follows from the equality as written
        NegatedAtom const premise{std::format("(not {})", text), arithmetic.ratio(normal_form, term)};
        steps += arithmetic.equality_steps(name, arithmetic.to_equality(normal_form), {premise});
    }
}

std::string ArithmeticDerivation::conclusion(std::string const & text) const {
    auto const n = term_writer.text(normal_form);
    if (not tm.has_bool_type(term)) { return std::format("(= {} {})", text, n); }
    auto const not_formula = is_negated(term) ? text : std::format("(not {})", text);
    return normal_form == tm.get_false_term() ? not_formula : std::format("{} {}", not_formula, n);
}

void ArithmeticDerivation::add_step(std::string const & name, std::string const & literals, std::string const & rule) {
    steps += alethe_step(name, literals, rule);
}
} // namespace

void write_normal_forms(std::ostream & output, AletheTermWriter & term_writer, TermManager const & tm,
                        OriginalTerms const & original_terms, std::span<term_t const> const formulas) {
    LinearTerms linear_terms{term_writer, tm};
    Visitor(tm, linear_terms).visit(formulas);
    std::map<term_t, std::string> steps; // For each formula or real term whose step is needed
    for (term_t const formula : formulas) { steps.try_emplace(formula); }
    // An application has a larger index than its arguments, so this loop also reaches the terms that it adds
    for (auto it = steps.rbegin(); it != steps.rend(); ++it) {
        term_t const term = it->first;
        auto const add = [&](auto const & derivation) {
            it->second = derivation.text();
            for (term_t const argument : derivation.used_arguments()) {
                VERIFY(index_of(argument) < index_of(term));
                steps.try_emplace(argument);
            }
        };
        bool const is_arithmetic = not tm.has_bool_type(term) or
                                   linear_terms.can_read(term_writer.text(tm.get_fnc_symbol(term)), tm.get_args(term));
        if (is_arithmetic) {
            add(ArithmeticDerivation{term_writer, tm, original_terms, linear_terms, term});
        } else {
            add(Derivation{term_writer, tm, original_terms, term});
        }
    }
    for (auto const & [term, text] : steps) {
        term_writer.define(original_terms.normal_form(term));
        output << text;
    }
}

std::string normal_form_step(term_t const formula) {
    return std::format("{}{}", is_negated(formula) ? 'n' : 'p', index_of(formula));
}

} // namespace samet::frontend::smt
