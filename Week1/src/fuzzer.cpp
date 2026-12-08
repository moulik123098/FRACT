#include "fuzzer.hpp"
#include "target.hpp"

#include <algorithm>
#include <chrono>

namespace fract::week1 {

namespace {

template <typename TargetCallable>
FuzzResult run_fuzzer_impl(const FuzzerConfig& config, TargetCallable&& target_fn) {
    using clock = std::chrono::steady_clock;

    FuzzResult result;
    const auto start = clock::now();

    std::vector<uint8_t> current = config.initial_seed;
    if (current.size() < config.min_len) {
        current.resize(config.min_len, 'A');
    } else if (current.size() > config.max_len) {
        current.resize(config.max_len);
    }

    Mutator mutator(config.rng_seed, config.min_len, config.max_len);
    const uint32_t m_per_iter = std::max<uint32_t>(1, config.mutations_per_iter);

    // Check initial seed first as iteration 1.
    uint64_t iter = 1;
    if (target_fn(current)) {
        const auto end = clock::now();
        result.found = true;
        result.iterations = iter;
        result.elapsed_ms =
            std::chrono::duration<double, std::milli>(end - start).count();
        result.execs_per_sec =
            result.elapsed_ms > 0.0 ? (iter * 1000.0 / result.elapsed_ms) : 0.0;
        result.discovered_input = current;
        result.mutation_stats = mutator.stats();
        return result;
    }

    const bool has_timeout = config.timeout_seconds > 0.0;
    const auto timeout_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double>(std::max(0.0, config.timeout_seconds)));

    while (true) {
        if (config.max_iterations > 0 && iter >= config.max_iterations) {
            break;
        }
        // Check clock periodically to avoid syscall overhead on every iteration.
        if (has_timeout && (iter & 0x3FFFu) == 0) {
            if ((clock::now() - start) >= timeout_ns) {
                break;
            }
        }

        mutator.mutate_n(current, m_per_iter);
        ++iter;

        if (target_fn(current)) {
            const auto end = clock::now();
            result.found = true;
            result.iterations = iter;
            result.elapsed_ms =
                std::chrono::duration<double, std::milli>(end - start).count();
            result.execs_per_sec =
                result.elapsed_ms > 0.0 ? (iter * 1000.0 / result.elapsed_ms) : 0.0;
            result.discovered_input = std::move(current);
            result.mutation_stats = mutator.stats();
            return result;
        }
    }

    const auto end = clock::now();
    result.found = false;
    result.iterations = iter;
    result.elapsed_ms =
        std::chrono::duration<double, std::milli>(end - start).count();
    result.execs_per_sec =
        result.elapsed_ms > 0.0 ? (iter * 1000.0 / result.elapsed_ms) : 0.0;
    result.mutation_stats = mutator.stats();
    return result;
}

}  // namespace

FuzzResult run_fuzzer(
    const FuzzerConfig& config,
    const std::function<bool(const std::vector<uint8_t>&)>& target_fn) {
    return run_fuzzer_impl(config, target_fn);
}

FuzzResult run_prefix_fuzz_trial(const FuzzerConfig& config,
                                 const std::vector<uint8_t>& expected_prefix) {
    return run_fuzzer_impl(config, [&expected_prefix](const std::vector<uint8_t>& buf) {
        return check_prefix(buf, expected_prefix);
    });
}

}  // namespace fract::week1
