#ifndef SAMET_SIMPLEX_HPP
#define SAMET_SIMPLEX_HPP

#include "Bound.hpp"
#include "Handle.hpp"
#include "Polynomial.hpp"

#include <numbers/Rationals.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace samet::smt::arithmetic {
class Simplex {
public:
    using BoundId = std::size_t;
    struct Conflict {
        std::vector<BoundId> participants;
    };
    /** Result for the operation of asserting new bound
     * - If stronger bound already exists, new bound is ignored (no bound id)
     * - If bound has been accepted without detecting conflict, bound id is returned
     * - If we can prove the new bound is in conflict with existing bounds, the existing bounds are returned
     **/
    struct NewBoundResult {
        std::optional<BoundId> maybeBid;
        std::optional<Conflict> maybeConflict;
    };
    enum class Result {UNKNOWN, SATISFIABLE, UNSATISFIABLE};
    /// Counters of the work done by the solver. For a given input and build, they are deterministic.
    struct Statistics {
        std::uint64_t checks = 0; // Calls to check_satisfiability, including calls with no new bounds
        std::uint64_t pivots = 0;
        std::uint64_t conflicts = 0; // Detected when adding bounds or in checks; can exceed the conflicts reported
        std::uint64_t bland_fallbacks = 0; // Repairs finished with Bland's rule

        /// Calls f(name, value) for each counter
        template<typename F> void for_each(F && f) const {
            f("checks", checks);
            f("pivots", pivots);
            f("conflicts", conflicts);
            f("bland-fallbacks", bland_fallbacks);
        }
    };
    Simplex();
    ~Simplex();
    Simplex(Simplex&&) noexcept;
    Simplex& operator=(Simplex&&) noexcept;
    Simplex(const Simplex&) = delete;
    Simplex& operator=(const Simplex&) = delete;

    Handle declare_var();
    Handle declare_polynomial(Polynomial<Handle>);

    NewBoundResult add_strict_lower_bound(Handle, Rational);
    NewBoundResult add_nonstrict_lower_bound(Handle, Rational);
    NewBoundResult add_strict_upper_bound(Handle, Rational);
    NewBoundResult add_nonstrict_upper_bound(Handle, Rational);

    void make_checkpoint();
    void back_track_to_last_checkpoint();
    Result check_satisfiability();
    Conflict get_conflict();

    std::strong_ordering compare_var_value_to(Handle, Rational const &);

    [[nodiscard]] Statistics const & statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace

#endif // SAMET_SIMPLEX_HPP
