#pragma once

#include "adapters.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace fract::eval {

struct RunConfig {
    std::string name;
    std::string target;
    std::string target_name;
    std::string fuzzer;  // "aflpp" or "libfuzzer"
    std::string seeds;
    std::string output_dir;
    int timeout_seconds = 60;
    int trials = 5;
    int seed_base = 1;
    std::vector<int> cpus;
    std::vector<std::string> extra_args;
};

struct AADiagnostic {
    int total_trials = 0;
    int splits = 0;
    int significant_count = 0;
    double false_positive_rate = 0.0;
    double example_median_a = 0.0;
    double example_iqr_a = 0.0;
    double example_median_b = 0.0;
    double example_iqr_b = 0.0;
    double example_p_value = 1.0;
    double example_a12 = 0.5;
};

struct BaselineGroupStats {
    std::string target;
    std::string fuzzer;
    int trials = 0;
    int crashes_found = 0;
    double median_ttc_s = 0.0;
    bool median_censored = false;
    double iqr_ttc_s = 0.0;
    bool iqr_censored = false;
    double median_edges = 0.0;
    double a12_vs_other = 0.5;
    double mann_whitney_p = 1.0;
};

struct CompareResult {
    BaselineGroupStats a;
    BaselineGroupStats b;
};

RunConfig load_and_validate_config(const std::string& config_path);

std::vector<TrialResult> execute_experiment(const RunConfig& cfg,
                                            const std::string& command_line);

AADiagnostic analyze_aa_csv(const std::string& summary_csv_path,
                            int splits = 1000,
                            uint64_t rng_seed = 1,
                            const std::string& out_csv_path = "");

CompareResult compare_summaries(const std::string& csv_a_path,
                                const std::string& csv_b_path);

}  // namespace fract::eval
