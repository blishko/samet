#include <cli/CommandLine.hpp>

#include <algorithm>
#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char * argv[]) {
    std::vector<std::string_view> const args(argv + std::min(argc, 1), argv + argc); // Skip the program name
    return samet::cli::run(args, std::cout, std::cerr);
}
