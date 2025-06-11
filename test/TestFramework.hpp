#ifndef SAMET_TEST_FRAMEWORK_HPP
#define SAMET_TEST_FRAMEWORK_HPP

#include <iostream>
#include <functional>
#include <vector>
#include <string>

// For soft failure tracking
extern thread_local int softFailureCount;

inline void logSoftFailure(std::string const & message) {
    std::cerr << "  [ EXPECT FAILED ] " << message << std::endl;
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

#define REGISTER_TEST(name) \
    void name(); \
    struct name##_Registrator { \
        name##_Registrator() { getTestRegistry().push_back({#name, name}); } \
    } name##_registrator_instance; \
    void name()

#define ASSERT_EQ(expected, actual) \
    if ((expected) != (actual)) { \
        throw TestFailure("Assertion failed: " + std::string(#expected) + " == " + std::string(#actual)); \
    }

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