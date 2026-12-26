#include "runner.hpp"

#include "../../src/common/simple_json.hpp"
#include "../stats/stats.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

#ifdef __linux__
#include <sched.h>
#endif

namespace fract::eval {

namespace fs = std::filesystem;
using fract::common::JsonValue;

namespace {

bool is_executable_file(const fs::path& p) {
    return fs::exists(p) && fs::is_regular_file(p) &&
           (::access(p.c_str(), X_OK) == 0);
}

bool dir_has_regular_files(const fs::path& dir) {
    if (!fs::exists(dir) || !fs::is_directory(dir)) return false;
    for (const auto& entry : fs::directory_iterator(dir)) {
        if (entry.is_regular_file()) return true;
    }
    return false;
}

std::string current_iso_timestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm_utc{};
    gmtime_r(&tt, &tm_utc);
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    return std::string(buf);
}

std::string current_hostname() {
    char buf[256] = {};
    if (::gethostname(buf, sizeof(buf) - 1) == 0) {
        return std::string(buf);
    }
    return "unknown";
}

void write_metadata(const RunConfig& cfg, const std::string& command_line) {
    JsonValue::Array cpus_arr;
    for (int c : cfg.cpus) cpus_arr.emplace_back(c);

    JsonValue::Object obj{
        {"name", JsonValue(cfg.name)},
        {"target", JsonValue(cfg.target)},
        {"target_name", JsonValue(cfg.target_name)},
        {"fuzzer", JsonValue(cfg.fuzzer)},
        {"seeds", JsonValue(cfg.seeds)},
        {"output_dir", JsonValue(cfg.output_dir)},
        {"timeout_seconds", JsonValue(cfg.timeout_seconds)},
        {"trials", JsonValue(cfg.trials)},
        {"seed_base", JsonValue(cfg.seed_base)},
        {"cpus", JsonValue(std::move(cpus_arr))},
        {"hostname", JsonValue(current_hostname())},
        {"timestamp_utc", JsonValue(current_iso_timestamp())},
        {"command_line", JsonValue(command_line)},
        {"hardware_concurrency",
         JsonValue(static_cast<int>(std::thread::hardware_concurrency()))},
    };
#ifdef __linux__
    obj["cpu_pinning"] = JsonValue("sched_setaffinity");
#else
    obj["cpu_pinning"] = JsonValue("unsupported_on_macos_recorded_only");
#endif

    std::ofstream ofs(fs::path(cfg.output_dir) / "metadata.json");
    if (!ofs) {
        throw std::runtime_error("Failed to write metadata.json");
    }
    ofs << JsonValue(std::move(obj)).dump(2) << "\n";
}

struct ChildExecResult {
    int exit_code = -1;
    double wall_time_s = 0.0;
    bool timed_out_by_runner = false;
};

ChildExecResult launch_trial_process(
    const std::vector<std::string>& argv,
    const std::vector<std::pair<std::string, std::string>>& env_vars,
    const fs::path& log_path,
    int cpu_id,
    int timeout_seconds,
    uint64_t memory_limit_mb) {
    using clock = std::chrono::steady_clock;

    const auto start = clock::now();
    pid_t pid = ::fork();
    if (pid < 0) {
        throw std::runtime_error("fork() failed");
    }

    if (pid == 0) {
        ::setpgid(0, 0);

#ifdef __linux__
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu_id, &set);
        ::sched_setaffinity(0, sizeof(set), &set);
#else
        (void)cpu_id;
#endif

        if (memory_limit_mb > 0) {
            struct rlimit rl{};
            rl.rlim_cur = static_cast<rlim_t>(memory_limit_mb) * 1024ULL * 1024ULL;
            rl.rlim_max = rl.rlim_cur;
            ::setrlimit(RLIMIT_AS, &rl);
        }

        for (const auto& [k, v] : env_vars) {
            ::setenv(k.c_str(), v.c_str(), 1);
        }

        int fd = ::open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            ::dup2(fd, STDOUT_FILENO);
            ::dup2(fd, STDERR_FILENO);
            ::close(fd);
        }

        std::vector<char*> c_argv;
        c_argv.reserve(argv.size() + 1);
        for (const auto& s : argv) {
            c_argv.push_back(const_cast<char*>(s.c_str()));
        }
        c_argv.push_back(nullptr);

        ::execvp(c_argv[0], c_argv.data());
        _exit(127);
    }

    // Parent process monitors wall-clock timeout and kills process group if exceeded.
    const double hard_deadline_s = static_cast<double>(timeout_seconds) + 5.0;
    int status = 0;
    bool timed_out = false;

    while (true) {
        pid_t w = ::waitpid(pid, &status, WNOHANG);
        if (w == pid) {
            break;
        }
        if (w < 0) {
            break;
        }
        double elapsed = std::chrono::duration<double>(clock::now() - start).count();
        if (elapsed >= hard_deadline_s) {
            timed_out = true;
            ::kill(-pid, SIGTERM);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            ::kill(-pid, SIGKILL);
            ::waitpid(pid, &status, 0);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    double wall_s = std::chrono::duration<double>(clock::now() - start).count();
    int code = -1;
    if (WIFEXITED(status)) {
        code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        code = 128 + WTERMSIG(status);
    }
    return {code, wall_s, timed_out};
}

}  // namespace

RunConfig load_and_validate_config(const std::string& config_path) {
    JsonValue root = JsonValue::parse_file(config_path);
    if (!root.is_object()) {
        throw std::runtime_error("Config root must be a JSON object");
    }

    RunConfig cfg;
    cfg.name = root.at("name").as_string();
    cfg.target = root.at("target").as_string();
    cfg.target_name = root.contains("target_name")
                          ? root.at("target_name").as_string()
                          : fs::path(cfg.target).filename().string();
    cfg.fuzzer = root.at("fuzzer").as_string();
    cfg.seeds = root.at("seeds").as_string();
    cfg.output_dir = root.at("output_dir").as_string();
    cfg.timeout_seconds = root.at("timeout_seconds").as_int();
    cfg.trials = root.at("trials").as_int();
    if (root.contains("seed_base")) {
        cfg.seed_base = root.at("seed_base").as_int();
    }
    if (root.contains("memory_limit_mb")) {
        cfg.memory_limit_mb = static_cast<uint64_t>(root.at("memory_limit_mb").as_int());
    }
    if (root.contains("extra_args")) {
        for (const auto& item : root.at("extra_args").as_array()) {
            cfg.extra_args.push_back(item.as_string());
        }
    }

    for (const auto& c : root.at("cpus").as_array()) {
        cfg.cpus.push_back(c.as_int());
    }

    // Automatic harness validation rules
    if (!is_executable_file(cfg.target)) {
        throw std::runtime_error("Target does not exist or is not executable: " +
                                 cfg.target);
    }
    if (!dir_has_regular_files(cfg.seeds)) {
        throw std::runtime_error(
            "Seed directory does not exist or is empty: " + cfg.seeds);
    }
    if (cfg.timeout_seconds <= 0) {
        throw std::runtime_error("timeout_seconds must be > 0");
    }
    if (cfg.trials <= 0) {
        throw std::runtime_error("trials must be > 0");
    }
    if (cfg.cpus.empty()) {
        throw std::runtime_error("cpus list must not be empty");
    }

    const unsigned int hw_cpus = std::thread::hardware_concurrency();
    for (int cpu : cfg.cpus) {
        if (cpu < 0 || (hw_cpus > 0 && static_cast<unsigned int>(cpu) >= hw_cpus)) {
            throw std::runtime_error("Invalid CPU id in cpus list: " +
                                     std::to_string(cpu));
        }
    }

    // Ensure adapter name is valid before starting any trial.
    (void)make_adapter(cfg.fuzzer);
    return cfg;
}

std::vector<TrialSummary> execute_experiment(const RunConfig& cfg,
                                             const std::string& command_line) {
    fs::create_directories(cfg.output_dir);
    write_metadata(cfg, command_line);

    auto adapter = make_adapter(cfg.fuzzer);
    const fs::path summary_path = fs::path(cfg.output_dir) / "summary.csv";
    const fs::path ts_path = fs::path(cfg.output_dir) / "timeseries.csv";

    std::ofstream summary_ofs(summary_path);
    summary_ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
                   "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";

    std::ofstream ts_ofs(ts_path);
    ts_ofs << "fuzzer,target,trial,time_s,edges_found,total_execs,execs_per_sec,crashes\n";

    std::vector<TrialSummary> summaries;
    summaries.reserve(static_cast<size_t>(cfg.trials));

    for (int i = 0; i < cfg.trials; ++i) {
        const int trial_id = i + 1;
        const fs::path trial_dir =
            fs::path(cfg.output_dir) / ("trial_" + std::to_string(trial_id));
        if (fs::exists(trial_dir) && !fs::is_empty(trial_dir)) {
            throw std::runtime_error(
                "Refusing to overwrite non-empty trial directory: " +
                trial_dir.string());
        }
        fs::create_directories(trial_dir);

        TrialSpec spec;
        spec.target = cfg.target;
        spec.target_name = cfg.target_name;
        // Isolate seeds per trial so in-place corpus writers (e.g. libFuzzer)
        // never pollute subsequent trials or other fuzzers.
        const fs::path trial_seeds = trial_dir / "seeds_in";
        fs::create_directories(trial_seeds);
        for (const auto& entry : fs::directory_iterator(cfg.seeds)) {
            if (entry.is_regular_file()) {
                fs::copy_file(entry.path(),
                              trial_seeds / entry.path().filename(),
                              fs::copy_options::overwrite_existing);
            }
        }
        spec.seeds = trial_seeds.string();
        spec.trial_dir = trial_dir.string();
        spec.trial_id = trial_id;
        spec.seed = cfg.seed_base + i;
        spec.cpu = cfg.cpus[static_cast<size_t>(i) % cfg.cpus.size()];
        spec.timeout_seconds = cfg.timeout_seconds;
        spec.extra_args = cfg.extra_args;

        const auto argv = adapter->build_argv(spec);
        const auto envs = adapter->env_overrides(spec);
        const fs::path log_path = trial_dir / "fuzzer.log";

        ChildExecResult exec_res = launch_trial_process(
            argv, envs, log_path, spec.cpu, cfg.timeout_seconds, cfg.memory_limit_mb);

        TrialSummary row =
            adapter->parse_result(spec, exec_res.exit_code, exec_res.wall_time_s);
        if (exec_res.timed_out_by_runner && row.status != "crash") {
            row.status = "timeout";
        }

        summary_ofs << row.fuzzer << "," << row.target << "," << row.trial_id
                    << "," << row.seed << "," << row.cpu << ","
                    << std::fixed << std::setprecision(4) << row.wall_time_s << ","
                    << std::setprecision(2) << row.execs_per_sec << ","
                    << std::setprecision(4) << row.time_to_first_crash_s << ","
                    << row.edges_found << "," << row.total_execs << ","
                    << row.crashes << "," << row.status << "\n";
        summary_ofs.flush();

        for (const auto& pt : adapter->parse_timeseries(spec)) {
            ts_ofs << pt.fuzzer << "," << pt.target << "," << pt.trial_id << ","
                   << std::fixed << std::setprecision(3) << pt.time_s << ","
                   << pt.edges_found << "," << pt.total_execs << ","
                   << std::setprecision(2) << pt.execs_per_sec << ","
                   << pt.crashes << "\n";
        }
        ts_ofs.flush();

        summaries.push_back(std::move(row));
    }

    return summaries;
}

AADiagnostic analyze_aa_csv(const std::string& summary_csv_path,
                            int splits,
                            uint64_t rng_seed,
                            const std::string& out_csv_path) {
    std::ifstream ifs(summary_csv_path);
    if (!ifs) {
        throw std::runtime_error("Failed to open summary CSV: " + summary_csv_path);
    }

    std::string header;
    if (!std::getline(ifs, header)) {
        throw std::runtime_error("Empty summary CSV: " + summary_csv_path);
    }

    std::vector<std::string> headers;
    {
        std::stringstream ss(header);
        std::string col;
        while (std::getline(ss, col, ',')) headers.push_back(col);
    }

    auto find_col = [&](const std::string& name) -> int {
        for (size_t i = 0; i < headers.size(); ++i) {
            if (headers[i] == name) return static_cast<int>(i);
        }
        return -1;
    };

    const int ttc_idx = find_col("time_to_first_crash_s");
    const int wall_idx = find_col("wall_time_s");
    if (ttc_idx < 0 || wall_idx < 0) {
        throw std::runtime_error(
            "summary.csv missing time_to_first_crash_s or wall_time_s");
    }

    std::vector<double> values;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ',')) cols.push_back(item);
        if (static_cast<int>(cols.size()) <= std::max(ttc_idx, wall_idx)) continue;

        double ttc = std::stod(cols[static_cast<size_t>(ttc_idx)]);
        double wall = std::stod(cols[static_cast<size_t>(wall_idx)]);
        // Censored runs (-1) are retained at their censoring bound (wall_time_s).
        values.push_back(ttc >= 0.0 ? ttc : wall);
    }

    if (values.size() < 4) {
        throw std::runtime_error("Need at least 4 trials for A/A split analysis");
    }

    std::ofstream out_ofs;
    if (!out_csv_path.empty()) {
        out_ofs.open(out_csv_path);
        if (!out_ofs) {
            throw std::runtime_error("Failed to open A/A output CSV: " + out_csv_path);
        }
        out_ofs << "split,median_a,iqr_a,median_b,iqr_b,u1,u2,p_value,a12\n";
    }

    std::mt19937_64 rng(rng_seed);
    std::vector<size_t> indices(values.size());
    std::iota(indices.begin(), indices.end(), 0);
    const size_t half = values.size() / 2;

    AADiagnostic diag;
    diag.total_trials = static_cast<int>(values.size());
    diag.splits = splits;

    for (int s = 0; s < splits; ++s) {
        std::shuffle(indices.begin(), indices.end(), rng);
        std::vector<double> a;
        std::vector<double> b;
        a.reserve(half);
        b.reserve(values.size() - half);
        for (size_t i = 0; i < half; ++i) a.push_back(values[indices[i]]);
        for (size_t i = half; i < values.size(); ++i) b.push_back(values[indices[i]]);

        auto mw = fract::stats::mann_whitney_u(a, b);
        double a12 = fract::stats::vargha_delaney_a12(a, b);
        if (mw.p_value < 0.05) {
            ++diag.significant_count;
        }

        const double med_a = fract::stats::median(a);
        const double iqr_a = fract::stats::iqr(a);
        const double med_b = fract::stats::median(b);
        const double iqr_b = fract::stats::iqr(b);

        if (s == 0) {
            diag.example_median_a = med_a;
            diag.example_iqr_a = iqr_a;
            diag.example_median_b = med_b;
            diag.example_iqr_b = iqr_b;
            diag.example_p_value = mw.p_value;
            diag.example_a12 = a12;
        }

        if (out_ofs.is_open()) {
            out_ofs << (s + 1) << ","
                    << std::fixed << std::setprecision(4) << med_a << ","
                    << iqr_a << "," << med_b << "," << iqr_b << ","
                    << mw.u1 << "," << mw.u2 << ","
                    << std::setprecision(6) << mw.p_value << ","
                    << a12 << "\n";
        }
    }

    diag.false_positive_rate =
        static_cast<double>(diag.significant_count) / static_cast<double>(splits);
    return diag;
}

namespace {

struct ParsedSummaryFile {
    std::string target;
    std::string fuzzer;
    std::vector<double> ttc_or_censored;
    std::vector<double> edges;
    int crashes_found = 0;
};

ParsedSummaryFile load_summary_csv(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) {
        throw std::runtime_error("Failed to open summary CSV: " + path);
    }
    std::string header;
    if (!std::getline(ifs, header)) {
        throw std::runtime_error("Empty summary CSV: " + path);
    }

    std::vector<std::string> headers;
    {
        std::stringstream ss(header);
        std::string col;
        while (std::getline(ss, col, ',')) headers.push_back(col);
    }
    auto find_col = [&](const std::string& name) -> int {
        for (size_t i = 0; i < headers.size(); ++i) {
            if (headers[i] == name) return static_cast<int>(i);
        }
        return -1;
    };

    const int fuz_idx = find_col("fuzzer");
    const int tgt_idx = find_col("target");
    const int wall_idx = find_col("wall_time_s");
    const int ttc_idx = find_col("time_to_first_crash_s");
    const int edge_idx = find_col("edges_found");
    const int status_idx = find_col("status");
    if (fuz_idx < 0 || tgt_idx < 0 || wall_idx < 0 || ttc_idx < 0 || edge_idx < 0) {
        throw std::runtime_error("summary.csv missing required columns: " + path);
    }

    ParsedSummaryFile out;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ',')) cols.push_back(item);
        if (cols.size() < headers.size()) continue;

        if (out.fuzzer.empty()) out.fuzzer = cols[static_cast<size_t>(fuz_idx)];
        if (out.target.empty()) out.target = cols[static_cast<size_t>(tgt_idx)];

        const double wall = std::stod(cols[static_cast<size_t>(wall_idx)]);
        const double ttc = std::stod(cols[static_cast<size_t>(ttc_idx)]);
        const double edge = std::stod(cols[static_cast<size_t>(edge_idx)]);
        const bool is_crash =
            (ttc >= 0.0) ||
            (status_idx >= 0 && cols[static_cast<size_t>(status_idx)] == "crash");

        if (is_crash) ++out.crashes_found;
        // Censored timeout runs are preserved at wall_time_s (never dropped).
        out.ttc_or_censored.push_back(ttc >= 0.0 ? ttc : wall);
        out.edges.push_back(edge);
    }
    if (out.ttc_or_censored.empty()) {
        throw std::runtime_error("No trial rows found in summary CSV: " + path);
    }
    return out;
}

BaselineGroupStats build_group_stats(const ParsedSummaryFile& p,
                                     double a12,
                                     double p_val) {
    BaselineGroupStats s;
    s.target = p.target;
    s.fuzzer = p.fuzzer;
    s.trials = static_cast<int>(p.ttc_or_censored.size());
    s.crashes_found = p.crashes_found;
    s.median_ttc_s = fract::stats::median(p.ttc_or_censored);
    s.iqr_ttc_s = fract::stats::iqr(p.ttc_or_censored);
    // Median is censored if fewer than half the trials found a crash.
    s.median_censored = (p.crashes_found * 2 < s.trials);
    // Q3 falls in the censored tail if more than 25% of trials timed out.
    const int timeouts = s.trials - p.crashes_found;
    s.iqr_censored = (timeouts * 4 > s.trials);
    s.median_edges = fract::stats::median(p.edges);
    s.a12_vs_other = a12;
    s.mann_whitney_p = p_val;
    return s;
}

}  // namespace

CompareResult compare_summaries(const std::string& csv_a_path,
                                const std::string& csv_b_path) {
    ParsedSummaryFile pa = load_summary_csv(csv_a_path);
    ParsedSummaryFile pb = load_summary_csv(csv_b_path);

    auto mw = fract::stats::mann_whitney_u(pa.ttc_or_censored, pb.ttc_or_censored);
    double a12_ab =
        fract::stats::vargha_delaney_a12(pa.ttc_or_censored, pb.ttc_or_censored);
    double a12_ba = 1.0 - a12_ab;

    return {
        build_group_stats(pa, a12_ab, mw.p_value),
        build_group_stats(pb, a12_ba, mw.p_value),
    };
}

}  // namespace fract::eval
