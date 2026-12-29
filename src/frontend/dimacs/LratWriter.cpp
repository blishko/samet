#include <frontend/dimacs/LratWriter.hpp>

#include <utils/Macros.hpp>

#include <ostream>
#include <ranges>
#include <stdexcept>

namespace samet::frontend::dimacs {

void LratWriter::notify_input(sat::step_t const step, std::span<sat::Literal const>) {
    VERIFY(step == numbers.size());
    VERIFY(last_input < input_size); // Otherwise, a derived clause would have the same number
    numbers.push_back(++last_input);
}

void LratWriter::notify_lemma(sat::step_t, std::span<sat::Literal const>) {
    throw std::logic_error("A proof in the LRAT format cannot contain lemmas");
}

void LratWriter::notify_derived(sat::step_t const step, std::span<sat::Literal const> const clause,
                                std::span<sat::step_t const> const antecedents) {
    VERIFY(step == numbers.size());
    output << ++last_derived << ' ';
    for (sat::Literal const l : clause) { output << (l.is_negated() ? "-" : "") << l.var().index + 1 << ' '; }
    output << "0 ";
    // LRAT wants the order of unit propagation
    for (sat::step_t const antecedent : antecedents | std::views::reverse) { output << number_of(antecedent) << ' '; }
    output << "0\n";
    numbers.push_back(last_derived);
}

void LratWriter::notify_deleted(sat::step_t const step, std::span<sat::Literal const>) {
    output << last_derived << " d " << number_of(step) << " 0\n";
}

std::size_t LratWriter::number_of(sat::step_t const step) const {
    VERIFY(step < numbers.size());
    return numbers[step];
}

} // namespace samet::frontend::dimacs
