#ifndef SAMET_PROOFLISTENER_HPP
#define SAMET_PROOFLISTENER_HPP

#include <sat/Types.hpp>

#include <cstdint>
#include <span>

namespace samet::sat {

using step_t = std::uint32_t; // Numbers the steps of a proof from 0

/// Gets the steps of a proof while the solver runs. The spans are valid only during the call.
/// The clauses of the input and the lemmas are reported as given, maybe with repeated literals.
/// After UNSAT, the last step is a derived empty clause, even if the input contains an empty clause.
class ProofListener {
public:
    virtual ~ProofListener() = default;
    /// The next clause of the input. After UNSAT, the last ones can be missing.
    virtual void notify_input(step_t, std::span<Literal const> clause) {}
    /// A clause that the external propagator has just returned
    virtual void notify_lemma(step_t, std::span<Literal const> clause) {}
    /// Resolving the first antecedent with the others, in this order, gives the clause; each resolution has one pivot.
    /// So in the reverse order, unit propagation of the antecedents refutes the negated clause.
    virtual void notify_derived(step_t, std::span<Literal const> clause, std::span<step_t const> antecedents) {}
    /// No later step uses this one. Its literals can come in another order than before.
    /// Not every step that is no longer used is reported.
    virtual void notify_deleted(step_t, std::span<Literal const> clause) {}
};

} // namespace samet::sat

#endif // SAMET_PROOFLISTENER_HPP
