#include "TestFramework.hpp"

thread_local int softFailureCount = 0;

int main() {
    int failed = 0;
    for (const auto & test : getTestRegistry()) {
        std::cout << "[ RUN      ] " << test.name << std::endl;
        softFailureCount = 0;
        try {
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

    std::cout << "\n=== Summary ===\n";
    std::cout << "Tests run: " << getTestRegistry().size() << ", Failures: " << failed << std::endl;
    return failed;
}