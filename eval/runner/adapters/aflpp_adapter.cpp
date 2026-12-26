#include "aflpp_adapter.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fract::eval {

namespace fs = std::filesystem;

namespace {

struct PlotRow {
    double rel_time_s = 0.0;
    int saved_crashes = 0;
    double execs_per_sec = 0.0;
    long long total_execs = 0;
    long long edges_found = 0;
};

std::vector<std::string> split_csv_row(const std::string& line) {
    std::vector<std::string> cols;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, ',')) {
        size_t start = item.find_first_not_of(" \t");
        size_t end = item.find_last_not_of(" \t\r\n");
        if (start == std::string::npos) {
            cols.emplace_back("");
        } else {
            cols.push_back(item.substr(start, end - start + 1));
        }
    }
    return cols;
}

std::vector<PlotRow> read_plot_data(const fs::path& plot_path) {
    std::vector<PlotRow> rows;
    std::ifstream ifs(plot_path);
    if (!ifs) return rows;

    std::string line;
    double first_ts = -1.0;
    bool is_unix_ts = false;

    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (line.find("unix_time") != std::string::npos) {
                is_unix_ts = true;
            }
            continue;
        }
        auto cols = split_csv_row(line);
        if (cols.size() < 11) continue;

        PlotRow r;
        double ts = std::stod(cols[0]);
        if (is_unix_ts) {
            if (first_ts < 0.0) first_ts = ts;
            r.rel_time_s = ts - first_ts;
        } else {
            r.rel_time_s = ts;
        }
        r.saved_crashes = std::stoi(cols[7]);
        r.execs_per_sec = std::stod(cols[10]);
        if (cols.size() >= 13) {
            r.total_execs = std::stoll(cols[11]);
            r.edges_found = std::stoll(cols[12]);
        }
        rows.push_back(r);
    }
    return rows;
}

std::vector<std::string> find_crash_files(const fs::path& crashes_dir) {
    std::vector<std::string> paths;
    if (!fs::exists(crashes_dir) || !fs::is_directory(crashes_dir)) {
        return paths;
    }
    for (const auto& entry : fs::directory_iterator(crashes_dir)) {
        if (!entry.is_regular_file()) continue;
        const std::string fname = entry.path().filename().string();
        if (fname.rfind("id:", 0) == 0) {
            paths.push_back(entry.path().string());
        }
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

}  // namespace

std::vector<std::string> AflppAdapter::build_argv(const TrialSpec& spec) const {
    const std::string afl_out = (fs::path(spec.trial_dir) / "afl_out").string();
    std::vector<std::string> argv = {
        "afl-fuzz",
        "-i", spec.seeds,
        "-o", afl_out,
        "-s", std::to_string(spec.seed),
        "-V", std::to_string(spec.timeout_seconds),
    };
    for (const auto& a : spec.extra_args) {
        argv.push_back(a);
    }
    argv.push_back("--");
    argv.push_back(spec.target);
    argv.push_back("@@");
    return argv;
}

std::vector<std::pair<std::string, std::string>> AflppAdapter::env_overrides(
    const TrialSpec& spec) const {
    (void)spec;
    return {
        {"AFL_BENCH_UNTIL_CRASH", "1"},
        {"AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES", "1"},
        {"AFL_SKIP_CPUFREQ", "1"},
        {"AFL_NO_UI", "1"},
        {"ASAN_OPTIONS", "abort_on_error=1:detect_leaks=0:symbolize=0"},
    };
}

TrialSummary AflppAdapter::parse_result(const TrialSpec& spec,
                                        int exit_code,
                                        double wall_time_s) const {
    TrialSummary sum;
    sum.fuzzer = name();
    sum.target = spec.target_name;
    sum.trial_id = spec.trial_id;
    sum.seed = spec.seed;
    sum.cpu = spec.cpu;
    sum.wall_time_s = wall_time_s;

    const fs::path afl_default = fs::path(spec.trial_dir) / "afl_out" / "default";
    const auto rows = read_plot_data(afl_default / "plot_data");
    const auto crash_files = find_crash_files(afl_default / "crashes");

    if (!rows.empty()) {
        const auto& last = rows.back();
        sum.edges_found = last.edges_found;
        sum.total_execs = last.total_execs;
        sum.execs_per_sec =
            (last.execs_per_sec > 0.0)
                ? last.execs_per_sec
                : ((wall_time_s > 0.0 && last.total_execs > 0)
                       ? (static_cast<double>(last.total_execs) / wall_time_s)
                       : 0.0);
        sum.crashes = last.saved_crashes;
        for (const auto& r : rows) {
            if (r.saved_crashes > 0) {
                // plot_data relative_time is integer seconds; preserve sub-second
                // wall_time_s resolution when the crash happens within 1s.
                sum.time_to_first_crash_s =
                    (r.rel_time_s > 0.0) ? r.rel_time_s : wall_time_s;
                break;
            }
        }
    }

    if (!crash_files.empty()) {
        sum.crash_artifact = crash_files.front();
        sum.crashes = std::max<int>(sum.crashes, static_cast<int>(crash_files.size()));
        if (sum.time_to_first_crash_s < 0.0) {
            sum.time_to_first_crash_s = wall_time_s;
        }
        sum.status = "crash";
    } else if (sum.crashes > 0) {
        if (sum.time_to_first_crash_s < 0.0) {
            sum.time_to_first_crash_s = wall_time_s;
        }
        sum.status = "crash";
    } else if (!rows.empty() || exit_code == 0 ||
               wall_time_s >= static_cast<double>(spec.timeout_seconds) * 0.9) {
        sum.status = "timeout";
    } else {
        sum.status = "error";
    }

    return sum;
}

std::vector<TimeSeriesPoint> AflppAdapter::parse_timeseries(
    const TrialSpec& spec) const {
    const fs::path plot_path =
        fs::path(spec.trial_dir) / "afl_out" / "default" / "plot_data";
    const auto rows = read_plot_data(plot_path);
    std::vector<TimeSeriesPoint> pts;
    pts.reserve(rows.size());
    for (const auto& r : rows) {
        pts.push_back({
            name(),
            spec.target_name,
            spec.trial_id,
            r.rel_time_s,
            r.edges_found,
            r.total_execs,
            r.execs_per_sec,
            r.saved_crashes,
        });
    }
    return pts;
}

}  // namespace fract::eval
