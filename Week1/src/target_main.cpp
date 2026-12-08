#include "target.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog << " [options]\n"
              << "Options:\n"
              << "  --seq <str>     Required byte prefix (or 'hex:<bytes>'; default: env FRACT_TARGET_SEQ or \"FRACT\")\n"
              << "  --hex <hex>     Required byte prefix as hex\n"
              << "  --input <str>   Provide input directly on CLI (otherwise reads stdin)\n"
              << "  --file <path>   Read input bytes from file\n"
              << "  --crash         Abort with SIGABRT when the target sequence matches\n"
              << "  --help          Show this help message\n";
}

std::vector<uint8_t> read_stream(std::istream& in) {
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in),
                                std::istreambuf_iterator<char>());
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string seq_spec = "FRACT";
    bool seq_is_hex = false;
    if (const char* env_seq = std::getenv("FRACT_TARGET_SEQ")) {
        seq_spec = env_seq;
    }

    bool has_direct_input = false;
    std::string direct_input;
    std::string file_path;
    bool crash_on_match = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--seq" && i + 1 < argc) {
            seq_spec = argv[++i];
            seq_is_hex = false;
        } else if (arg == "--hex" && i + 1 < argc) {
            seq_spec = argv[++i];
            seq_is_hex = true;
        } else if (arg == "--input" && i + 1 < argc) {
            direct_input = argv[++i];
            has_direct_input = true;
        } else if (arg == "--file" && i + 1 < argc) {
            file_path = argv[++i];
        } else if (arg == "--crash") {
            crash_on_match = true;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            print_usage(argv[0]);
            return 2;
        }
    }

    std::vector<uint8_t> expected;
    try {
        expected = fract::week1::parse_sequence_spec(seq_spec, seq_is_hex);
    } catch (const std::exception& e) {
        std::cerr << "Invalid target sequence: " << e.what() << "\n";
        return 2;
    }

    if (expected.empty()) {
        std::cerr << "Target sequence must not be empty.\n";
        return 2;
    }

    std::vector<uint8_t> input;
    if (has_direct_input) {
        input.assign(direct_input.begin(), direct_input.end());
    } else if (!file_path.empty()) {
        std::ifstream ifs(file_path, std::ios::binary);
        if (!ifs) {
            std::cerr << "Failed to open input file: " << file_path << "\n";
            return 2;
        }
        input = read_stream(ifs);
    } else {
        input = read_stream(std::cin);
    }

    if (fract::week1::check_prefix(input, expected)) {
        std::cout << "TARGET_MATCH: input begins with sequence "
                  << fract::week1::format_escaped(expected)
                  << " (" << fract::week1::format_hex(expected) << ")\n";
        if (crash_on_match) {
            std::abort();
        }
        return 1;
    }

    std::cout << "NO_MATCH\n";
    return 0;
}
