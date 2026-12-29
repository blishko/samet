#include <smt/Statistics.hpp>

#include <ostream>

namespace samet::smt {

void print_statistics(std::ostream & output, std::span<Statistic const> const statistics) {
    output << '(';
    std::string_view separator;
    for (auto const & [component, name, value] : statistics) {
        output << separator << ':' << component << '-' << name << ' ' << value;
        separator = " ";
    }
    output << ')' << std::endl;
}

} // namespace samet::smt
