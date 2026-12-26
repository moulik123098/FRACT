#include "adapters/aflpp_adapter.hpp"
#include "adapters/fuzzer_adapter.hpp"
#include "adapters/libfuzzer_adapter.hpp"
#include "runner.hpp"
#include "simple_json.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

#define EXPECT_TRUE(cond)                                                      \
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
using fract::common::JsonValue;

void test_json_roundtrip() {
    JsonValue v = JsonValue::parse(
        R"({"name":"demo","trials":5,"cpus":[0,1],"flag":true})");
    EXPECT_TRUE(v.at("name").as_string() == "demo");
    EXPECT_TRUE(v.at("trials").as_int() == 5);
    EXPECT_TRUE(v.at("cpus").as_array().size() == 2);
    EXPECT_TRUE(v.at("flag").as_bool());
}

void test_config_validation_rejects_empty_seeds() {
    const fs::path tmp = "/tmp/fract_runner_test_val";
    fs::remove_all(tmp);
    fs::create_directories(tmp / "empty_seeds");

    // Create a dummy executable target
    const fs::path target = tmp / "dummy_target";
    {
        std::ofstream ofs(target);
        ofs << "#!/bin/sh\nexit 0\n";
    }
    fs::permissions(target, fs::perms::owner_exec | fs::perms::owner_read |
                                fs::perms::owner_write);

    const fs::path cfg_path = tmp / "bad.json";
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
    EXPECT_TRUE(threw);
    fs::remove_all(tmp);
}

void test_aflpp_adapter_parsing() {
    const fs::path tmp = "/tmp/fract_runner_test_afl";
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

    TrialSpec spec;
    spec.target = "./target";
    spec.target_name = "packet_parser";
    spec.seeds = "./seeds";
    spec.trial_dir = tmp.string();
    spec.trial_id = 1;
    spec.seed = 42;
    spec.cpu = 0;
    spec.timeout_seconds = 60;

    AflppAdapter adapter;
    auto argv = adapter.build_argv(spec);
    EXPECT_TRUE(!argv.empty() && argv[0] == "afl-fuzz");

    auto res = adapter.parse_result(spec, 0, 1.30);
    EXPECT_TRUE(res.status == "crash");
    EXPECT_TRUE(res.edges_found == 27);
    EXPECT_TRUE(res.total_execs == 1875);
    EXPECT_TRUE(res.crashes >= 1);
    EXPECT_TRUE(res.time_to_first_crash_s > 1.2 && res.time_to_first_crash_s < 1.3);

    auto ts = adapter.parse_timeseries(spec);
    EXPECT_TRUE(ts.size() == 2);
    EXPECT_TRUE(ts[1].edges_found == 27);
    fs::remove_all(tmp);
}

void test_libfuzzer_adapter_parsing() {
    const fs::path tmp = "/tmp/fract_runner_test_lf";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    {
        std::ofstream ofs(tmp / "fuzzer.log");
        ofs << "#3\tINITED cov: 14 ft: 15 corp: 3/24b exec/s: 0 rss: 30Mb\n";
        ofs << "#1200\tNEW    cov: 24 ft: 29 corp: 8/68b lim: 8 exec/s: 6000 rss: 31Mb\n";
        ofs << "==1234==ERROR: AddressSanitizer: stack-buffer-overflow\n";
        ofs << "Test unit written to " << (tmp / "crash-abcd").string() << "\n";
    }

    TrialSpec spec;
    spec.target = "./lf_bin";
    spec.target_name = "magic_value";
    spec.seeds = "./seeds";
    spec.trial_dir = tmp.string();
    spec.trial_id = 1;
    spec.seed = 7;
    spec.timeout_seconds = 60;

    LibFuzzerAdapter adapter;
    auto argv = adapter.build_argv(spec);
    EXPECT_TRUE(!argv.empty() && argv[0] == "./lf_bin");

    auto res = adapter.parse_result(spec, 77, 0.25);
    EXPECT_TRUE(res.status == "crash");
    EXPECT_TRUE(res.edges_found == 24);
    EXPECT_TRUE(res.total_execs == 1200);
    EXPECT_TRUE(res.crashes == 1);
    EXPECT_TRUE(res.crash_artifact.find("crash-abcd") != std::string::npos);
    fs::remove_all(tmp);
}

void test_aa_analysis_on_synthetic_trials() {
    const fs::path tmp = "/tmp/fract_runner_test_aa";
    fs::remove_all(tmp);
    fs::create_directories(tmp);
    const fs::path csv_path = tmp / "summary.csv";

    {
        std::ofstream ofs(csv_path);
        ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";
        std::mt19937_64 rng(999);
        std::uniform_real_distribution<double> dist(1.0, 10.0);
        for (int i = 1; i <= 30; ++i) {
            double v = dist(rng);
            ofs << "aflpp,toy," << i << "," << i << ",0," << v << ",1000,"
                << v << ",20,5000,1,crash\n";
        }
    }

    auto diag = analyze_aa_csv(csv_path.string(), 500, 123,
                               (tmp / "aa_splits.csv").string());
    EXPECT_TRUE(diag.total_trials == 30);
    EXPECT_TRUE(diag.splits == 500);
    // False-positive rate on i.i.d. A/A draws should stay near ~5% (< 12%).
    EXPECT_TRUE(diag.false_positive_rate < 0.12);
    EXPECT_TRUE(fs::exists(tmp / "aa_splits.csv"));
    fs::remove_all(tmp);
}

void test_compare_summaries_with_censoring() {
    const fs::path tmp = "/tmp/fract_runner_test_cmp";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    const fs::path a_csv = tmp / "a.csv";
    const fs::path b_csv = tmp / "b.csv";
    {
        std::ofstream ofs(a_csv);
        ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";
        ofs << "aflpp,nested,1,1,0,1.0,1000,1.0,20,1000,1,crash\n";
        ofs << "aflpp,nested,2,2,0,2.0,1000,2.0,22,2000,1,crash\n";
        ofs << "aflpp,nested,3,3,0,3.0,1000,3.0,24,3000,1,crash\n";
        ofs << "aflpp,nested,4,4,0,4.0,1000,4.0,26,4000,1,crash\n";
    }
    {
        std::ofstream ofs(b_csv);
        ofs << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,"
               "time_to_first_crash_s,edges_found,total_execs,crashes,status\n";
        // 3 out of 4 timed out (censored at 60s)
        ofs << "libfuzzer,nested,1,1,0,10.0,1000,10.0,15,10000,1,crash\n";
        ofs << "libfuzzer,nested,2,2,0,60.0,1000,-1,12,60000,0,timeout\n";
        ofs << "libfuzzer,nested,3,3,0,60.0,1000,-1,12,60000,0,timeout\n";
        ofs << "libfuzzer,nested,4,4,0,60.0,1000,-1,12,60000,0,timeout\n";
    }

    auto cmp = compare_summaries(a_csv.string(), b_csv.string());
    EXPECT_TRUE(cmp.a.trials == 4 && cmp.a.crashes_found == 4);
    EXPECT_TRUE(!cmp.a.median_censored);
    EXPECT_TRUE(cmp.b.trials == 4 && cmp.b.crashes_found == 1);
    EXPECT_TRUE(cmp.b.median_censored);
    EXPECT_TRUE(cmp.b.iqr_censored);
    EXPECT_TRUE(cmp.a.a12_vs_other < 0.01);  // A has smaller crash times than B
    EXPECT_TRUE(cmp.a.mann_whitney_p < 0.05);
    fs::remove_all(tmp);
}

}  // namespace

int main() {
    test_json_roundtrip();
    test_config_validation_rejects_empty_seeds();
    test_aflpp_adapter_parsing();
    test_libfuzzer_adapter_parsing();
    test_aa_analysis_on_synthetic_trials();
    test_compare_summaries_with_censoring();
    std::cout << "All fract-exp runner tests passed.\n";
    return 0;
}
