#include "adapters.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace fract::eval {

namespace fs = std::filesystem;

namespace {

std::vector<std::string> split_commas(const std::string& line) {
    std::vector<std::string> cols;
    std::stringstream ss(line);
    std::string part;
    while (std::getline(ss, part, ',')) {
        size_t a = part.find_first_not_of(" \t");
        size_t b = part.find_last_not_of(" \t\r\n");
        cols.push_back(a == std::string::npos ? "" : part.substr(a, b - a + 1));
    }
    return cols;
}

bool read_number_after(const std::string& line, const std::string& label, long long& out) {
    size_t pos = line.find(label);
    if (pos == std::string::npos) return false;
    pos += label.size();
    while (pos < line.size() && line[pos] == ' ') ++pos;
    if (pos >= line.size() || !std::isdigit(static_cast<unsigned char>(line[pos]))) return false;
    out = std::stoll(line.substr(pos));
    return true;
}

std::vector<TimePoint> read_afl_plot_data(const fs::path& path) {
    std::vector<TimePoint> pts;
    std::ifstream ifs(path);
    std::string line;
    double first_ts = -1.0;
    bool unix_ts = false;

    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (line.find("unix_time") != std::string::npos) unix_ts = true;
            continue;
        }
        auto cols = split_commas(line);
        if (cols.size() < 11) continue;

        double ts = std::stod(cols[0]);
        if (unix_ts && first_ts < 0.0) first_ts = ts;

        TimePoint p;
        p.time_s = unix_ts ? (ts - first_ts) : ts;
        p.crashes = std::stoi(cols[7]);
        p.execs_per_sec = std::stod(cols[10]);
        if (cols.size() >= 13) {
            p.total_execs = std::stoll(cols[11]);
            p.edges_found = std::stoll(cols[12]);
        }
        pts.push_back(p);
    }
    return pts;
}

int count_afl_crashes(const fs::path& dir) {
    if (!fs::exists(dir) || !fs::is_directory(dir)) return 0;
    int count = 0;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename().string().rfind("id:", 0) == 0) {
            ++count;
        }
    }
    return count;
}

struct LibFuzzerLog {
    long long execs = 0;
    long long edges = 0;
    double execs_per_sec = 0.0;
    bool crashed = false;
    bool done = false;
    std::vector<TimePoint> series;
};

LibFuzzerLog read_libfuzzer_log(const fs::path& log_path) {
    LibFuzzerLog out;
    std::ifstream ifs(log_path);
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line[0] == '#') {
            long long ex = 0, cov = 0, rate = 0;
            if (read_number_after(line, "#", ex)) out.execs = ex;
            if (read_number_after(line, "cov:", cov)) out.edges = cov;
            if (read_number_after(line, "exec/s:", rate)) out.execs_per_sec = static_cast<double>(rate);
            if (line.find(" DONE ") != std::string::npos) out.done = true;

            if (ex > 0 && cov > 0) {
                double t = rate > 0 ? static_cast<double>(ex) / static_cast<double>(rate) : 0.0;
                out.series.push_back({t, cov, ex, static_cast<double>(rate), 0});
            }
        } else {
            long long val = 0;
            if (read_number_after(line, "stat::number_of_executed_units:", val)) out.execs = val;
            if (read_number_after(line, "stat::average_exec_per_sec:", val)) out.execs_per_sec = static_cast<double>(val);
        }
        if (line.find("ERROR: AddressSanitizer:") != std::string::npos ||
            line.find("ERROR: UndefinedBehaviorSanitizer:") != std::string::npos ||
            line.find("ERROR: libFuzzer:") != std::string::npos ||
            line.find("Test unit written to ") != std::string::npos) {
            out.crashed = true;
        }
    }
    return out;
}

}  // namespace

std::vector<std::string> build_fuzzer_args(const std::string& fuzzer, const TrialSpec& spec) {
    if (fuzzer == "aflpp") {
        std::vector<std::string> args = {
            "afl-fuzz",
            "-i", spec.seeds,
            "-o", (fs::path(spec.trial_dir) / "afl_out").string(),
            "-s", std::to_string(spec.seed),
            "-V", std::to_string(spec.timeout_seconds),
        };
        args.insert(args.end(), spec.extra_args.begin(), spec.extra_args.end());
        args.push_back("--");
        args.push_back(spec.target);
        args.push_back("@@");
        return args;
    }

    if (fuzzer == "libfuzzer") {
        std::vector<std::string> args = {
            spec.target,
            "-seed=" + std::to_string(spec.seed),
            "-max_total_time=" + std::to_string(spec.timeout_seconds),
            "-artifact_prefix=" + spec.trial_dir + "/",
            "-print_final_stats=1",
        };
        args.insert(args.end(), spec.extra_args.begin(), spec.extra_args.end());
        args.push_back(spec.seeds);
        return args;
    }

    throw std::invalid_argument("Unknown fuzzer: " + fuzzer);
}

std::vector<std::pair<std::string, std::string>> get_fuzzer_env(const std::string& fuzzer) {
    if (fuzzer == "aflpp") {
        return {
            {"AFL_BENCH_UNTIL_CRASH", "1"},
            {"AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES", "1"},
            {"AFL_SKIP_CPUFREQ", "1"},
            {"AFL_NO_UI", "1"},
            {"ASAN_OPTIONS", "abort_on_error=1:detect_leaks=0:symbolize=0"},
        };
    }
    return {};
}

TrialResult parse_fuzzer_result(const std::string& fuzzer,
                                const TrialSpec& spec,
                                int exit_code,
                                double wall_time_s) {
    TrialResult res;
    res.fuzzer = fuzzer;
    res.target = spec.target_name;
    res.trial_id = spec.trial_id;
    res.seed = spec.seed;
    res.cpu = spec.cpu;
    res.wall_time_s = wall_time_s;

    if (fuzzer == "aflpp") {
        fs::path afl_def = fs::path(spec.trial_dir) / "afl_out" / "default";
        auto pts = read_afl_plot_data(afl_def / "plot_data");
        int crash_files = count_afl_crashes(afl_def / "crashes");

        if (!pts.empty()) {
            const auto& last = pts.back();
            res.edges_found = last.edges_found;
            res.total_execs = last.total_execs;
            res.execs_per_sec = last.execs_per_sec;
            res.crashes = last.crashes;
            for (const auto& p : pts) {
                if (p.crashes > 0) {
                    res.time_to_first_crash_s = (p.time_s > 0.0) ? p.time_s : wall_time_s;
                    break;
                }
            }
        }
        res.crashes = std::max(res.crashes, crash_files);
        if (res.execs_per_sec == 0.0 && res.total_execs > 0 && wall_time_s > 0.0) {
            res.execs_per_sec = static_cast<double>(res.total_execs) / wall_time_s;
        }
        if (res.crashes > 0) {
            if (res.time_to_first_crash_s < 0.0) res.time_to_first_crash_s = wall_time_s;
            res.status = "crash";
        } else if (!pts.empty() || exit_code == 0 || wall_time_s >= spec.timeout_seconds * 0.9) {
            res.status = "timeout";
        } else {
            res.status = "error";
        }
        return res;
    }

    if (fuzzer == "libfuzzer") {
        auto log = read_libfuzzer_log(fs::path(spec.trial_dir) / "fuzzer.log");
        res.edges_found = log.edges;
        res.total_execs = log.execs;
        res.execs_per_sec = (log.execs_per_sec > 0.0)
                                ? log.execs_per_sec
                                : (wall_time_s > 0.0 ? static_cast<double>(log.execs) / wall_time_s : 0.0);
        if (log.crashed) {
            res.crashes = 1;
            res.time_to_first_crash_s = wall_time_s;
            res.status = "crash";
        } else if (log.done || exit_code == 0 || wall_time_s >= spec.timeout_seconds * 0.9) {
            res.status = "timeout";
        } else {
            res.status = "error";
        }
        return res;
    }

    throw std::invalid_argument("Unknown fuzzer: " + fuzzer);
}

std::vector<TimePoint> parse_fuzzer_timeseries(const std::string& fuzzer, const TrialSpec& spec) {
    if (fuzzer == "aflpp") {
        return read_afl_plot_data(fs::path(spec.trial_dir) / "afl_out" / "default" / "plot_data");
    }
    if (fuzzer == "libfuzzer") {
        return read_libfuzzer_log(fs::path(spec.trial_dir) / "fuzzer.log").series;
    }
    return {};
}

}  // namespace fract::eval
