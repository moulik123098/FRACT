#include "fuzzer.hpp"
#include "target.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

using fract::week1::FuzzResult;
using fract::week1::FuzzerConfig;
using fract::week1::format_escaped;
using fract::week1::format_hex;
using fract::week1::parse_sequence_spec;
using fract::week1::run_prefix_fuzz_trial;

struct CliOptions {
    std::string seq_spec = "FR";
    bool seq_is_hex = false;
    std::string seed_spec = "seed";
    bool seed_is_hex = false;

    uint32_t trials = 5;
    uint32_t mutations_per_iter = 1;
    size_t min_len = 1;
    size_t max_len = 16;
    uint64_t max_iterations = 0;
    double timeout_seconds = 5.0;
    uint64_t rng_seed = 0;

    bool experiment_mode = false;
    std::string base_seq = "FRACT";
    std::vector<size_t> lengths = {1, 2, 3, 4};
    std::vector<std::string> explicit_seqs;
    std::string csv_path;
};

struct TrialSummary {
    size_t length = 0;
    std::vector<uint8_t> target;
    std::vector<FuzzResult> results;
};

void print_usage(const char* prog) {
    std::cerr
        << "Usage: " << prog << " [options]\n"
        << "Single-target mode options:\n"
        << "  --seq <str>            Target byte prefix (or 'hex:<bytes>', default: \"FR\")\n"
        << "  --hex <hex>            Target byte prefix as hex\n"
        << "  --seed <str>           Initial seed input (or 'hex:<bytes>', default: \"seed\")\n"
        << "  --trials <n>           Number of trials to run (default: 5)\n"
        << "  --mutations <n>        Mutations applied per iteration (default: 1)\n"
        << "  --min-len <n>          Minimum mutated input length (default: 1)\n"
        << "  --max-len <n>          Maximum mutated input length (default: 16)\n"
        << "  --max-iters <n>        Max iterations per trial, 0=unlimited (default: 0)\n"
        << "  --timeout <sec>        Timeout per trial in seconds (default: 5.0)\n"
        << "  --rng-seed <n>         Base RNG seed, 0=random_device (default: 0)\n"
        << "\nExperiment mode options (scaling across sequence lengths):\n"
        << "  --experiment           Run multi-length scaling experiment\n"
        << "  --base-seq <str>       Base sequence sliced into prefixes (default: \"FRACT\")\n"
        << "  --lengths <l1,l2,...>  Comma-separated lengths to test (default: 1,2,3,4)\n"
        << "  --seqs <s1,s2,...>     Explicit comma-separated target sequences\n"
        << "  --csv <path>           Write per-trial results to CSV file\n"
        << "  --help                 Show this help message\n";
}

std::vector<std::string> split_csv_list(const std::string& s) {
    std::vector<std::string> parts;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (!item.empty()) {
            parts.push_back(item);
        }
    }
    return parts;
}

uint64_t resolve_base_rng_seed(uint64_t requested) {
    if (requested != 0) {
        return requested;
    }
    std::random_device rd;
    return (static_cast<uint64_t>(rd()) << 32) ^ static_cast<uint64_t>(rd());
}

uint64_t mix_seed(uint64_t base, uint64_t group_idx, uint64_t trial_idx) {
    uint64_t x = base ^ (group_idx * 0x9e3779b97f4a7c15ULL) ^
                 (trial_idx * 0xbf58476d1ce4e5b9ULL);
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x == 0 ? 1 : x;
}

std::vector<FuzzResult> execute_trials(const std::vector<uint8_t>& target,
                                       const CliOptions& opts,
                                       uint64_t base_seed,
                                       uint64_t group_idx) {
    std::vector<FuzzResult> results;
    results.reserve(opts.trials);

    for (uint32_t t = 0; t < opts.trials; ++t) {
        FuzzerConfig cfg;
        cfg.initial_seed = parse_sequence_spec(opts.seed_spec, opts.seed_is_hex);
        cfg.min_len = opts.min_len;
        cfg.max_len = std::max(opts.max_len, target.size());
        cfg.mutations_per_iter = opts.mutations_per_iter;
        cfg.max_iterations = opts.max_iterations;
        cfg.timeout_seconds = opts.timeout_seconds;
        cfg.rng_seed = mix_seed(base_seed, group_idx, t);

        FuzzResult r = run_prefix_fuzz_trial(cfg, target);
        results.push_back(std::move(r));
    }
    return results;
}

void print_trial_details(const std::vector<uint8_t>& target,
                         const std::vector<FuzzResult>& results) {
    std::cout << "Target sequence (" << target.size() << " byte"
              << (target.size() == 1 ? "" : "s") << "): "
              << format_escaped(target) << " [" << format_hex(target) << "]\n";

    std::vector<double> hit_times_ms;
    std::vector<uint64_t> hit_iters;

    for (size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        std::cout << "  Trial " << std::setw(2) << (i + 1) << ": "
                  << (r.found ? "FOUND  " : "TIMEOUT")
                  << " | time=" << std::fixed << std::setprecision(3) << std::setw(9)
                  << r.elapsed_ms << " ms"
                  << " | iters=" << std::setw(10) << r.iterations
                  << " | rate=" << std::setprecision(0) << std::setw(9) << r.execs_per_sec
                  << " exec/s";
        if (r.found) {
            std::cout << " | input=" << format_escaped(r.discovered_input);
            hit_times_ms.push_back(r.elapsed_ms);
            hit_iters.push_back(r.iterations);
        }
        std::cout << "\n";
    }

    std::cout << "  Summary: " << hit_times_ms.size() << "/" << results.size() << " succeeded";
    if (!hit_times_ms.empty()) {
        std::sort(hit_times_ms.begin(), hit_times_ms.end());
        std::sort(hit_iters.begin(), hit_iters.end());
        const double mean_ms =
            std::accumulate(hit_times_ms.begin(), hit_times_ms.end(), 0.0) /
            static_cast<double>(hit_times_ms.size());
        const double median_ms = hit_times_ms[hit_times_ms.size() / 2];
        const double mean_iters =
            std::accumulate(hit_iters.begin(), hit_iters.end(), 0.0) /
            static_cast<double>(hit_iters.size());

        std::cout << std::fixed << std::setprecision(3)
                  << " | min=" << hit_times_ms.front() << " ms"
                  << " | median=" << median_ms << " ms"
                  << " | mean=" << mean_ms << " ms"
                  << " | max=" << hit_times_ms.back() << " ms"
                  << " | mean_iters=" << std::setprecision(1) << mean_iters;
    }
    std::cout << "\n\n";
}

void print_experiment_table(const std::vector<TrialSummary>& summaries) {
    std::cout << "=== Scaling Summary ===\n";
    std::cout << std::left << std::setw(8) << "Length"
              << std::setw(14) << "Target"
              << std::setw(10) << "Success"
              << std::setw(14) << "Mean(ms)"
              << std::setw(14) << "Median(ms)"
              << std::setw(14) << "Max(ms)"
              << std::setw(16) << "MeanIters"
              << "Exec/s\n";
    std::cout << std::string(96, '-') << "\n";

    for (const auto& s : summaries) {
        std::vector<double> hit_ms;
        std::vector<uint64_t> hit_iters;
        double total_iters = 0.0;
        double total_ms = 0.0;
        for (const auto& r : s.results) {
            total_iters += static_cast<double>(r.iterations);
            total_ms += r.elapsed_ms;
            if (r.found) {
                hit_ms.push_back(r.elapsed_ms);
                hit_iters.push_back(r.iterations);
            }
        }
        std::sort(hit_ms.begin(), hit_ms.end());

        std::ostringstream succ;
        succ << hit_ms.size() << "/" << s.results.size();

        std::cout << std::left << std::setw(8) << s.length
                  << std::setw(14) << format_escaped(s.target)
                  << std::setw(10) << succ.str();

        if (!hit_ms.empty()) {
            const double mean_ms =
                std::accumulate(hit_ms.begin(), hit_ms.end(), 0.0) /
                static_cast<double>(hit_ms.size());
            const double median_ms = hit_ms[hit_ms.size() / 2];
            const double mean_iters =
                std::accumulate(hit_iters.begin(), hit_iters.end(), 0.0) /
                static_cast<double>(hit_iters.size());
            std::cout << std::fixed << std::setprecision(3)
                      << std::setw(14) << mean_ms
                      << std::setw(14) << median_ms
                      << std::setw(14) << hit_ms.back()
                      << std::setprecision(1) << std::setw(16) << mean_iters;
        } else {
            std::cout << std::setw(14) << "N/A"
                      << std::setw(14) << "N/A"
                      << std::setw(14) << "N/A"
                      << std::setw(16) << "N/A";
        }
        const double rate = total_ms > 0.0 ? (total_iters * 1000.0 / total_ms) : 0.0;
        std::cout << std::fixed << std::setprecision(0) << rate << "\n";
    }
}

bool write_csv(const std::string& path, const std::vector<TrialSummary>& summaries) {
    std::ofstream ofs(path);
    if (!ofs) {
        std::cerr << "Failed to write CSV to " << path << "\n";
        return false;
    }
    ofs << "length,target_hex,trial,found,elapsed_ms,iterations,execs_per_sec,"
           "bit_flips,byte_replacements,byte_insertions,byte_deletions\n";
    for (const auto& s : summaries) {
        const std::string hex = format_hex(s.target);
        for (size_t i = 0; i < s.results.size(); ++i) {
            const auto& r = s.results[i];
            ofs << s.length << ",\"" << hex << "\"," << (i + 1) << ","
                << (r.found ? 1 : 0) << ","
                << std::fixed << std::setprecision(6) << r.elapsed_ms << ","
                << r.iterations << ","
                << std::setprecision(2) << r.execs_per_sec << ","
                << r.mutation_stats.bit_flips << ","
                << r.mutation_stats.byte_replacements << ","
                << r.mutation_stats.byte_insertions << ","
                << r.mutation_stats.byte_deletions << "\n";
        }
    }
    return true;
}

bool parse_args(int argc, char* argv[], CliOptions& opts) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            std::exit(0);
        } else if (arg == "--seq" && i + 1 < argc) {
            opts.seq_spec = argv[++i];
            opts.seq_is_hex = false;
        } else if (arg == "--hex" && i + 1 < argc) {
            opts.seq_spec = argv[++i];
            opts.seq_is_hex = true;
        } else if (arg == "--seed" && i + 1 < argc) {
            opts.seed_spec = argv[++i];
            opts.seed_is_hex = false;
        } else if (arg == "--trials" && i + 1 < argc) {
            opts.trials = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--mutations" && i + 1 < argc) {
            opts.mutations_per_iter = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--min-len" && i + 1 < argc) {
            opts.min_len = std::stoull(argv[++i]);
        } else if (arg == "--max-len" && i + 1 < argc) {
            opts.max_len = std::stoull(argv[++i]);
        } else if (arg == "--max-iters" && i + 1 < argc) {
            opts.max_iterations = std::stoull(argv[++i]);
        } else if (arg == "--timeout" && i + 1 < argc) {
            opts.timeout_seconds = std::stod(argv[++i]);
        } else if (arg == "--rng-seed" && i + 1 < argc) {
            opts.rng_seed = std::stoull(argv[++i]);
        } else if (arg == "--experiment") {
            opts.experiment_mode = true;
        } else if (arg == "--base-seq" && i + 1 < argc) {
            opts.base_seq = argv[++i];
        } else if (arg == "--lengths" && i + 1 < argc) {
            opts.lengths.clear();
            for (const auto& item : split_csv_list(argv[++i])) {
                opts.lengths.push_back(std::stoull(item));
            }
        } else if (arg == "--seqs" && i + 1 < argc) {
            opts.explicit_seqs = split_csv_list(argv[++i]);
        } else if (arg == "--csv" && i + 1 < argc) {
            opts.csv_path = argv[++i];
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    CliOptions opts;
    try {
        if (!parse_args(argc, argv, opts)) {
            print_usage(argv[0]);
            return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << "Argument error: " << e.what() << "\n";
        return 2;
    }

    if (opts.trials == 0) {
        std::cerr << "--trials must be >= 1\n";
        return 2;
    }

    const uint64_t base_seed = resolve_base_rng_seed(opts.rng_seed);
    std::cout << "FRACT Week 1 Mutation Fuzzer (base_rng_seed=" << base_seed
              << ", mutations_per_iter=" << opts.mutations_per_iter
              << ", len_bounds=[" << opts.min_len << "," << opts.max_len << "]"
              << ", timeout=" << opts.timeout_seconds << "s)\n\n";

    std::vector<TrialSummary> summaries;

    try {
        if (!opts.experiment_mode) {
            std::vector<uint8_t> target =
                parse_sequence_spec(opts.seq_spec, opts.seq_is_hex);
            if (target.empty()) {
                std::cerr << "Target sequence must not be empty.\n";
                return 2;
            }
            TrialSummary s;
            s.length = target.size();
            s.target = target;
            s.results = execute_trials(target, opts, base_seed, 0);
            print_trial_details(s.target, s.results);
            summaries.push_back(std::move(s));
        } else if (!opts.explicit_seqs.empty()) {
            for (size_t idx = 0; idx < opts.explicit_seqs.size(); ++idx) {
                std::vector<uint8_t> target =
                    parse_sequence_spec(opts.explicit_seqs[idx], false);
                TrialSummary s;
                s.length = target.size();
                s.target = target;
                s.results = execute_trials(target, opts, base_seed, idx);
                print_trial_details(s.target, s.results);
                summaries.push_back(std::move(s));
            }
            print_experiment_table(summaries);
        } else {
            std::vector<uint8_t> base_bytes =
                parse_sequence_spec(opts.base_seq, false);
            if (base_bytes.empty()) {
                std::cerr << "--base-seq must not be empty.\n";
                return 2;
            }
            for (size_t idx = 0; idx < opts.lengths.size(); ++idx) {
                const size_t len = opts.lengths[idx];
                if (len == 0) continue;
                std::vector<uint8_t> target;
                target.reserve(len);
                for (size_t j = 0; j < len; ++j) {
                    target.push_back(base_bytes[j % base_bytes.size()]);
                }
                TrialSummary s;
                s.length = len;
                s.target = target;
                s.results = execute_trials(target, opts, base_seed, idx);
                print_trial_details(s.target, s.results);
                summaries.push_back(std::move(s));
            }
            print_experiment_table(summaries);
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 2;
    }

    if (!opts.csv_path.empty()) {
        if (!write_csv(opts.csv_path, summaries)) {
            return 1;
        }
        std::cout << "\nWrote CSV results to " << opts.csv_path << "\n";
    }

    return 0;
}
