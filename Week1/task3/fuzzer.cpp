#include "target.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// ---------------- SanitizerCoverage Hooks ----------------

static constexpr uint32_t kMaxGuards = 4096;
static uint8_t g_global_cov[kMaxGuards];
static uint32_t g_num_guards = 0;
static bool g_collect_cov = false;
static bool g_new_cov = false;

extern "C" void __sanitizer_cov_trace_pc_guard_init(uint32_t* start,
                                                    uint32_t* stop) {
    if (start == stop || *start) return;
    for (uint32_t* x = start; x < stop; ++x) {
        if (g_num_guards + 1 < kMaxGuards) {
            *x = ++g_num_guards;
        }
    }
}

extern "C" void __sanitizer_cov_trace_pc_guard(uint32_t* guard) {
    if (!g_collect_cov) return;
    uint32_t id = *guard;
    if (id != 0 && !g_global_cov[id]) {
        g_global_cov[id] = 1;
        g_new_cov = true;
    }
}

static void reset_coverage(bool collect_coverage) {
    g_collect_cov = collect_coverage;
    g_new_cov = false;
    std::fill(g_global_cov, g_global_cov + g_num_guards + 1, 0);
}

// ---------------- Mutation Strategies ----------------

void flip_bit(std::vector<uint8_t>& buf, std::mt19937_64& rng) {
    if (buf.empty()) return;
    size_t idx = rng() % buf.size();
    buf[idx] ^= static_cast<uint8_t>(1u << (rng() & 7u));
}

void replace_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng) {
    if (buf.empty()) return;
    buf[rng() % buf.size()] = static_cast<uint8_t>(rng() & 0xffu);
}

void insert_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng, size_t max_len) {
    if (buf.size() >= max_len) return;
    size_t pos = rng() % (buf.size() + 1);
    buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(pos),
               static_cast<uint8_t>(rng() & 0xffu));
}

void delete_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng, size_t min_len) {
    if (buf.size() <= min_len) return;
    buf.erase(buf.begin() + static_cast<std::ptrdiff_t>(rng() % buf.size()));
}

void mutate(std::vector<uint8_t>& buf, std::mt19937_64& rng,
            size_t min_len, size_t max_len) {
    switch (rng() % 4) {
        case 0: flip_bit(buf, rng); break;
        case 1: replace_byte(buf, rng); break;
        case 2: insert_byte(buf, rng, max_len); break;
        case 3: delete_byte(buf, rng, min_len); break;
    }
}

// ---------------- Fuzzing Engine ----------------

struct TrialResult {
    bool found = false;
    int max_depth = 0;
    double elapsed_ms = 0.0;
    uint64_t iterations = 0;
    size_t corpus_size = 1;
};

TrialResult run_fuzzer(const std::vector<uint8_t>& expected,
                       int num_conditions,
                       bool coverage_guided,
                       double timeout_sec,
                       uint64_t seed) {
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();

    const size_t min_len = 1;
    const size_t max_len = std::max<size_t>(16, static_cast<size_t>(num_conditions) * 2);
    std::mt19937_64 rng(seed);

    reset_coverage(coverage_guided);

    std::vector<std::vector<uint8_t>> corpus;
    std::vector<uint8_t> current = {'s', 'e', 'e', 'd'};
    corpus.push_back(current);

    int max_depth = 0;
    uint64_t iters = 0;

    while (true) {
        ++iters;
        if (iters > 1) {
            if (coverage_guided) {
                current = corpus[rng() % corpus.size()];
            }
            mutate(current, rng, min_len, max_len);
        }

        int depth = 0;
        g_new_cov = false;
        bool ok = check_sequential_target(current.data(), current.size(),
                                          expected.data(), num_conditions, &depth);
        max_depth = std::max(max_depth, depth);

        if (coverage_guided && g_new_cov) {
            corpus.push_back(current);
        }

        if (ok) {
            double ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();
            return {true, max_depth, ms, iters, corpus.size()};
        }

        if ((iters & 0x3FFFu) == 0) {
            double sec = std::chrono::duration<double>(clock::now() - start).count();
            if (sec >= timeout_sec) {
                return {false, max_depth, sec * 1000.0, iters, corpus.size()};
            }
        }
    }
}

int main() {
    const std::string secret_str = "FRACT_HYBRID_FUZ";
    const std::vector<uint8_t> secret(secret_str.begin(), secret_str.end());

    const std::vector<int> condition_counts = {1, 2, 3, 4, 5, 6, 8};
    const int trials = 5;
    const double timeout_sec = 2.5;
    const uint64_t base_seed = 2026;

    std::cout << "Basic vs Coverage-Guided Fuzzer (" << trials
              << " trials each, " << timeout_sec << "s timeout, "
              << g_num_guards << " guards)\n\n";
    std::cout << std::left << std::setw(12) << "Conditions"
              << std::setw(18) << "Mode"
              << std::setw(10) << "Success"
              << std::setw(14) << "MeanTime(ms)"
              << std::setw(14) << "MeanIters"
              << "AvgMaxDepth\n";
    std::cout << std::string(78, '-') << "\n";

    for (int n : condition_counts) {
        for (bool cov : {false, true}) {
            int hits = 0;
            double sum_ms = 0.0;
            double sum_iters = 0.0;
            double sum_depth = 0.0;

            for (int t = 1; t <= trials; ++t) {
                uint64_t seed = base_seed ^ (static_cast<uint64_t>(n) * 0x9e3779b97f4a7c15ULL) ^
                                (static_cast<uint64_t>(t) * 0xbf58476d1ce4e5b9ULL);
                TrialResult r = run_fuzzer(secret, n, cov, timeout_sec, seed);
                if (r.found) {
                    ++hits;
                    sum_ms += r.elapsed_ms;
                    sum_iters += static_cast<double>(r.iterations);
                }
                sum_depth += r.max_depth;
            }

            std::cout << std::left << std::setw(12) << n
                      << std::setw(18) << (cov ? "coverage_guided" : "basic")
                      << std::setw(10) << (std::to_string(hits) + "/" + std::to_string(trials));
            if (hits > 0) {
                std::cout << std::fixed << std::setprecision(3)
                          << std::setw(14) << (sum_ms / hits)
                          << std::setprecision(1) << std::setw(14) << (sum_iters / hits);
            } else {
                std::cout << std::setw(14) << "TIMEOUT" << std::setw(14) << "-";
            }
            std::cout << std::fixed << std::setprecision(2) << (sum_depth / trials) << "\n";
        }
    }
    return 0;
}
