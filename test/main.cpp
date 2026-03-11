#include "TestFramework.hpp"

#include <print>

thread_local int softFailureCount = 0;

int main(int const argc, char** argv) {
    std::string filter;
    if (argc > 1) {
        filter = argv[1];
    }

    int failed = 0;
    int ran = 0;
    for (const auto & test : getTestRegistry()) {
        if (not filter.empty() and test.name.find(filter) == std::string::npos) { continue; }
        std::cout << "[ RUN      ] " << test.name << std::endl;
        softFailureCount = 0;
        try {
            ++ran;
            test.func();
            if (softFailureCount > 0) {
                std::cout << colored(Color::Red, "[  FAILED  ] ") << test.name << " (with " << softFailureCount << " expectation failure(s))" << std::endl;
                failed++;
            } else {
                std::cout << colored(Color::Green, "[       OK ] ") << test.name << std::endl;
            }

        } catch (const TestFailure& e) {
            std::cerr << colored(Color::Red, "[  FAILED  ] ") << test.name << "\n  Reason: " << e.what() << std::endl;
            failed++;
        } catch (const std::exception& e) {
            std::cerr << colored(Color::Yellow, "[  ERROR   ] ") << test.name << "\n  Exception: " << e.what() << std::endl;
            failed++;
        } catch (...) {
            std::cerr << colored(Color::Yellow, "[  ERROR   ] ") << test.name << "\n  Unknown error occurred." << std::endl;
            failed++;
        }
    }

    std::println("");
    std::println("=== Summary ===");
    std::println("Ran {} tests (out of {}), Failures: {}", ran, getTestRegistry().size(), failed);
    std::cout.flush();
    return failed;
}