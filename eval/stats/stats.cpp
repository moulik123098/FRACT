#include "stats.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <utility>

namespace fract::stats {

namespace {

double sorted_median(const double* data, size_t n) {
    if (n == 0) {
        throw std::invalid_argument("sorted_median: empty range");
    }
    if (n % 2 == 1) {
        return data[n / 2];
    }
    return 0.5 * (data[n / 2 - 1] + data[n / 2]);
}

struct RankedSummary {
    double r1 = 0.0;
    double tie_cube_sum = 0.0;
};

RankedSummary compute_ranks(const std::vector<double>& a,
                            const std::vector<double>& b) {
    struct Item {
        double val;
        int group;  // 0 for a, 1 for b
    };

    std::vector<Item> all;
    all.reserve(a.size() + b.size());
    for (double v : a) all.push_back({v, 0});
    for (double v : b) all.push_back({v, 1});

    std::sort(all.begin(), all.end(),
              [](const Item& x, const Item& y) { return x.val < y.val; });

    RankedSummary out;
    size_t i = 0;
    const size_t n = all.size();
    while (i < n) {
        size_t j = i + 1;
        while (j < n && all[j].val == all[i].val) {
            ++j;
        }
        const double t = static_cast<double>(j - i);
        // Average 1-based rank over [i, j): ((i + 1) + j) / 2.0
        const double avg_rank = 0.5 * (static_cast<double>(i + 1) + static_cast<double>(j));
        for (size_t k = i; k < j; ++k) {
            if (all[k].group == 0) {
                out.r1 += avg_rank;
            }
        }
        if (t > 1.0) {
            out.tie_cube_sum += (t * t * t - t);
        }
        i = j;
    }
    return out;
}

}  // namespace

double median(std::vector<double> values) {
    if (values.empty()) {
        throw std::invalid_argument("median: empty input");
    }
    std::sort(values.begin(), values.end());
    return sorted_median(values.data(), values.size());
}

double iqr(std::vector<double> values) {
    if (values.empty()) {
        throw std::invalid_argument("iqr: empty input");
    }
    if (values.size() == 1) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const size_t n = values.size();
    const size_t lower_n = n / 2;
    const size_t upper_start = (n + 1) / 2;
    const double q1 = sorted_median(values.data(), lower_n);
    const double q3 = sorted_median(values.data() + upper_start, n - upper_start);
    return q3 - q1;
}

MannWhitneyResult mann_whitney_u(std::vector<double> a, std::vector<double> b) {
    if (a.empty() || b.empty()) {
        throw std::invalid_argument("mann_whitney_u: empty group");
    }

    const double n1 = static_cast<double>(a.size());
    const double n2 = static_cast<double>(b.size());
    const double n = n1 + n2;

    const RankedSummary ranked = compute_ranks(a, b);
    const double u1 = ranked.r1 - 0.5 * n1 * (n1 + 1.0);
    const double u2 = n1 * n2 - u1;
    const double mu = 0.5 * n1 * n2;

    const double tie_term =
        (n > 1.0) ? (ranked.tie_cube_sum / (n * (n - 1.0))) : 0.0;
    const double variance = (n1 * n2 / 12.0) * ((n + 1.0) - tie_term);

    MannWhitneyResult res;
    res.u1 = u1;
    res.u2 = u2;
    if (variance <= 0.0) {
        res.z = 0.0;
        res.p_value = 1.0;
        return res;
    }

    const double sigma = std::sqrt(variance);
    res.z = (u1 - mu) / sigma;
    res.p_value = std::min(1.0, std::max(0.0, std::erfc(std::abs(res.z) / std::sqrt(2.0))));
    return res;
}

double vargha_delaney_a12(const std::vector<double>& a,
                          const std::vector<double>& b) {
    if (a.empty() || b.empty()) {
        throw std::invalid_argument("vargha_delaney_a12: empty group");
    }
    const double n1 = static_cast<double>(a.size());
    const double n2 = static_cast<double>(b.size());
    const RankedSummary ranked = compute_ranks(a, b);
    const double a12 = (ranked.r1 / n1 - 0.5 * (n1 + 1.0)) / n2;
    return std::min(1.0, std::max(0.0, a12));
}

BootstrapCI bootstrap_median_ci(std::vector<double> values,
                                int iterations,
                                double alpha,
                                uint64_t seed) {
    if (values.empty()) {
        throw std::invalid_argument("bootstrap_median_ci: empty input");
    }
    if (iterations <= 0) {
        throw std::invalid_argument("bootstrap_median_ci: iterations must be > 0");
    }
    if (alpha <= 0.0 || alpha >= 1.0) {
        throw std::invalid_argument("bootstrap_median_ci: alpha must be in (0, 1)");
    }

    const double est = median(values);
    const size_t n = values.size();
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> dist(0, n - 1);

    std::vector<double> sample(n);
    std::vector<double> boot_medians;
    boot_medians.reserve(static_cast<size_t>(iterations));

    for (int i = 0; i < iterations; ++i) {
        for (size_t j = 0; j < n; ++j) {
            sample[j] = values[dist(rng)];
        }
        std::sort(sample.begin(), sample.end());
        boot_medians.push_back(sorted_median(sample.data(), n));
    }

    std::sort(boot_medians.begin(), boot_medians.end());
    const size_t lo_idx = static_cast<size_t>(
        std::floor((alpha * 0.5) * static_cast<double>(boot_medians.size() - 1)));
    const size_t hi_idx = static_cast<size_t>(
        std::ceil((1.0 - alpha * 0.5) * static_cast<double>(boot_medians.size() - 1)));

    return {boot_medians[lo_idx], boot_medians[hi_idx], est};
}

}  // namespace fract::stats
