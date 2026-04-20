#ifndef SAMET_MACROS_HPP
#define SAMET_MACROS_HPP

#include <source_location>
#include <stdexcept>
#include <string>

[[noreturn]] inline void unreachable(std::source_location const loc = std::source_location::current()) {
    throw std::logic_error(
        std::string("Location should not have been reached\n   in ") + loc.function_name() +
        "\n   at " + loc.file_name() + ":" + std::to_string(loc.line()));
}

#define SHOULD_BE_UNREACHABLE unreachable(std::source_location::current())



#endif //SAMET_MACROS_HPP
