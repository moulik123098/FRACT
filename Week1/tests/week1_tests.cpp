#include "fuzzer.hpp"
#include "mutator.hpp"
#include "target.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

#define REQUIRE(cond)                                                          \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "Test failed: " << #cond << " at " << __FILE__ << ":" \
                      << __LINE__ << "\n";                                     \
            std::exit(1);                                                      \
        }                                                                      \
    } while (false)

namespace {

using fract::week1::FuzzResult;
using fract::week1::FuzzerConfig;
using fract::week1::Mutator;
using fract::week1::check_prefix;
using fract::week1::parse_sequence_spec;
using fract::week1::run_prefix_fuzz_trial;

int popcount_xor(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    REQUIRE(a.size() == b.size());
    int diff_bits = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        uint8_t x = static_cast<uint8_t>(a[i] ^ b[i]);
        while (x != 0) {
            diff_bits += (x & 1u);
            x >>= 1;
        }
    }
    return diff_bits;
}

void test_target_prefix_checking() {
    auto seq = parse_sequence_spec("FRACT");
    REQUIRE(seq.size() == 5);
    REQUIRE(check_prefix(std::vector<uint8_t>{'F', 'R', 'A', 'C', 'T'}, seq));
    REQUIRE(check_prefix(std::vector<uint8_t>{'F', 'R', 'A', 'C', 'T', '!'}, seq));
    REQUIRE(!check_prefix(std::vector<uint8_t>{'F', 'R', 'A', 'C'}, seq));
    REQUIRE(!check_prefix(std::vector<uint8_t>{'X', 'R', 'A', 'C', 'T'}, seq));
    REQUIRE(!check_prefix(std::vector<uint8_t>{}, seq));

    auto hex_seq = parse_sequence_spec("hex:de ad be ef");
    REQUIRE(hex_seq == (std::vector<uint8_t>{0xde, 0xad, 0xbe, 0xef}));
    REQUIRE(check_prefix(std::vector<uint8_t>{0xde, 0xad, 0xbe, 0xef, 0x00}, hex_seq));
    REQUIRE(!check_prefix(std::vector<uint8_t>{0xde, 0xad, 0xbe, 0x00}, hex_seq));

    REQUIRE(!check_prefix(std::vector<uint8_t>{'A'}, std::vector<uint8_t>{}));
}

void test_flip_bit_strategy() {
    Mutator m(42, 1, 16);
    std::vector<uint8_t> orig = {'A', 'B', 'C', 'D'};
    for (int i = 0; i < 20; ++i) {
        std::vector<uint8_t> buf = orig;
        REQUIRE(m.flip_bit(buf));
        REQUIRE(buf.size() == orig.size());
        REQUIRE(popcount_xor(orig, buf) == 1);
    }
    std::vector<uint8_t> empty;
    REQUIRE(!m.flip_bit(empty));
}

void test_replace_byte_strategy() {
    Mutator m(99, 1, 16);
    std::vector<uint8_t> orig = {1, 2, 3, 4};
    bool saw_change = false;
    for (int i = 0; i < 30; ++i) {
        std::vector<uint8_t> buf = orig;
        REQUIRE(m.replace_byte(buf));
        REQUIRE(buf.size() == orig.size());
        int diff_bytes = 0;
        for (size_t j = 0; j < orig.size(); ++j) {
            if (orig[j] != buf[j]) ++diff_bytes;
        }
        REQUIRE(diff_bytes <= 1);
        if (diff_bytes == 1) saw_change = true;
    }
    REQUIRE(saw_change);
}

void test_insert_and_delete_strategies() {
    Mutator m(7, 1, 5);
    std::vector<uint8_t> buf = {'X', 'Y'};
    REQUIRE(m.insert_byte(buf));
    REQUIRE(buf.size() == 3);
    REQUIRE(m.insert_byte(buf));
    REQUIRE(buf.size() == 4);
    REQUIRE(m.insert_byte(buf));
    REQUIRE(buf.size() == 5);
    // At max_len == 5, insert_byte refuses to exceed bound.
    REQUIRE(!m.insert_byte(buf));

    while (buf.size() > 1) {
        const size_t before = buf.size();
        REQUIRE(m.delete_byte(buf));
        REQUIRE(buf.size() == before - 1);
    }
    // At min_len == 1, delete_byte refuses to shrink below min_len.
    REQUIRE(!m.delete_byte(buf));
}

void test_fuzzer_discovers_short_sequences() {
    FuzzerConfig cfg;
    cfg.initial_seed = {'Z'};
    cfg.min_len = 1;
    cfg.max_len = 8;
    cfg.timeout_seconds = 5.0;
    cfg.rng_seed = 123456;

    FuzzResult r1 = run_prefix_fuzz_trial(cfg, std::vector<uint8_t>{'F'});
    REQUIRE(r1.found);
    REQUIRE(check_prefix(r1.discovered_input, std::vector<uint8_t>{'F'}));

    FuzzResult r2 = run_prefix_fuzz_trial(cfg, std::vector<uint8_t>{'F', 'R'});
    REQUIRE(r2.found);
    REQUIRE(check_prefix(r2.discovered_input, std::vector<uint8_t>{'F', 'R'}));
    REQUIRE(r2.mutation_stats.total() > 0);
}

}  // namespace

int main() {
    test_target_prefix_checking();
    test_flip_bit_strategy();
    test_replace_byte_strategy();
    test_insert_and_delete_strategies();
    test_fuzzer_discovers_short_sequences();
    std::cout << "All Week 1 unit tests passed.\n";
    return 0;
}
