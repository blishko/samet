#ifndef SAMET_TODO_HPP
#define SAMET_TODO_HPP

#include <source_location>
#include <stdexcept>
#include <string>

[[noreturn]] inline void todo(std::source_location loc = std::source_location::current()) {
    throw std::logic_error(
        std::string("Missing implementation\n   in ") + loc.function_name() +
        "\n   at " + loc.file_name() + ":" + std::to_string(loc.line()));
}

#define TODO todo(std::source_location::current())

#endif // SAMET_TODO_HPP
