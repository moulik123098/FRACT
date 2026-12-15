#include "packet_parser.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unistd.h>
#include <vector>

#ifdef __AFL_FUZZ_TESTCASE_LEN
__AFL_FUZZ_INIT();
#endif

static std::vector<uint8_t> read_input(int argc, char* argv[]) {
    if (argc >= 2) {
        std::ifstream ifs(argv[1], std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(ifs),
                                    std::istreambuf_iterator<char>());
    }
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(std::cin),
                                std::istreambuf_iterator<char>());
}

int main(int argc, char* argv[]) {
#ifdef __AFL_HAVE_MANUAL_CONTROL
    __AFL_INIT();
#endif

#ifdef __AFL_FUZZ_TESTCASE_LEN
    // AFL++ persistent + shared-memory mode for fast in-process fuzzing.
    unsigned char* buf = __AFL_FUZZ_TESTCASE_BUF;
    while (__AFL_LOOP(10000)) {
        int len = __AFL_FUZZ_TESTCASE_LEN;
        if (len > 0) {
            parse_packet(buf, static_cast<size_t>(len));
        }
    }
#else
    // Fallback for standard forkserver (stdin / @@ file input) or standalone testing.
    std::vector<uint8_t> data = read_input(argc, argv);
    if (!data.empty()) {
        parse_packet(data.data(), data.size());
    }
#endif
    return 0;
}
