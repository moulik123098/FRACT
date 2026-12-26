#pragma once

#include <cstdint>
#include <vector>

namespace fract::stats {

/**
 * @brief Computes the sample median. Throws std::invalid_argument if empty.
 */
double median(std::vector<double> values);

/**
 * @brief Computes the interquartile range (Q3 - Q1) using Tukey's exclusive
 * median split (lower half [0, n/2), upper half [(n+1)/2, n)).
 * Returns 0.0 for single-element inputs; throws if empty.
 */
double iqr(std::vector<double> values);

struct MannWhitneyResult {
    double u1 = 0.0;
    double u2 = 0.0;
    double z = 0.0;
    double p_value = 1.0;  // two-sided
};

/**
 * @brief Two-sided Mann-Whitney U test with tie correction and normal
 * approximation. Handles identical-value inputs cleanly (p_value = 1.0).
 */
MannWhitneyResult mann_whitney_u(std::vector<double> a, std::vector<double> b);

/**
 * @brief Vargha-Delaney A12 effect size: P(A > B) + 0.5 * P(A == B).
 * Satisfies A12(A, B) = 1.0 - A12(B, A).
 */
double vargha_delaney_a12(const std::vector<double>& a,
                          const std::vector<double>& b);

struct BootstrapCI {
    double low = 0.0;
    double high = 0.0;
    double estimate = 0.0;
};

/**
 * @brief Percentile bootstrap confidence interval for the median.
 */
BootstrapCI bootstrap_median_ci(std::vector<double> values,
                                int iterations = 10000,
                                double alpha = 0.05,
                                uint64_t seed = 1);

}  // namespace fract::stats
