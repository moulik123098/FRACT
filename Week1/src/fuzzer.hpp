#pragma once

#include "mutator.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace fract::week1 {

struct FuzzerConfig {
    std::vector<uint8_t> initial_seed = {'A'};
    size_t min_len = 1;
    size_t max_len = 16;
    uint32_t mutations_per_iter = 1;
    uint64_t max_iterations = 0;      // 0 means unlimited (bounded by timeout)
    double timeout_seconds = 10.0;    // <= 0 means no time limit
    uint64_t rng_seed = 0x9e3779b97f4a7c15ULL;
};

struct FuzzResult {
    bool found = false;
    uint64_t iterations = 0;
    double elapsed_ms = 0.0;
    double execs_per_sec = 0.0;
    std::vector<uint8_t> discovered_input;
    MutationStats mutation_stats;
};

/**
 * @brief Runs a single basic mutation-based fuzzing trial against `target_fn`.
 *
 * `target_fn` returns true when the input satisfies the target condition.
 */
FuzzResult run_fuzzer(
    const FuzzerConfig& config,
    const std::function<bool(const std::vector<uint8_t>&)>& target_fn);

/**
 * @brief Convenience overload that checks directly against `expected_prefix`.
 */
FuzzResult run_prefix_fuzz_trial(const FuzzerConfig& config,
                                 const std::vector<uint8_t>& expected_prefix);

}  // namespace fract::week1
