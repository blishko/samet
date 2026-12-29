#ifndef SAMET_STATISTICS_HPP
#define SAMET_STATISTICS_HPP

#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>
#include <vector>

namespace samet::smt {

/// A named counter reported by one of the components of the solver.
/// `component` and `name` must refer to static storage, such as string literals.
struct Statistic {
    std::string_view component;
    std::string_view name;
    std::uint64_t value;
};

/// Appends the counters of a component. Its statistics must provide for_each, calling f(name, value) for each counter.
template<typename TStatistics>
void collect(std::vector<Statistic> & out, std::string_view const component, TStatistics const & statistics) {
    statistics.for_each([&](std::string_view const name, std::uint64_t const value) {
        out.push_back({.component = component, .name = name, .value = value});
    });
}

/// Prints the statistics on one line, in the format of the response to (get-info :all-statistics)
void print_statistics(std::ostream & output, std::span<Statistic const> statistics);

} // namespace samet::smt

#endif // SAMET_STATISTICS_HPP
