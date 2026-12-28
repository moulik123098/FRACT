#include "runner.hpp"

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
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

#ifdef __linux__
#include <sched.h>
#endif

namespace fract::eval {

namespace fs = std::filesystem;

namespace {

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string unquote(const std::string& s) {
    std::string t = trim(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') {
        return t.substr(1, t.size() - 2);
    }
    return t;
}

std::map<std::string, std::string> parse_flat_json(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) throw std::runtime_error("Cannot open config: " + path);

    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(ifs, line)) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string key = unquote(line.substr(0, colon));
        std::string val = trim(line.substr(colon + 1));
        if (!val.empty() && val.back() == ',') val.pop_back();
        if (!key.empty()) kv[key] = trim(val);
    }
    return kv;
}

std::vector<std::string> parse_array(const std::string& raw) {
    std::vector<std::string> out;
    if (raw.size() < 2 || raw.front() != '[' || raw.back() != ']') return out;
    std::stringstream ss(raw.substr(1, raw.size() - 2));
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string s = unquote(item);
        if (!s.empty()) out.push_back(s);
    }
    return out;
}

struct ChildStatus {
    int exit_code = -1;
    double wall_time_s = 0.0;
    bool timed_out = false;
};

ChildStatus run_child(const std::vector<std::string>& argv,
                      const std::vector<std::pair<std::string, std::string>>& env,
                      const fs::path& log_path,
                      int cpu_id,
                      int timeout_seconds) {
    using clock = std::chrono::steady_clock;
    auto start = clock::now();

    pid_t pid = ::fork();
    if (pid < 0) throw std::runtime_error("fork() failed");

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
        for (const auto& [k, v] : env) ::setenv(k.c_str(), v.c_str(), 1);

        int fd = ::open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            ::dup2(fd, STDOUT_FILENO);
            ::dup2(fd, STDERR_FILENO);
            ::close(fd);
        }

        std::vector<char*> c_argv;
        for (const auto& s : argv) c_argv.push_back(const_cast<char*>(s.c_str()));
        c_argv.push_back(nullptr);
        ::execvp(c_argv[0], c_argv.data());
        _exit(127);
    }

    int status = 0;
    bool killed = false;
    double deadline = static_cast<double>(timeout_seconds) + 5.0;

    while (::waitpid(pid, &status, WNOHANG) == 0) {
        double elapsed = std::chrono::duration<double>(clock::now() - start).count();
        if (elapsed >= deadline) {
            killed = true;
            ::kill(-pid, SIGTERM);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            ::kill(-pid, SIGKILL);
            ::waitpid(pid, &status, 0);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    double wall_s = std::chrono::duration<double>(clock::now() - start).count();
    int code = WIFEXITED(status) ? WEXITSTATUS(status)
                                 : (WIFSIGNALED(status) ? 128 + WTERMSIG(status) : -1);
    return {code, wall_s, killed};
}

struct CsvSummary {
    std::string fuzzer;
    std::string target;
    std::vector<double> times;
    std::vector<double> edges;
    int crashes_found = 0;
};

CsvSummary read_summary_csv(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) throw std::runtime_error("Cannot open CSV: " + path);

    std::string line;
    std::getline(ifs, line);  // skip header

    // Column order written by execute_experiment:
    // 0:fuzzer, 1:target, 5:wall_time_s, 7:time_to_first_crash_s, 8:edges_found
    CsvSummary out;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ',')) cols.push_back(item);
        if (cols.size() < 12) continue;

        out.fuzzer = cols[0];
        out.target = cols[1];
        double wall = std::stod(cols[5]);
        double ttc = std::stod(cols[7]);
        if (ttc >= 0.0) ++out.crashes_found;
        // Censored timeout runs (ttc == -1) stay in the dataset at wall_time_s.
        out.times.push_back(ttc >= 0.0 ? ttc : wall);
        out.edges.push_back(std::stod(cols[8]));
    }
    if (out.times.empty()) throw std::runtime_error("No trial rows in " + path);
    return out;
}

}  // namespace

RunConfig load_and_validate_config(const std::string& config_path) {
    auto kv = parse_flat_json(config_path);
    auto req = [&](const std::string& k) {
        if (!kv.count(k)) throw std::runtime_error("Missing key: " + k);
        return unquote(kv[k]);
    };

    RunConfig cfg;
    cfg.name = req("name");
    cfg.target = req("target");
    cfg.target_name = kv.count("target_name") ? unquote(kv["target_name"])
                                             : fs::path(cfg.target).filename().string();
    cfg.fuzzer = req("fuzzer");
    cfg.seeds = req("seeds");
    cfg.output_dir = req("output_dir");
    cfg.timeout_seconds = std::stoi(req("timeout_seconds"));
    cfg.trials = std::stoi(req("trials"));
    if (kv.count("seed_base")) cfg.seed_base = std::stoi(kv["seed_base"]);
    if (kv.count("cpus")) {
        for (const auto& s : parse_array(kv["cpus"])) cfg.cpus.push_back(std::stoi(s));
    }
    if (kv.count("extra_args")) cfg.extra_args = parse_array(kv["extra_args"]);

    // Enforce runner invariants before starting any trials.
    if (!fs::exists(cfg.target) || ::access(cfg.target.c_str(), X_OK) != 0) {
        throw std::runtime_error("Target missing or not executable: " + cfg.target);
    }
    bool has_seed = fs::exists(cfg.seeds) && fs::is_directory(cfg.seeds);
    if (has_seed) {
        has_seed = false;
        for (const auto& e : fs::directory_iterator(cfg.seeds)) {
            if (e.is_regular_file()) { has_seed = true; break; }
        }
    }
    if (!has_seed) throw std::runtime_error("Seed directory missing or empty: " + cfg.seeds);
    if (cfg.timeout_seconds <= 0 || cfg.trials <= 0 || cfg.cpus.empty()) {
        throw std::runtime_error("Invalid timeout_seconds, trials, or cpus");
    }
    if (cfg.fuzzer != "aflpp" && cfg.fuzzer != "libfuzzer") {
        throw std::runtime_error("Unknown fuzzer: " + cfg.fuzzer);
    }
    unsigned int hw = std::thread::hardware_concurrency();
    for (int c : cfg.cpus) {
        if (c < 0 || (hw > 0 && static_cast<unsigned int>(c) >= hw)) {
            throw std::runtime_error("Invalid CPU id: " + std::to_string(c));
        }
    }
    return cfg;
}

std::vector<TrialResult> execute_experiment(const RunConfig& cfg,
                                            const std::string& command_line) {
    fs::create_directories(cfg.output_dir);

    char host[256] = {};
    ::gethostname(host, sizeof(host) - 1);
    std::ofstream meta(fs::path(cfg.output_dir) / "metadata.json");
    meta << "{\n  \"name\": \"" << cfg.name << "\",\n"
         << "  \"fuzzer\": \"" << cfg.fuzzer << "\",\n"
         << "  \"target\": \"" << cfg.target << "\",\n"
         << "  \"trials\": " << cfg.trials << ",\n"
         << "  \"timeout_seconds\": " << cfg.timeout_seconds << ",\n"
         << "  \"hostname\": \"" << host << "\",\n"
         << "  \"command_line\": \"" << command_line << "\"\n}\n";

    std::ofstream sum_ofs(fs::path(cfg.output_dir) / "summary.csv");
    sum_ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";

    std::ofstream ts_ofs(fs::path(cfg.output_dir) / "timeseries.csv");
    ts_ofs << "fuzzer,target,trial,time_s,edges_found,total_execs,execs_per_sec,crashes\n";

    std::vector<TrialResult> results;
    for (int i = 0; i < cfg.trials; ++i) {
        int trial_id = i + 1;
        fs::path trial_dir = fs::path(cfg.output_dir) / ("trial_" + std::to_string(trial_id));
        if (fs::exists(trial_dir) && !fs::is_empty(trial_dir)) {
            throw std::runtime_error("Trial directory already non-empty: " + trial_dir.string());
        }
        fs::create_directories(trial_dir);

        // Copy seeds per trial so libFuzzer doesn't modify shared seed folders.
        fs::path seeds_in = trial_dir / "seeds_in";
        fs::create_directories(seeds_in);
        for (const auto& e : fs::directory_iterator(cfg.seeds)) {
            if (e.is_regular_file()) {
                fs::copy_file(e.path(), seeds_in / e.path().filename(),
                              fs::copy_options::overwrite_existing);
            }
        }

        TrialSpec spec{cfg.target, cfg.target_name, seeds_in.string(), trial_dir.string(),
                       trial_id, cfg.seed_base + i, cfg.cpus[static_cast<size_t>(i) % cfg.cpus.size()],
                       cfg.timeout_seconds, cfg.extra_args};

        ChildStatus st = run_child(build_fuzzer_args(cfg.fuzzer, spec),
                                   get_fuzzer_env(cfg.fuzzer),
                                   trial_dir / "fuzzer.log", spec.cpu, cfg.timeout_seconds);

        TrialResult row = parse_fuzzer_result(cfg.fuzzer, spec, st.exit_code, st.wall_time_s);
        if (st.timed_out && row.status != "crash") row.status = "timeout";

        sum_ofs << row.fuzzer << "," << row.target << "," << row.trial_id << ","
                << row.seed << "," << row.cpu << ","
                << std::fixed << std::setprecision(4) << row.wall_time_s << ","
                << std::setprecision(2) << row.execs_per_sec << ","
                << std::setprecision(4) << row.time_to_first_crash_s << ","
                << row.edges_found << "," << row.total_execs << ","
                << row.crashes << "," << row.status << "\n";
        sum_ofs.flush();

        for (const auto& pt : parse_fuzzer_timeseries(cfg.fuzzer, spec)) {
            ts_ofs << cfg.fuzzer << "," << cfg.target_name << "," << trial_id << ","
                   << std::fixed << std::setprecision(3) << pt.time_s << ","
                   << pt.edges_found << "," << pt.total_execs << ","
                   << std::setprecision(2) << pt.execs_per_sec << ","
                   << pt.crashes << "\n";
        }
        ts_ofs.flush();
        results.push_back(std::move(row));
    }
    return results;
}

AADiagnostic analyze_aa_csv(const std::string& summary_csv_path,
                            int splits,
                            uint64_t rng_seed,
                            const std::string& out_csv_path) {
    CsvSummary data = read_summary_csv(summary_csv_path);
    if (data.times.size() < 4) throw std::runtime_error("Need >= 4 trials for A/A test");

    std::ofstream out_ofs;
    if (!out_csv_path.empty()) {
        out_ofs.open(out_csv_path);
        out_ofs << "split,median_a,iqr_a,median_b,iqr_b,u1,u2,p_value,a12\n";
    }

    std::mt19937_64 rng(rng_seed);
    std::vector<size_t> idx(data.times.size());
    std::iota(idx.begin(), idx.end(), 0);
    size_t half = data.times.size() / 2;

    AADiagnostic diag;
    diag.total_trials = static_cast<int>(data.times.size());
    diag.splits = splits;

    for (int s = 0; s < splits; ++s) {
        std::shuffle(idx.begin(), idx.end(), rng);
        std::vector<double> a, b;
        for (size_t i = 0; i < half; ++i) a.push_back(data.times[idx[i]]);
        for (size_t i = half; i < data.times.size(); ++i) b.push_back(data.times[idx[i]]);

        auto mw = fract::stats::mann_whitney_u(a, b);
        double a12 = fract::stats::vargha_delaney_a12(a, b);
        if (mw.p_value < 0.05) ++diag.significant_count;

        double ma = fract::stats::median(a), ia = fract::stats::iqr(a);
        double mb = fract::stats::median(b), ib = fract::stats::iqr(b);
        if (s == 0) {
            diag.example_median_a = ma;
            diag.example_iqr_a = ia;
            diag.example_median_b = mb;
            diag.example_iqr_b = ib;
            diag.example_p_value = mw.p_value;
            diag.example_a12 = a12;
        }
        if (out_ofs.is_open()) {
            out_ofs << (s + 1) << "," << std::fixed << std::setprecision(4)
                    << ma << "," << ia << "," << mb << "," << ib << ","
                    << mw.u1 << "," << mw.u2 << "," << std::setprecision(6)
                    << mw.p_value << "," << a12 << "\n";
        }
    }
    diag.false_positive_rate = static_cast<double>(diag.significant_count) / splits;
    return diag;
}

CompareResult compare_summaries(const std::string& csv_a_path,
                                const std::string& csv_b_path) {
    auto summarize = [](const CsvSummary& d, double a12, double p) {
        BaselineGroupStats st;
        st.target = d.target;
        st.fuzzer = d.fuzzer;
        st.trials = static_cast<int>(d.times.size());
        st.crashes_found = d.crashes_found;
        st.median_ttc_s = fract::stats::median(d.times);
        st.iqr_ttc_s = fract::stats::iqr(d.times);
        st.median_censored = (d.crashes_found * 2 < st.trials);
        st.iqr_censored = ((st.trials - d.crashes_found) * 4 > st.trials);
        st.median_edges = fract::stats::median(d.edges);
        st.a12_vs_other = a12;
        st.mann_whitney_p = p;
        return st;
    };

    CsvSummary a = read_summary_csv(csv_a_path);
    CsvSummary b = read_summary_csv(csv_b_path);
    auto mw = fract::stats::mann_whitney_u(a.times, b.times);
    double a12 = fract::stats::vargha_delaney_a12(a.times, b.times);
    return {summarize(a, a12, mw.p_value), summarize(b, 1.0 - a12, mw.p_value)};
}

}  // namespace fract::eval
