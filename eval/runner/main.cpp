#include "runner.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

std::string get_flag(int argc, char* argv[], const std::string& name, const std::string& def = "") {
    for (int i = 2; i + 1 < argc; ++i) {
        if (argv[i] == name) return argv[i + 1];
    }
    return def;
}

void print_usage(const char* prog) {
    std::cerr << "Usage:\n"
              << "  " << prog << " run --config <path.json>\n"
              << "  " << prog << " analyze-aa --csv <summary.csv> [--splits 1000] [--seed 1] [--out <aa.csv>]\n"
              << "  " << prog << " compare --a <summary_a.csv> --b <summary_b.csv>\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 2;
    }

    std::string subcmd = argv[1];
    try {
        if (subcmd == "run") {
            std::string cfg_path = get_flag(argc, argv, "--config");
            if (cfg_path.empty()) { print_usage(argv[0]); return 2; }

            std::string cmd = argv[0];
            for (int i = 1; i < argc; ++i) cmd += std::string(" ") + argv[i];

            auto cfg = fract::eval::load_and_validate_config(cfg_path);
            auto results = fract::eval::execute_experiment(cfg, cmd);
            int crashes = 0;
            for (const auto& r : results) if (r.status == "crash") ++crashes;
            std::cout << "Completed " << results.size() << " trials (" << crashes
                      << " crashes). Wrote " << cfg.output_dir << "/summary.csv\n";
            return 0;
        }

        if (subcmd == "analyze-aa") {
            std::string csv = get_flag(argc, argv, "--csv");
            if (csv.empty()) { print_usage(argv[0]); return 2; }
            int splits = std::stoi(get_flag(argc, argv, "--splits", "1000"));
            uint64_t seed = std::stoull(get_flag(argc, argv, "--seed", "1"));
            std::string out = get_flag(argc, argv, "--out");

            auto d = fract::eval::analyze_aa_csv(csv, splits, seed, out);
            std::cout << std::fixed << std::setprecision(4)
                      << "A/A Analysis (" << d.total_trials << " trials, " << d.splits << " splits):\n"
                      << "  p < 0.05 rate: " << d.significant_count << "/" << d.splits
                      << " (" << (d.false_positive_rate * 100.0) << "%)\n"
                      << "  Example split: A median=" << d.example_median_a << " (IQR=" << d.example_iqr_a
                      << "), B median=" << d.example_median_b << " (IQR=" << d.example_iqr_b
                      << "), p=" << d.example_p_value << ", A12=" << d.example_a12 << "\n";
            return 0;
        }

        if (subcmd == "compare") {
            std::string a = get_flag(argc, argv, "--a");
            std::string b = get_flag(argc, argv, "--b");
            if (a.empty() || b.empty()) { print_usage(argv[0]); return 2; }

            auto cmp = fract::eval::compare_summaries(a, b);
            std::cout << "| Target | Fuzzer | Trials | Median time to crash (s) | IQR | "
                      << "Crashes found / trials | Median edges | A12 vs other fuzzer | Mann-Whitney p |\n"
                      << "|---|---|---:|---:|---:|---:|---:|---:|---:|\n";
            for (const auto& s : {cmp.a, cmp.b}) {
                std::ostringstream med, iqr;
                med << std::fixed << std::setprecision(3) << (s.median_censored ? ">" : "")
                    << s.median_ttc_s << (s.median_censored ? " (censored)" : "");
                if (s.iqr_censored) iqr << "censored";
                else iqr << std::fixed << std::setprecision(3) << s.iqr_ttc_s;

                std::cout << "| " << s.target << " | " << s.fuzzer << " | " << s.trials << " | "
                          << med.str() << " | " << iqr.str() << " | " << s.crashes_found << "/" << s.trials
                          << " | " << std::fixed << std::setprecision(1) << s.median_edges
                          << " | " << std::setprecision(3) << s.a12_vs_other
                          << " | " << std::setprecision(4) << s.mann_whitney_p << " |\n";
            }
            return 0;
        }

        print_usage(argv[0]);
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
