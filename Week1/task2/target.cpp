#include <cstdlib>
#include <iostream>
#include <iterator>
#include <string>

bool starts_with(const std::string& input, const std::string& prefix) {
    return !prefix.empty() && input.size() >= prefix.size() &&
           input.compare(0, prefix.size(), prefix) == 0;
}

int main(int argc, char* argv[]) {
    // Configurable required byte sequence via CLI arg or FRACT_SEQ env var.
    std::string target_seq = "FRACT";
    if (const char* env_seq = std::getenv("FRACT_SEQ")) {
        target_seq = env_seq;
    }
    if (argc >= 2) {
        target_seq = argv[1];
    }

    // Accept input from second CLI arg or stdin.
    std::string input;
    if (argc >= 3) {
        input = argv[2];
    } else {
        input.assign(std::istreambuf_iterator<char>(std::cin),
                     std::istreambuf_iterator<char>());
    }

    if (starts_with(input, target_seq)) {
        std::cout << "MATCH: input begins with \"" << target_seq << "\"\n";
        return 1;
    }

    std::cout << "NO_MATCH\n";
    return 0;
}
