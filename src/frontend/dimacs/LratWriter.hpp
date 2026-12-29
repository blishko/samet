#ifndef SAMET_DIMACS_LRATWRITER_HPP
#define SAMET_DIMACS_LRATWRITER_HPP

#include <sat/ProofListener.hpp>
#include <sat/Types.hpp>

#include <cstddef>
#include <iosfwd>
#include <span>
#include <vector>

namespace samet::frontend::dimacs {

/// Writes a proof in the LRAT format. LRAT numbers the clauses of the input from 1, and the derived clauses after them.
class LratWriter : public sat::ProofListener {
public:
    LratWriter(std::ostream & output, std::size_t const input_size)
        : output(output), input_size(input_size), last_derived(input_size) {}

    void notify_input(sat::step_t, std::span<sat::Literal const> clause) override;
    /// Throws std::logic_error, because LRAT cannot express lemmas
    void notify_lemma(sat::step_t, std::span<sat::Literal const> clause) override;
    void notify_derived(sat::step_t, std::span<sat::Literal const> clause,
                        std::span<sat::step_t const> antecedents) override;
    void notify_deleted(sat::step_t, std::span<sat::Literal const> clause) override;
private:
    /// Precondition: the step was reported before
    [[nodiscard]] std::size_t number_of(sat::step_t) const;

    std::ostream & output;
    std::size_t const input_size;
    std::size_t last_input = 0;
    std::size_t last_derived;
    std::vector<std::size_t> numbers; // The LRAT number of each step
};

} // namespace samet::frontend::dimacs

#endif // SAMET_DIMACS_LRATWRITER_HPP
