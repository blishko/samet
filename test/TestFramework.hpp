#ifndef SAMET_TEST_FRAMEWORK_HPP
#define SAMET_TEST_FRAMEWORK_HPP

#include <iostream>
#include <functional>
#include <source_location>
#include <string>
#include <vector>
#include <unistd.h>

enum class Color {
    Default,
    Red,
    Green,
    Yellow,
    Blue,
    Bold,
};

inline std::string colored(Color color, const std::string& text) {
    if (!isatty(fileno(stdout))) return text;  // No color if not a terminal

    const char* code = "";
    switch (color) {
        case Color::Red:    code = "\033[31m"; break;
        case Color::Green:  code = "\033[32m"; break;
        case Color::Yellow: code = "\033[33m"; break;
        case Color::Blue:   code = "\033[34m"; break;
        case Color::Bold:   code = "\033[1m";  break;
        case Color::Default:
        default:            return text;
    }

    const char* reset = "\033[0m";
    return std::string(code) + text + reset;
}

// For soft failure tracking
extern thread_local int softFailureCount;

inline void logSoftFailure(std::string const & message) {
    std::cerr << colored(Color::Yellow, "  [ EXPECT FAILED ] ") << message << std::endl;
    ++softFailureCount;
}

struct TestFailure : public std::runtime_error {
    explicit TestFailure(std::string const  & msg) : std::runtime_error(msg) {}
};

struct TestCase {
    std::string name;
    std::function<void()> func;
};

inline std::vector<TestCase>& getTestRegistry() {
    static std::vector<TestCase> registry;
    return registry;
}

inline void assert_eq_impl(
    auto const & expected,
    auto const & actual,
    const char * expected_str,
    const char * actual_str,
    std::source_location const loc = std::source_location::current())
{
    if (expected != actual) {
        throw TestFailure(
            std::string("Assertion failed: ") +
            expected_str + " == " + actual_str +
            '\n' + std::string(loc.file_name()) +
            ":" + std::to_string(loc.line()) +
            ":" + std::to_string(loc.column()));
    }
}

#define TEST(name) \
    void name(); \
    struct name##_Registrator { \
        name##_Registrator() { getTestRegistry().push_back({#name, name}); } \
    } name##_registrator_instance; \
    void name()

#define ASSERT_EQ(expected, actual) \
    assert_eq_impl((expected), (actual), #expected, #actual)

#define ASSERT_NEQ(expected, actual) \
    if ((expected) == (actual)) { \
        throw TestFailure("Assertion failed: " + std::string(#expected) + " != " + std::string(#actual)); \
    }

#define ASSERT_TRUE(condition) \
    if (not(condition)) { \
        throw TestFailure("Assertion failed: " + std::string(#condition) + " is not true"); \
    }

#define ASSERT_FALSE(condition) \
    if ((condition)) { \
        throw TestFailure("Assertion failed: " + std::string(#condition) + " is not false"); \
    }

#define EXPECT_EQ(expected, actual) \
    if ((expected) != (actual)) { \
        logSoftFailure("Expected " + std::string(#expected) + " == " + std::string(#actual)); \
    }

#define EXPECT_NEQ(expected, actual) \
    if ((expected) == (actual)) { \
        logSoftFailure("Expected " + std::string(#expected) + " != " + std::string(#actual)); \
    }

#define EXPECT_TRUE(condition) \
    if (!(condition)) { \
        logSoftFailure("Expected " + std::string(#condition) + " to be true"); \
    }

#define EXPECT_FALSE(condition) \
    if ((condition)) { \
        logSoftFailure("Expected " + std::string(#condition) + " to be false"); \
    }

#endif // SAMET_TEST_FRAMEWORK_HPP