#include "adapters.hpp"
#include "runner.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAIL: " << #cond << " at " << __FILE__ << ":"        \
                      << __LINE__ << "\n";                                     \
            std::exit(1);                                                      \
        }                                                                      \
    } while (false)

namespace {

namespace fs = std::filesystem;
using namespace fract::eval;

void test_config_validation_rejects_empty_seeds() {
    fs::path tmp = "/tmp/fract_runner_test_val";
    fs::remove_all(tmp);
    fs::create_directories(tmp / "empty_seeds");

    fs::path target = tmp / "dummy_target";
    {
        std::ofstream ofs(target);
        ofs << "#!/bin/sh\nexit 0\n";
    }
    fs::permissions(target, fs::perms::owner_exec | fs::perms::owner_read |
                                fs::perms::owner_write);

    fs::path cfg_path = tmp / "bad.json";
    {
        std::ofstream ofs(cfg_path);
        ofs << "{\n"
            << "  \"name\": \"bad\",\n"
            << "  \"target\": \"" << target.string() << "\",\n"
            << "  \"fuzzer\": \"libfuzzer\",\n"
            << "  \"seeds\": \"" << (tmp / "empty_seeds").string() << "\",\n"
            << "  \"timeout_seconds\": 10,\n"
            << "  \"trials\": 2,\n"
            << "  \"cpus\": [0],\n"
            << "  \"output_dir\": \"" << (tmp / "out").string() << "\"\n"
            << "}\n";
    }

    bool threw = false;
    try {
        (void)load_and_validate_config(cfg_path.string());
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
    fs::remove_all(tmp);
}

void test_aflpp_parsing() {
    fs::path tmp = "/tmp/fract_runner_test_afl";
    fs::remove_all(tmp);
    fs::create_directories(tmp / "afl_out" / "default" / "crashes");

    {
        std::ofstream ofs(tmp / "afl_out" / "default" / "plot_data");
        ofs << "# relative_time, cycles_done, cur_item, corpus_count, "
               "pending_total, pending_favs, map_size, saved_crashes, "
               "saved_hangs, max_depth, execs_per_sec, total_execs, edges_found\n";
        ofs << "0.50, 0, 0, 3, 2, 1, 0.12%, 0, 0, 2, 1200.0, 600, 18\n";
        ofs << "1.25, 0, 1, 5, 1, 1, 0.18%, 1, 0, 4, 1500.0, 1875, 27\n";
    }
    {
        std::ofstream ofs(tmp / "afl_out" / "default" / "crashes" / "id:000000,sig:06");
        ofs << "PK\x01\x14STAAAAAAAAAAAAAAAAAA";
    }

    TrialSpec spec{"./target", "packet_parser", "./seeds", tmp.string(), 1, 42, 0, 60, {}};
    auto argv = build_fuzzer_args("aflpp", spec);
    CHECK(!argv.empty() && argv[0] == "afl-fuzz");

    auto res = parse_fuzzer_result("aflpp", spec, 0, 1.30);
    CHECK(res.status == "crash");
    CHECK(res.edges_found == 27);
    CHECK(res.total_execs == 1875);
    CHECK(res.crashes >= 1);
    CHECK(res.time_to_first_crash_s > 1.2 && res.time_to_first_crash_s < 1.3);

    auto ts = parse_fuzzer_timeseries("aflpp", spec);
    CHECK(ts.size() == 2);
    CHECK(ts[1].edges_found == 27);
    fs::remove_all(tmp);
}

void test_libfuzzer_parsing() {
    fs::path tmp = "/tmp/fract_runner_test_lf";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    {
        std::ofstream ofs(tmp / "fuzzer.log");
        ofs << "#3\tINITED cov: 14 ft: 15 corp: 3/24b exec/s: 0 rss: 30Mb\n";
        ofs << "#1200\tNEW    cov: 24 ft: 29 corp: 8/68b lim: 8 exec/s: 6000 rss: 31Mb\n";
        ofs << "==1234==ERROR: AddressSanitizer: stack-buffer-overflow\n";
        ofs << "Test unit written to " << (tmp / "crash-abcd").string() << "\n";
    }

    TrialSpec spec{"./lf_bin", "magic_value", "./seeds", tmp.string(), 1, 7, 0, 60, {}};
    auto argv = build_fuzzer_args("libfuzzer", spec);
    CHECK(!argv.empty() && argv[0] == "./lf_bin");

    auto res = parse_fuzzer_result("libfuzzer", spec, 77, 0.25);
    CHECK(res.status == "crash");
    CHECK(res.edges_found == 24);
    CHECK(res.total_execs == 1200);
    CHECK(res.crashes == 1);
    fs::remove_all(tmp);
}

void test_aa_and_compare() {
    fs::path tmp = "/tmp/fract_runner_test_aa";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    fs::path a_csv = tmp / "a.csv";
    fs::path b_csv = tmp / "b.csv";
    {
        std::ofstream ofs(a_csv);
        ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";
        std::mt19937_64 rng(999);
        std::uniform_real_distribution<double> dist(1.0, 5.0);
        for (int i = 1; i <= 20; ++i) {
            double v = dist(rng);
            ofs << "aflpp,toy," << i << "," << i << ",0," << v << ",1000,"
                << v << ",20,5000,1,crash\n";
        }
    }
    {
        std::ofstream ofs(b_csv);
        ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";
        for (int i = 1; i <= 4; ++i) {
            ofs << "libfuzzer,toy," << i << "," << i << ",0,60.0,1000,-1,12,60000,0,timeout\n";
        }
    }

    auto diag = analyze_aa_csv(a_csv.string(), 200, 123);
    CHECK(diag.total_trials == 20);
    CHECK(diag.false_positive_rate < 0.15);

    auto cmp = compare_summaries(a_csv.string(), b_csv.string());
    CHECK(!cmp.a.median_censored);
    CHECK(cmp.b.median_censored);
    CHECK(cmp.a.mann_whitney_p < 0.05);
    fs::remove_all(tmp);
}

}  // namespace

int main() {
    test_config_validation_rejects_empty_seeds();
    test_aflpp_parsing();
    test_libfuzzer_parsing();
    test_aa_and_compare();
    std::cout << "All fract-exp runner tests passed.\n";
    return 0;
}
