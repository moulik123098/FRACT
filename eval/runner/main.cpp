#include "runner.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

void print_usage(const char* prog) {
    std::cerr << "Usage:\n"
              << "  " << prog << " run --config <path.json>\n"
              << "  " << prog << " analyze-aa --csv <summary.csv> [--splits 1000] "
              << "[--seed 1] [--out <aa_splits.csv>]\n"
              << "  " << prog << " compare --a <summary_a.csv> --b <summary_b.csv>\n";
}

std::string join_args(int argc, char* argv[]) {
    std::ostringstream oss;
    for (int i = 0; i < argc; ++i) {
        if (i > 0) oss << ' ';
        oss << argv[i];
    }
    return oss.str();
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 2;
    }

    const std::string subcmd = argv[1];
    try {
        if (subcmd == "run") {
            std::string config_path;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--config" && i + 1 < argc) {
                    config_path = argv[++i];
                } else {
                    std::cerr << "Unknown or incomplete argument: " << arg << "\n";
                    return 2;
                }
            }
            if (config_path.empty()) {
                print_usage(argv[0]);
                return 2;
            }

            auto cfg = fract::eval::load_and_validate_config(config_path);
            auto results = fract::eval::execute_experiment(cfg, join_args(argc, argv));
            int crashes = 0;
            for (const auto& r : results) {
                if (r.status == "crash") ++crashes;
            }
            std::cout << "Completed " << results.size() << " trials (" << crashes
                      << " crashes). Wrote " << cfg.output_dir << "/summary.csv\n";
            return 0;
        }

        if (subcmd == "analyze-aa") {
            std::string csv_path;
            std::string out_csv;
            int splits = 1000;
            uint64_t seed = 1;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--csv" && i + 1 < argc) {
                    csv_path = argv[++i];
                } else if (arg == "--out" && i + 1 < argc) {
                    out_csv = argv[++i];
                } else if (arg == "--splits" && i + 1 < argc) {
                    splits = std::stoi(argv[++i]);
                } else if (arg == "--seed" && i + 1 < argc) {
                    seed = std::stoull(argv[++i]);
                } else {
                    std::cerr << "Unknown or incomplete argument: " << arg << "\n";
                    return 2;
                }
            }
            if (csv_path.empty()) {
                print_usage(argv[0]);
                return 2;
            }

            auto diag = fract::eval::analyze_aa_csv(csv_path, splits, seed, out_csv);
            std::cout << std::fixed << std::setprecision(4)
                      << "A/A Analysis (" << diag.total_trials << " trials, "
                      << diag.splits << " splits):\n"
                      << "  p < 0.05 rate: " << diag.significant_count << "/"
                      << diag.splits << " (" << (diag.false_positive_rate * 100.0)
                      << "%)\n"
                      << "  Example split: A median=" << diag.example_median_a
                      << " (IQR=" << diag.example_iqr_a << "), B median="
                      << diag.example_median_b << " (IQR=" << diag.example_iqr_b
                      << "), p=" << diag.example_p_value
                      << ", A12=" << diag.example_a12 << "\n";
            return 0;
        }

        if (subcmd == "compare") {
            std::string csv_a;
            std::string csv_b;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--a" && i + 1 < argc) {
                    csv_a = argv[++i];
                } else if (arg == "--b" && i + 1 < argc) {
                    csv_b = argv[++i];
                } else {
                    std::cerr << "Unknown or incomplete argument: " << arg << "\n";
                    return 2;
                }
            }
            if (csv_a.empty() || csv_b.empty()) {
                print_usage(argv[0]);
                return 2;
            }

            auto cmp = fract::eval::compare_summaries(csv_a, csv_b);
            auto fmt_med = [](const fract::eval::BaselineGroupStats& s) {
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(3);
                if (s.median_censored) oss << ">" << s.median_ttc_s << " (censored)";
                else oss << s.median_ttc_s;
                return oss.str();
            };
            auto fmt_iqr = [](const fract::eval::BaselineGroupStats& s) {
                if (s.iqr_censored) return std::string("censored");
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(3) << s.iqr_ttc_s;
                return oss.str();
            };

            std::cout << "| Target | Fuzzer | Trials | Median time to crash (s) | IQR | "
                      << "Crashes found / trials | Median edges | A12 vs other fuzzer | Mann-Whitney p |\n"
                      << "|---|---|---:|---:|---:|---:|---:|---:|---:|\n";
            for (const auto& s : {cmp.a, cmp.b}) {
                std::cout << "| " << s.target << " | " << s.fuzzer << " | "
                          << s.trials << " | " << fmt_med(s) << " | "
                          << fmt_iqr(s) << " | " << s.crashes_found << "/"
                          << s.trials << " | " << std::fixed << std::setprecision(1)
                          << s.median_edges << " | " << std::setprecision(3)
                          << s.a12_vs_other << " | " << std::setprecision(4)
                          << s.mann_whitney_p << " |\n";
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
