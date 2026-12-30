#include "Simplex.hpp"

#include "Bound.hpp"
#include "Delta.hpp"
#include "Tableau.hpp"

#include <utils/GenerationSet.hpp>
#include <utils/Macros.hpp>
#include <utils/Todo.hpp>
#include <utils/Tracing.hpp>

#include <algorithm>
#include <concepts>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <set>
#include <utility>
#include <variant>
#include <vector>

namespace samet::smt::arithmetic {

namespace {

std::strong_ordering compare(Delta const & d, Rational const & r) {
    auto const rational_cmp = d.r() <=> r;
    if (rational_cmp != std::strong_ordering::equal) {
        return rational_cmp;
    }
    if (d.d().sign() > 0) { return std::strong_ordering::greater; }
    if (d.d().sign() < 0) { return std::strong_ordering::less; }
    return std::strong_ordering::equal;
}

inline auto as_id(Handle const h) { return h.id(); }

Delta as_delta(Bound const & bound) {
    if (bound.is_strict()) {
        return {bound.value, Rational(bound.is_lower() ? 1 : -1)};
    }
    return Delta{bound.value};
}

bool is_bound_satisfied(Bound const & bound, Delta const & value) {
    if (bound.type == BoundType::LOWER) {
        return as_delta(bound) <= value;
    }
    return as_delta(bound) >= value;
}

bool in_conflict(Bound const & lower, Bound const & upper) {
    assert(lower.type == BoundType::LOWER);
    assert(upper.type == BoundType::UPPER);
    auto const cmp = (lower.value <=> upper.value);
    return cmp > 0 or (cmp == 0 and (lower.is_strict() or upper.is_strict()));
}

/// Ranks the candidates of a pivot; the Simplex picks the one with the smallest rank, ties going to the smaller handle
template<typename Rule>
concept PivotingRule = requires(Rule const & rule, Handle const h) {
    { rule.leaving_rank(h) } -> std::totally_ordered; // h: a broken basic variable
    { rule.entering_rank(h) } -> std::totally_ordered; // h: a nonbasic variable that can fix it
};

/// Prefers sparse rows and columns, which keeps pivots cheap; can cycle
struct SparsestRule {
    Tableau const & tableau;
    [[nodiscard]] std::size_t leaving_rank(Handle const h) const { return tableau.get_row_polynomial(h).size(); }
    [[nodiscard]] std::size_t entering_rank(Handle const h) const { return tableau.get_column(h).size(); }
};

/// Bland's rule: the smallest handles. It cannot cycle.
struct BlandRule {
    [[nodiscard]] Handle leaving_rank(Handle const h) const { return h; }
    [[nodiscard]] Handle entering_rank(Handle const h) const { return h; }
};

/// Repeats in a repair after which Bland's rule takes over (the base limit in Yices and Z3)
constexpr std::size_t bland_threshold = 1000;

/// The candidate with the smallest rank, ties going to the smaller handle
template<std::ranges::forward_range Candidates, typename Rank>
std::optional<Handle> pick(Candidates && candidates, Rank const & rank) {
    auto const it = std::ranges::min_element(candidates, {}, [&](Handle const h) { return std::pair{rank(h), h}; });
    return it == std::ranges::end(candidates) ? std::nullopt : std::optional<Handle>(*it);
}

struct OK {
    enum class Reason : char {IGNORED_BECAUSE_STRONGER_EXISTS, INSERTED} const reason;
};

class BoundsTracking {
public:
    using BoundId = Simplex::BoundId;
    struct NewBoundResult {
        std::optional<BoundId> maybeBid; // Nothing if a stronger bound exists and the new one is ignored
        std::optional<BoundId> maybeConflictingBid; // The existing bound that the new one contradicts
    };
    void notify_new_var();
    [[nodiscard]] std::size_t var_count() const { return bounds_per_var.size(); }
    NewBoundResult try_add_bound(Handle h, Bound b);
    template<typename TFun> void for_each_unprocessed_bound(TFun && fun) const;
    void mark_all_bounds_processed() { next_unprocessed_bound = bound_trace.size(); }
    [[nodiscard]] Bound const * get_lower_bound(Handle var) const;
    [[nodiscard]] Bound const * get_upper_bound(Handle var) const;
    [[nodiscard]] bool has_any_bound(Handle var) const;
    [[nodiscard]] BoundId get_lower_bound_id(Handle var) const;
    [[nodiscard]] BoundId get_upper_bound_id(Handle var) const;
    void make_checkpoint();
    void backtrack_to_last_checkpoint();
private:
    using BoundIndex = std::size_t;
    using BoundStack = std::vector<BoundIndex>;
    struct Checkpoint {
        std::size_t bound_trace_size;
        std::size_t next_unprocessed_bound;
    };
    std::vector<OwnedBound> bound_trace;
    std::vector<std::pair<BoundStack, BoundStack>> bounds_per_var;
    std::size_t next_unprocessed_bound{0};
    std::vector<Checkpoint> checkpoints;
};

} // namespace

void BoundsTracking::notify_new_var() {
    bounds_per_var.emplace_back();
}

void BoundsTracking::make_checkpoint() {
    checkpoints.push_back({.bound_trace_size = bound_trace.size(), .next_unprocessed_bound = next_unprocessed_bound});
}

void BoundsTracking::backtrack_to_last_checkpoint() {
    VERIFY(not checkpoints.empty());
    auto const checkpoint = checkpoints.back();
    checkpoints.pop_back();
    next_unprocessed_bound = checkpoint.next_unprocessed_bound;
    auto const bound_trace_size = checkpoint.bound_trace_size;
    while (bound_trace.size() > bound_trace_size) {
        auto const & bound = bound_trace.back();
        auto & var_bounds = bounds_per_var[as_id(bound.handle)];
        auto & bound_stack = bound.b.is_lower() ? var_bounds.first : var_bounds.second;
        VERIFY(not bound_stack.empty());
        bound_stack.pop_back();
        // TODO: Callback to variables with no bounds?
        bound_trace.pop_back();
    }
}

BoundsTracking::NewBoundResult BoundsTracking::try_add_bound(Handle h, Bound b) {
    auto const boundIndex = bound_trace.size();
    bool const is_lower = b.type == BoundType::LOWER;
    VERIFY(as_id(h) < bounds_per_var.size());
    auto & boundStack = is_lower ? bounds_per_var[as_id(h)].first : bounds_per_var[as_id(h)].second;
    if (not boundStack.empty()) {
        VERIFY(boundStack.back() < bound_trace.size());
        auto const & other = bound_trace[boundStack.back()].b;
        if (is_stronger_than(other, b)) { return {.maybeBid = std::nullopt, .maybeConflictingBid = std::nullopt}; }
    }
    bound_trace.push_back({h, std::move(b)});
    boundStack.push_back(boundIndex);
    auto const & otherBoundStack = is_lower ? bounds_per_var[as_id(h)].second : bounds_per_var[as_id(h)].first;
    if (not otherBoundStack.empty()) {
        VERIFY(otherBoundStack.back() < bound_trace.size());
        auto const other_id = otherBoundStack.back();
        auto const & other = bound_trace[other_id].b;
        auto const & lower = is_lower ? b : other;
        auto const & upper = is_lower ? other : b;
        if (in_conflict(lower, upper)) { return {.maybeBid = boundIndex, .maybeConflictingBid = other_id}; }
    }
    return {.maybeBid = boundIndex, .maybeConflictingBid = std::nullopt};
}

template<typename TFun> void BoundsTracking::for_each_unprocessed_bound(TFun && fun) const {
    assert(next_unprocessed_bound <= bound_trace.size());
    auto i = next_unprocessed_bound;
    while (i < bound_trace.size()) {
        fun(bound_trace[i++]);
    }
}

BoundsTracking::BoundId BoundsTracking::get_lower_bound_id(Handle const var) const {
    auto const & bounds = this->bounds_per_var[as_id(var)];
    auto const & lower_bounds = bounds.first;
    VERIFY(not lower_bounds.empty());
    return lower_bounds.back();
}

BoundsTracking::BoundId BoundsTracking::get_upper_bound_id(Handle const var) const {
    auto const & bounds = this->bounds_per_var[as_id(var)];
    auto const & upper_bounds = bounds.second;
    VERIFY(not upper_bounds.empty());
    return upper_bounds.back();
}

Bound const * BoundsTracking::get_lower_bound(Handle const var) const {
    auto const & bounds = this->bounds_per_var[as_id(var)];
    auto const & lower_bounds = bounds.first;
    return lower_bounds.empty() ? nullptr : &bound_trace[lower_bounds.back()].b;
}

Bound const * BoundsTracking::get_upper_bound(Handle const var) const {
    auto const & bounds = this->bounds_per_var[as_id(var)];
    auto const & upper_bounds = bounds.second;
    return upper_bounds.empty() ? nullptr : &bound_trace[upper_bounds.back()].b;
}

bool BoundsTracking::has_any_bound(Handle const var) const {
    return not (bounds_per_var[as_id(var)].first.empty() and bounds_per_var[as_id(var)].second.empty());
}

class Assignment {
public:
    void notify_new_var();
    [[nodiscard]] std::size_t var_count() const { return values.size(); }
    [[nodiscard]] Delta const & get_value(Handle var) const;
    [[nodiscard]] Delta const & get_checkpoint_value(Handle var) const;
    void set_value(Handle var, Delta val);
    void activate_var_with_value(Handle var, Delta val);
    void make_checkpoint();
    void restore_checkpoint();
private:
    [[nodiscard]] bool is_known(Handle var) const;
    std::vector<Delta> values;
    std::vector<Delta> last_consistent_values;
    // Tracks variables for which current value is different from the last consistent value
    utils::IterableGenerationSet changed_vars;

};

void Assignment::notify_new_var() {
    values.emplace_back();
    last_consistent_values.emplace_back();
    changed_vars.ensure_domain_size(values.size());
}

bool Assignment::is_known(Handle const var) const {
    return as_id(var) < values.size();
}

Delta const & Assignment::get_value(Handle const var) const {
    assert(is_known(var));
    return values[as_id(var)];
}

Delta const & Assignment::get_checkpoint_value(Handle const var) const {
    assert(is_known(var));
    return last_consistent_values[as_id(var)];
}

void Assignment::set_value(Handle const var, Delta val) {
    assert(is_known(var));
    values[as_id(var)] = std::move(val);
    changed_vars.insert(as_id(var));
}

void Assignment::activate_var_with_value(Handle const var, Delta val) {
    assert(is_known(var));
    values[as_id(var)] = val;
    last_consistent_values[as_id(var)] = std::move(val);
    // NOTE: We don't add `var` to `changed_vars` as current and las consistent values are the same
}

void Assignment::make_checkpoint() {
    for (auto const & var_id : changed_vars) {
        last_consistent_values[var_id] = values[var_id];
    }
    changed_vars.clear();
}

void Assignment::restore_checkpoint() {
    for (auto const & var_id : changed_vars) {
        values[var_id] = last_consistent_values[var_id];
    }
    changed_vars.clear();
}

struct Simplex::Impl {
    Handle declare_var();
    Handle declare_polynomial(Polynomial<Handle>);

    std::optional<BoundId> add_bound(Handle, Bound);

    void make_checkpoint();

    void backtrack_to_last_checkpoint();

    Result check_satisfiability();

    Conflict get_conflict();

    std::strong_ordering compare_var_value_to(Handle v, Rational const &);

    [[nodiscard]] std::optional<std::vector<Rational>> get_model() const;

    [[nodiscard]] Statistics const & statistics() const { return stats; }

private:
    [[nodiscard]] Delta const & get_value(Handle var) const;
    void recompute_value(Handle var);
    void move_var_to_bound(Handle var, Bound const & bound);
    [[nodiscard]] bool is_out_of_bounds(Handle var) const;
    [[nodiscard]] bool is_over_upper_bound(Handle var) const;
    [[nodiscard]] bool is_below_lower_bound(Handle var) const;
    [[nodiscard]] bool has_space_towards_lower_bound(Handle var) const;
    [[nodiscard]] bool has_space_towards_upper_bound(Handle var) const;
    void mark_as_broken(Handle var);
    void mark_as_fixed(Handle var);
    void fix_value_using(Handle broken_var, Handle fixer);
    Result try_fix_broken_vars();
    /// Pivots by the rule until no variable is broken or a row is in conflict. Returns nothing instead of making more
    /// than max_repeats repeats: pivots whose leaving variable already left the basis in this repair.
    template<PivotingRule Rule> std::optional<Result> repair(Rule const & rule, std::size_t max_repeats);
    void compute_conflict_from_row(Handle var);
    void pivot(Handle row, Handle col);
    void change_value_by(Handle var, Delta val);
    void ensure_not_quasi(Handle);

    using Bounds = std::vector<Bound>;
    class BrokenVars {
    public:
        void insert(Handle const var) { vars.insert(var); }

        void erase(Handle const var) { vars.erase(var); }

        void clear() { vars.clear(); }

        [[nodiscard]] bool empty() const { return vars.empty(); }

        [[nodiscard]] auto begin() const { return vars.cbegin(); }
        [[nodiscard]] auto end() const { return vars.cend(); }
    private:
        std::set<Handle> vars;
    };
    BoundsTracking bounds_tracking;
    Tableau tableau;
    Assignment assignment;
    BrokenVars broken_vars;
    utils::GenerationSet left_basis{0}; // The variables that left the basis in the current repair
    std::optional<Conflict> maybeConflict;
    Statistics stats;
};


Handle Simplex::Impl::declare_var() {
    bounds_tracking.notify_new_var();
    assignment.notify_new_var();
    auto const h = tableau.declare_var();
    left_basis.ensure_domain_size(as_id(h) + 1);
    TRACE("simplex", std::format("Declaring handle {} for variable", h.id()));
    return h;
}

Handle Simplex::Impl::declare_polynomial(Polynomial<Handle> poly) {
    bounds_tracking.notify_new_var();
    assignment.notify_new_var();
    auto const h = tableau.declare_polynomial(std::make_unique<Polynomial<Handle>>(std::move(poly)));
    left_basis.ensure_domain_size(as_id(h) + 1);
    TRACE("simplex", std::format("Declaring handle {} for polynomial", h.id()));
    return h;
}

std::optional<Simplex::BoundId> Simplex::Impl::add_bound(Handle const h, Bound b) {
    TRACE("simplex", std::format("Adding bound h{} {}", h.id(), b));
    ensure_not_quasi(h);
    auto res = bounds_tracking.try_add_bound(h, std::move(b));
    if (res.maybeConflictingBid) {
        VERIFY(res.maybeBid);
        ++stats.conflicts;
        maybeConflict = Conflict{.participants = {*res.maybeConflictingBid, *res.maybeBid},
                                 .coefficients = {Rational{1}, Rational{1}}};
    }
    return res.maybeBid;
}

Delta const & Simplex::Impl::get_value(Handle const var) const {
    return assignment.get_value(var);
}

void Simplex::Impl::recompute_value(Handle const var) {
    auto const & poly = tableau.get_row_polynomial(var);
    Delta val;
    for (auto const & [coeff, col_var] : poly) {
        val += coeff * assignment.get_checkpoint_value(col_var);
    }
    assignment.activate_var_with_value(var, std::move(val));
}

void Simplex::Impl::move_var_to_bound(Handle const var, Bound const & bound) {
    change_value_by(var, as_delta(bound) - get_value(var));
}

Simplex::Conflict Simplex::Impl::get_conflict() {
    VERIFY(maybeConflict.has_value());
    return *maybeConflict;
}

void Simplex::Impl::make_checkpoint() {
    TRACE("simplex", "make_checkpoint()");
    VERIFY(not maybeConflict);
    VERIFY(broken_vars.empty());
    bounds_tracking.make_checkpoint();
}

void Simplex::Impl::backtrack_to_last_checkpoint() {
    TRACE("simplex", "backtrack_to_last_checkpoint()");
    maybeConflict = std::nullopt;
    broken_vars.clear();
    bounds_tracking.backtrack_to_last_checkpoint();
    // TODO: Deactivate any rows with no bounds
}

void Simplex::Impl::mark_as_broken(Handle const var) {
    broken_vars.insert(var);
}

void Simplex::Impl::mark_as_fixed(Handle const var) {
    broken_vars.erase(var);
}

bool Simplex::Impl::is_out_of_bounds(Handle const var) const {
    return is_below_lower_bound(var) or is_over_upper_bound(var);
}

bool Simplex::Impl::is_below_lower_bound(Handle const var) const {
    auto const * maybe_lower_bound = bounds_tracking.get_lower_bound(var);
    bool const lower_satisfied = maybe_lower_bound == nullptr or is_bound_satisfied(*maybe_lower_bound, get_value(var));
    return not lower_satisfied;
}

bool Simplex::Impl::is_over_upper_bound(Handle const var) const {
    auto const * maybe_upper_bound = bounds_tracking.get_upper_bound(var);
    bool const upper_satisfied = maybe_upper_bound == nullptr or is_bound_satisfied(*maybe_upper_bound, get_value(var));
    return not upper_satisfied;
}

bool Simplex::Impl::has_space_towards_lower_bound(Handle const var) const {
    auto const * maybe_lower_bound = bounds_tracking.get_lower_bound(var);
    return maybe_lower_bound == nullptr or as_delta(*maybe_lower_bound) < get_value(var);
}

bool Simplex::Impl::has_space_towards_upper_bound(Handle const var) const {
    auto const * maybe_upper_bound = bounds_tracking.get_upper_bound(var);
    return maybe_upper_bound == nullptr or as_delta(*maybe_upper_bound) > get_value(var);
}

Simplex::Result Simplex::Impl::check_satisfiability() {
    TRACE("simplex", "check_satisfiability()");
    ++stats.checks;
    if (maybeConflict.has_value()) { return Result::UNSATISFIABLE; }
    bounds_tracking.for_each_unprocessed_bound([this](OwnedBound const & var_bound) {
        Handle var = var_bound.handle;
        Bound const & bound = var_bound.b;
        if (tableau.is_nonbasic(var)) {
            if (not is_bound_satisfied(bound, get_value(var))) {
                move_var_to_bound(var, bound);
            }
            return;
        }
        VERIFY(tableau.is_basic(var)); // Quasibasic variables must be activated on bound assertion
        if (is_out_of_bounds(var)) {
            mark_as_broken(var);
        }
    });
    bounds_tracking.mark_all_bounds_processed();
    auto const res = try_fix_broken_vars();
    switch (res) {
        case Result::SATISFIABLE:
            assignment.make_checkpoint();
            break;
        case Result::UNSATISFIABLE:
            assignment.restore_checkpoint();
            break;
        default:
            SHOULD_BE_UNREACHABLE;
    }
    return res;
}

Simplex::Result Simplex::Impl::try_fix_broken_vars() {
    // The sparsest rule is usually faster, but it can cycle; Bland's rule cannot
    if (auto const result = repair(SparsestRule{tableau}, bland_threshold)) { return *result; }
    ++stats.bland_fallbacks;
    auto const result = repair(BlandRule{}, std::numeric_limits<std::size_t>::max());
    VERIFY(result.has_value());
    return *result;
}

template<PivotingRule Rule>
std::optional<Simplex::Result> Simplex::Impl::repair(Rule const & rule, std::size_t const max_repeats) {
    left_basis.clear();
    std::size_t repeats = 0;
    while (true) {
        auto const row_to_fix = pick(broken_vars, [&](Handle const h) { return rule.leaving_rank(h); });
        if (not row_to_fix) {
            return Result::SATISFIABLE;
        }
        assert(is_out_of_bounds(*row_to_fix));
        if (not left_basis.contains(as_id(*row_to_fix))) {
            left_basis.insert(as_id(*row_to_fix));
        } else if (++repeats > max_repeats) {
            return std::nullopt;
        }
        bool const row_needs_lowering = is_over_upper_bound(*row_to_fix);
        auto const can_fix = [&](Polynomial<Handle>::Term const & term) {
            bool const col_needs_lowering = (row_needs_lowering == is_positive(term.coeff));
            return col_needs_lowering ? has_space_towards_lower_bound(term.var)
                                      : has_space_towards_upper_bound(term.var);
        };
        auto fixers = tableau.get_row_polynomial(*row_to_fix) | std::views::filter(can_fix)
                    | std::views::transform(&Polynomial<Handle>::Term::var);
        auto const fixer = pick(fixers, [&](Handle const h) { return rule.entering_rank(h); });
        if (not fixer) {
            compute_conflict_from_row(*row_to_fix);
            return Result::UNSATISFIABLE;
        }
        pivot(*row_to_fix, *fixer);
    }
}

void Simplex::Impl::compute_conflict_from_row(Handle const var) {
    VERIFY(tableau.is_basic(var));
    assert(is_out_of_bounds(var));
    VERIFY(not maybeConflict);
    auto const & row_poly = tableau.get_row_polynomial(var);
    Conflict conflict;
    conflict.participants.reserve(row_poly.size() + 1);
    conflict.coefficients.reserve(row_poly.size() + 1);
    bool const row_below_lower_bound = is_below_lower_bound(var);
    for (auto const & [coeff, col_var] : row_poly) {
        bool const coeff_positive = is_positive(coeff);
        bool const take_upper_bound = (row_below_lower_bound == coeff_positive);
        auto const bound_id = take_upper_bound ? bounds_tracking.get_upper_bound_id(col_var) : bounds_tracking.get_lower_bound_id(col_var);
        conflict.participants.push_back(bound_id);
        conflict.coefficients.push_back(coeff_positive ? coeff : -coeff);
    }
    auto const row_bound_id = row_below_lower_bound ? bounds_tracking.get_lower_bound_id(var) : bounds_tracking.get_upper_bound_id(var);
    conflict.participants.push_back(row_bound_id);
    conflict.coefficients.emplace_back(1);
    ++stats.conflicts;
    maybeConflict = std::move(conflict);
}

void Simplex::Impl::pivot(Handle const row, Handle const col) {
    ++stats.pivots;
    fix_value_using(row, col);
    mark_as_fixed(row);
    tableau.pivot(Tableau::BasicVar{row}, Tableau::NonbasicVar{col});
    if (not bounds_tracking.has_any_bound(col)) {
        tableau.deactivate_row(col);
    } else {
        if (is_out_of_bounds(col)) { mark_as_broken(col); }
    }
}

void Simplex::Impl::fix_value_using(Handle broken_var, Handle fixer) {
    assert(is_out_of_bounds(broken_var));
    // compute new value for broken var that requires minimal change
    auto new_val = as_delta(is_below_lower_bound(broken_var) ? *bounds_tracking.get_lower_bound(broken_var) : *bounds_tracking.get_upper_bound(broken_var));
    auto const & coeff = tableau.get_coeff(Tableau::BasicVar{broken_var}, Tableau::NonbasicVar{fixer});
    // compute how much we need to change fixer to get broken var to the new value
    auto fixer_diff = (new_val - get_value(broken_var)) / coeff;
    change_value_by(fixer, std::move(fixer_diff));
}

void Simplex::Impl::change_value_by(Handle var, Delta val) {
    assert(tableau.is_nonbasic(var));
    assignment.set_value(var, assignment.get_value(var) + val);
    // update all (active) rows where var is present
    for (auto row : tableau.get_column(var)) {
        Handle const row_var = row.value();
        assert(tableau.is_basic(row_var));
        assignment.set_value(row_var, assignment.get_value(row_var) + (tableau.get_coeff(row, Tableau::NonbasicVar{var}) * val));
        if (is_out_of_bounds(row_var)) {
            mark_as_broken(row_var);
        } else {
            mark_as_fixed(row_var);
        }
    }
}

void Simplex::Impl::ensure_not_quasi(Handle const h) {
    if (tableau.is_quasibasic(h)) {
        assert(not bounds_tracking.has_any_bound(h));
        tableau.activate_row(h);
        recompute_value(h);
    }
}

std::strong_ordering Simplex::Impl::compare_var_value_to(Handle v, Rational const & r) {
    ensure_not_quasi(v);
    auto const & d = assignment.get_value(v);
    return compare(d, r);
}

std::optional<std::vector<Rational>> Simplex::Impl::get_model() const {
    auto const var_count = assignment.var_count();
    VERIFY(bounds_tracking.var_count() == var_count);
    Rational delta{1}; // The value of the symbolic infinitesimal
    for (Handle::id_t id = 0; id < var_count; ++id) {
        Handle const var{id};
        for (auto const * bound : {bounds_tracking.get_lower_bound(var), bounds_tracking.get_upper_bound(var)}) {
            if (not bound) { continue; }
            VERIFY(not tableau.is_quasibasic(var)); // The value would be out of date
            if (not is_bound_satisfied(*bound, get_value(var))) { return std::nullopt; }
            auto const slack = get_value(var) - as_delta(*bound);
            // With opposite signs, the slack shrinks as delta grows and reaches zero at -r/d
            if (slack.r().sign() * slack.d().sign() < 0) { delta = std::min(delta, -slack.r() / slack.d()); }
        }
    }

    std::vector<Rational> model(var_count);
    std::vector<bool> is_computed(var_count);
    std::vector<Handle> to_compute;
    for (Handle::id_t id = 0; id < var_count; ++id) {
        Handle const var{id};
        if (tableau.is_quasibasic(var)) {
            to_compute.push_back(var);
            continue;
        }
        model[id] = get_value(var).r() + delta * get_value(var).d();
        is_computed[id] = true;
    }
    while (not to_compute.empty()) {
        Handle const var = to_compute.back();
        if (is_computed[as_id(var)]) {
            to_compute.pop_back();
            continue;
        }
        auto const & row = tableau.get_row_polynomial(var);
        for (auto const & term : row) {
            VERIFY(as_id(term.var) < var_count);
            if (not is_computed[as_id(term.var)]) { to_compute.push_back(term.var); }
        }
        if (to_compute.back() != var) { continue; }
        for (auto const & [coeff, row_var] : row) { model[as_id(var)] += coeff * model[as_id(row_var)]; }
        is_computed[as_id(var)] = true;
    }
    return model;
}

// Forwarding methods
Simplex::Simplex() : impl(std::make_unique<Impl>()) {}
Simplex::~Simplex() = default;

Simplex::Simplex(Simplex &&) noexcept = default;
Simplex & Simplex::operator=(Simplex &&) noexcept = default;

Handle Simplex::declare_var() { return impl->declare_var(); }

Handle Simplex::declare_polynomial(Polynomial<Handle> poly) { return impl->declare_polynomial(std::move(poly)); }

std::optional<Simplex::BoundId> Simplex::add_bound(Handle const h, Bound b) {
    return impl->add_bound(h, std::move(b));
}

std::optional<Simplex::BoundId> Simplex::add_nonstrict_lower_bound(Handle h, Rational v) {
    return impl->add_bound(h, Bound{BoundType::LOWER, BoundStrictness::NONSTRICT, std::move(v)});
}

std::optional<Simplex::BoundId> Simplex::add_nonstrict_upper_bound(Handle h, Rational v) {
    return impl->add_bound(h, Bound{BoundType::UPPER, BoundStrictness::NONSTRICT, std::move(v)});
}

std::optional<Simplex::BoundId> Simplex::add_strict_lower_bound(Handle h, Rational v) {
    return impl->add_bound(h, Bound{BoundType::LOWER, BoundStrictness::STRICT, std::move(v)});
}

std::optional<Simplex::BoundId> Simplex::add_strict_upper_bound(Handle h, Rational v) {
    return impl->add_bound(h, Bound{BoundType::UPPER, BoundStrictness::STRICT, std::move(v)});
}

void Simplex::make_checkpoint() { return impl->make_checkpoint(); }

void Simplex::back_track_to_last_checkpoint() { return impl->backtrack_to_last_checkpoint(); }

Simplex::Result Simplex::check_satisfiability() { return impl->check_satisfiability(); }

Simplex::Conflict Simplex::get_conflict() {
    return impl->get_conflict();
}

std::strong_ordering Simplex::compare_var_value_to(Handle const v, Rational const & r) {
    return impl->compare_var_value_to(v, r);
}

std::optional<std::vector<Rational>> Simplex::get_model() const { return impl->get_model(); }

Simplex::Statistics const & Simplex::statistics() const { return impl->statistics(); }

} //namespace