#include "stats.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace fract::stats {

namespace {

double sorted_median(const double* data, size_t n) {
    if (n == 0) throw std::invalid_argument("empty range");
    if (n % 2 == 1) return data[n / 2];
    return 0.5 * (data[n / 2 - 1] + data[n / 2]);
}

struct RankResult {
    double r1 = 0.0;            // sum of ranks for group A
    double tie_cube_sum = 0.0;  // sum(t^3 - t) across tied groups
};

// Combines groups A and B, sorts them, and assigns average 1-based ranks to ties.
RankResult rank_groups(const std::vector<double>& a, const std::vector<double>& b) {
    struct Entry {
        double val;
        int group;  // 0 = A, 1 = B
    };

    std::vector<Entry> all;
    all.reserve(a.size() + b.size());
    for (double v : a) all.push_back({v, 0});
    for (double v : b) all.push_back({v, 1});

    std::sort(all.begin(), all.end(),
              [](const Entry& x, const Entry& y) { return x.val < y.val; });

    RankResult out;
    size_t i = 0;
    while (i < all.size()) {
        size_t j = i + 1;
        while (j < all.size() && all[j].val == all[i].val) ++j;

        double count = static_cast<double>(j - i);
        double avg_rank = 0.5 * static_cast<double>(i + 1 + j);
        for (size_t k = i; k < j; ++k) {
            if (all[k].group == 0) out.r1 += avg_rank;
        }
        if (count > 1.0) out.tie_cube_sum += (count * count * count - count);
        i = j;
    }
    return out;
}

}  // namespace

double median(std::vector<double> values) {
    if (values.empty()) throw std::invalid_argument("median: empty input");
    std::sort(values.begin(), values.end());
    return sorted_median(values.data(), values.size());
}

double iqr(std::vector<double> values) {
    if (values.empty()) throw std::invalid_argument("iqr: empty input");
    if (values.size() == 1) return 0.0;

    std::sort(values.begin(), values.end());
    size_t n = values.size();
    // Tukey exclusive split: lower half [0, n/2), upper half [(n+1)/2, n).
    double q1 = sorted_median(values.data(), n / 2);
    double q3 = sorted_median(values.data() + (n + 1) / 2, n - (n + 1) / 2);
    return q3 - q1;
}

MannWhitneyResult mann_whitney_u(std::vector<double> a, std::vector<double> b) {
    if (a.empty() || b.empty()) throw std::invalid_argument("mann_whitney_u: empty group");

    double n1 = static_cast<double>(a.size());
    double n2 = static_cast<double>(b.size());
    double n = n1 + n2;

    RankResult ranked = rank_groups(a, b);
    double u1 = ranked.r1 - 0.5 * n1 * (n1 + 1.0);
    double u2 = n1 * n2 - u1;
    double mean_u = 0.5 * n1 * n2;

    // Tie-corrected standard deviation for normal approximation.
    double tie_term = (n > 1.0) ? (ranked.tie_cube_sum / (n * (n - 1.0))) : 0.0;
    double variance = (n1 * n2 / 12.0) * ((n + 1.0) - tie_term);

    if (variance <= 0.0) {
        return {u1, u2, 0.0, 1.0};
    }

    double z = (u1 - mean_u) / std::sqrt(variance);
    double p = std::min(1.0, std::max(0.0, std::erfc(std::abs(z) / std::sqrt(2.0))));
    return {u1, u2, z, p};
}

double vargha_delaney_a12(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.empty() || b.empty()) throw std::invalid_argument("vargha_delaney_a12: empty group");

    double n1 = static_cast<double>(a.size());
    double n2 = static_cast<double>(b.size());
    RankResult ranked = rank_groups(a, b);
    double a12 = (ranked.r1 / n1 - 0.5 * (n1 + 1.0)) / n2;
    return std::min(1.0, std::max(0.0, a12));
}

BootstrapCI bootstrap_median_ci(std::vector<double> values,
                                int iterations,
                                double alpha,
                                uint64_t seed) {
    if (values.empty()) throw std::invalid_argument("bootstrap_median_ci: empty input");
    if (iterations <= 0) throw std::invalid_argument("iterations must be > 0");
    if (alpha <= 0.0 || alpha >= 1.0) throw std::invalid_argument("alpha must be in (0, 1)");

    double est = median(values);
    size_t n = values.size();
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);

    std::vector<double> sample(n);
    std::vector<double> medians;
    medians.reserve(static_cast<size_t>(iterations));

    for (int i = 0; i < iterations; ++i) {
        for (size_t j = 0; j < n; ++j) sample[j] = values[pick(rng)];
        std::sort(sample.begin(), sample.end());
        medians.push_back(sorted_median(sample.data(), n));
    }

    std::sort(medians.begin(), medians.end());
    size_t lo = static_cast<size_t>(std::floor((alpha * 0.5) * static_cast<double>(medians.size() - 1)));
    size_t hi = static_cast<size_t>(std::ceil((1.0 - alpha * 0.5) * static_cast<double>(medians.size() - 1)));
    return {medians[lo], medians[hi], est};
}

}  // namespace fract::stats
