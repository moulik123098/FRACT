#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fract::eval {

struct TrialSpec {
    std::string target;
    std::string target_name;
    std::string seeds;
    std::string trial_dir;
    int trial_id = 0;
    int seed = 1;
    int cpu = 0;
    int timeout_seconds = 60;
    std::vector<std::string> extra_args;
};

struct TrialResult {
    std::string fuzzer;
    std::string target;
    int trial_id = 0;
    int seed = 0;
    int cpu = 0;
    double wall_time_s = 0.0;
    double execs_per_sec = 0.0;
    double time_to_first_crash_s = -1.0;  // -1 means timeout / not found
    long long edges_found = 0;
    long long total_execs = 0;
    int crashes = 0;
    std::string status;  // crash | timeout | error
};

struct TimePoint {
    double time_s = 0.0;
    long long edges_found = 0;
    long long total_execs = 0;
    double execs_per_sec = 0.0;
    int crashes = 0;
};

std::vector<std::string> build_fuzzer_args(const std::string& fuzzer,
                                           const TrialSpec& spec);

std::vector<std::pair<std::string, std::string>> get_fuzzer_env(
    const std::string& fuzzer);

TrialResult parse_fuzzer_result(const std::string& fuzzer,
                                const TrialSpec& spec,
                                int exit_code,
                                double wall_time_s);

std::vector<TimePoint> parse_fuzzer_timeseries(const std::string& fuzzer,
                                               const TrialSpec& spec);

}  // namespace fract::eval
