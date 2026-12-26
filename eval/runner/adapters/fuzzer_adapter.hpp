#pragma once

#include <memory>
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

struct TrialSummary {
    std::string fuzzer;
    std::string target;
    int trial_id = 0;
    int seed = 0;
    int cpu = 0;
    double wall_time_s = 0.0;
    double execs_per_sec = 0.0;
    double time_to_first_crash_s = -1.0;  // -1 means censored / not found
    long long edges_found = 0;
    long long total_execs = 0;
    int crashes = 0;
    std::string crash_artifact;
    std::string status;  // crash | timeout | error
};

struct TimeSeriesPoint {
    std::string fuzzer;
    std::string target;
    int trial_id = 0;
    double time_s = 0.0;
    long long edges_found = 0;
    long long total_execs = 0;
    double execs_per_sec = 0.0;
    int crashes = 0;
};

class FuzzerAdapter {
public:
    virtual ~FuzzerAdapter() = default;
    virtual std::string name() const = 0;
    virtual std::vector<std::string> build_argv(const TrialSpec& spec) const = 0;
    virtual std::vector<std::pair<std::string, std::string>> env_overrides(
        const TrialSpec& spec) const {
        (void)spec;
        return {};
    }
    virtual TrialSummary parse_result(const TrialSpec& spec,
                                      int exit_code,
                                      double wall_time_s) const = 0;
    virtual std::vector<TimeSeriesPoint> parse_timeseries(
        const TrialSpec& spec) const {
        (void)spec;
        return {};
    }
};

std::unique_ptr<FuzzerAdapter> make_adapter(const std::string& fuzzer_name);

}  // namespace fract::eval
