#include "TestFramework.hpp"

int main() {
    int failed = 0;
    for (const auto & test : getTestRegistry()) {
        std::cout << "[ RUN      ] " << test.name << std::endl;
        try {
            test.func();
            std::cout << "[       OK ] " << test.name << std::endl;
        } catch (const TestFailure& e) {
            std::cerr << "[  FAILED  ] " << test.name << "\n  Reason: " << e.what() << std::endl;
            failed++;
        } catch (const std::exception& e) {
            std::cerr << "[  ERROR   ] " << test.name << "\n  Exception: " << e.what() << std::endl;
            failed++;
        } catch (...) {
            std::cerr << "[  ERROR   ] " << test.name << "\n  Unknown error occurred." << std::endl;
            failed++;
        }
    }

    std::cout << "\n=== Summary ===\n";
    std::cout << "Tests run: " << getTestRegistry().size() << ", Failures: " << failed << std::endl;
    return failed;
}