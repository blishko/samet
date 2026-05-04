#ifndef SAMET_SIMPLEX_HPP
#define SAMET_SIMPLEX_HPP

#include "Bound.hpp"
#include "Handle.hpp"
#include "Polynomial.hpp"

#include <numbers/Rationals.hpp>

#include <memory>
#include <vector>

namespace samet::smt::arithmetic {
class Simplex {
public:
    struct Conflict {
        std::vector<OwnedBound> participants;
    };
    enum class Result {UNKNOWN, SATISFIABLE, UNSATISFIABLE};
    Simplex();
    ~Simplex();
    Simplex(Simplex&&) noexcept;
    Simplex& operator=(Simplex&&) noexcept;
    Simplex(const Simplex&) = delete;
    Simplex& operator=(const Simplex&) = delete;

    Handle declare_var();
    Handle declare_polynomial(Polynomial<Handle>);

    void add_strict_lower_bound(Handle, Rational);
    void add_nonstrict_lower_bound(Handle, Rational);
    void add_strict_upper_bound(Handle, Rational);
    void add_nonstrict_upper_bound(Handle, Rational);

    void make_checkpoint();
    void back_track_to_last_checkpoint();
    Result check_satisfiability();
    Conflict get_conflict();
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace

#endif // SAMET_SIMPLEX_HPP
