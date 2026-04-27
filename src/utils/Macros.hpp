#ifndef SAMET_MACROS_HPP
#define SAMET_MACROS_HPP

#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <stdexcept>
#include <string>

[[noreturn]] inline void unreachable(std::source_location const loc = std::source_location::current()) {
    throw std::logic_error(
        std::string("Location should not have been reached\n   in ") + loc.function_name() +
        "\n   at " + loc.file_name() + ":" + std::to_string(loc.line()));
}

#define SHOULD_BE_UNREACHABLE unreachable(std::source_location::current())


[[noreturn]] inline void verify_fail(
    const char* expr,
    const std::source_location& loc = std::source_location::current())
{
    std::fprintf(stderr,
                 "VERIFY failed: (%s)\n  at %s:%u in %s\n",
                 expr,
                 loc.file_name(),
                 loc.line(),
                 loc.function_name());
    std::abort();
}

inline void verify_impl(
    bool const condition,
    const char * expr,
    std::source_location const & loc = std::source_location::current())
{
    if (!condition) {
        verify_fail(expr, loc);
    }
}

#define VERIFY(expr) \
    (::verify_impl(static_cast<bool>(expr), #expr, std::source_location::current()))


#endif //SAMET_MACROS_HPP
