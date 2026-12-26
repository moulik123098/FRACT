#include "libfuzzer_adapter.hpp"
#include "aflpp_adapter.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

namespace fract::eval {

namespace fs = std::filesystem;

namespace {

struct ParsedLog {
    long long edges_found = 0;
    long long total_execs = 0;
    double execs_per_sec = 0.0;
    bool has_crash = false;
    bool finished_clean = false;
    std::string crash_artifact;
    std::vector<TimeSeriesPoint> series;
};

ParsedLog parse_libfuzzer_log(const fs::path& log_path,
                              const TrialSpec& spec) {
    ParsedLog out;
    std::ifstream ifs(log_path);
    if (!ifs) return out;

    const std::regex iter_re(R"(^#(\d+)\s+.*?\bcov:\s+(\d+).*?\bexec/s:\s+(\d+))");
    const std::regex stat_execs_re(R"(^stat::number_of_executed_units:\s+(\d+))");
    const std::regex stat_rate_re(R"(^stat::average_exec_per_sec:\s+(\d+))");
    const std::regex artifact_re(R"(Test unit written to\s+(.+)$)");

    std::string line;
    std::smatch m;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (std::regex_search(line, m, iter_re)) {
            const long long execs = std::stoll(m[1].str());
            const long long cov = std::stoll(m[2].str());
            const double rate = std::stod(m[3].str());
            out.total_execs = execs;
            out.edges_found = cov;
            out.execs_per_sec = rate;
            const double approx_t = rate > 0.0 ? (static_cast<double>(execs) / rate) : 0.0;
            out.series.push_back({
                "libfuzzer",
                spec.target_name,
                spec.trial_id,
                approx_t,
                cov,
                execs,
                rate,
                0,
            });
            if (line.find(" DONE ") != std::string::npos) {
                out.finished_clean = true;
            }
        } else if (std::regex_search(line, m, stat_execs_re)) {
            out.total_execs = std::stoll(m[1].str());
        } else if (std::regex_search(line, m, stat_rate_re)) {
            out.execs_per_sec = std::stod(m[1].str());
        } else if (std::regex_search(line, m, artifact_re)) {
            out.has_crash = true;
            out.crash_artifact = m[1].str();
        } else if (line.find("ERROR: AddressSanitizer:") != std::string::npos ||
                   line.find("ERROR: UndefinedBehaviorSanitizer:") != std::string::npos ||
                   line.find("ERROR: libFuzzer:") != std::string::npos) {
            out.has_crash = true;
        }
    }
    return out;
}

}  // namespace

std::vector<std::string> LibFuzzerAdapter::build_argv(
    const TrialSpec& spec) const {
    std::string prefix = spec.trial_dir;
    if (!prefix.empty() && prefix.back() != '/') {
        prefix.push_back('/');
    }
    std::vector<std::string> argv = {
        spec.target,
        "-seed=" + std::to_string(spec.seed),
        "-max_total_time=" + std::to_string(spec.timeout_seconds),
        "-artifact_prefix=" + prefix,
        "-print_final_stats=1",
    };
    for (const auto& a : spec.extra_args) {
        argv.push_back(a);
    }
    argv.push_back(spec.seeds);
    return argv;
}

TrialSummary LibFuzzerAdapter::parse_result(const TrialSpec& spec,
                                            int exit_code,
                                            double wall_time_s) const {
    TrialSummary sum;
    sum.fuzzer = name();
    sum.target = spec.target_name;
    sum.trial_id = spec.trial_id;
    sum.seed = spec.seed;
    sum.cpu = spec.cpu;
    sum.wall_time_s = wall_time_s;

    const fs::path log_path = fs::path(spec.trial_dir) / "fuzzer.log";
    ParsedLog parsed = parse_libfuzzer_log(log_path, spec);

    sum.edges_found = parsed.edges_found;
    sum.total_execs = parsed.total_execs;
    sum.execs_per_sec =
        (parsed.execs_per_sec > 0.0)
            ? parsed.execs_per_sec
            : ((wall_time_s > 0.0 && parsed.total_execs > 0)
                   ? (static_cast<double>(parsed.total_execs) / wall_time_s)
                   : 0.0);
    sum.crash_artifact = parsed.crash_artifact;

    if (parsed.has_crash) {
        sum.crashes = 1;
        sum.time_to_first_crash_s = wall_time_s;
        sum.status = "crash";
    } else if (parsed.finished_clean || exit_code == 0 ||
               wall_time_s >= static_cast<double>(spec.timeout_seconds) * 0.9) {
        sum.status = "timeout";
    } else {
        sum.status = "error";
    }
    return sum;
}

std::vector<TimeSeriesPoint> LibFuzzerAdapter::parse_timeseries(
    const TrialSpec& spec) const {
    const fs::path log_path = fs::path(spec.trial_dir) / "fuzzer.log";
    return parse_libfuzzer_log(log_path, spec).series;
}

std::unique_ptr<FuzzerAdapter> make_adapter(const std::string& fuzzer_name) {
    if (fuzzer_name == "aflpp") {
        return std::make_unique<AflppAdapter>();
    }
    if (fuzzer_name == "libfuzzer") {
        return std::make_unique<LibFuzzerAdapter>();
    }
    throw std::invalid_argument("Unsupported fuzzer adapter: " + fuzzer_name);
}

}  // namespace fract::eval
