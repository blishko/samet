#include <frontend/smt/Interpreter.hpp>

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <span>
#include <string_view>

using namespace samet;

int main( int argc, char * argv[] ) {
    std::span<char *> args(argv, static_cast<std::size_t>(argc));
    if (not args.empty()) { args = args.subspan(1); } // Skip the program name
    bool const print_statistics = not args.empty() and std::string_view(args.front()) == "--stats";
    if (print_statistics) { args = args.subspan(1); }
    if (args.size() != 1) {
        std::cerr << "Usage: samet [--stats] <filepath>\n";
        return 1;
    }

    std::filesystem::path const filepath = args.front();

    frontend::smt::Interpreter(print_statistics ? &std::cerr : nullptr).interpret_file(filepath);
    return 0;
}
