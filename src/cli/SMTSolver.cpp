#include <iostream>
#include <filesystem>

#include <frontend/smt/Interpreter.hpp>

using namespace samet;

int main( int argc, char * argv[] ) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <filepath>\n";
        return 1;
    }

    std::filesystem::path const filepath = argv[1];

    frontend::smt::Interpreter().interpret_file(filepath);
    return 0;
}
