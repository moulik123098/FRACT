#include "stats.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

#define EXPECT_TRUE(cond)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAIL: " << #cond << " at " << __FILE__ << ":"        \
                      << __LINE__ << "\n";                                     \
            std::exit(1);                                                      \
        }                                                                      \
    } while (false)

#define EXPECT_NEAR(a, b, eps)                                                 \
    do {                                                                       \
        double _va = (a);                                                      \
        double _vb = (b);                                                      \
        if (std::isnan(_va) || std::abs(_va - _vb) > (eps)) {                  \
            std::cerr << "FAIL: " << #a << " (" << _va << ") != " << #b        \
                      << " (" << _vb << ") at " << __FILE__ << ":" << __LINE__ \
                      << "\n";                                                 \
            std::exit(1);                                                      \
        }                                                                      \
    } while (false)

namespace {

using namespace fract::stats;

void test_median_and_iqr() {
    EXPECT_NEAR(median({42.0}), 42.0, 1e-12);
    EXPECT_NEAR(median({9.0, 1.0, 5.0}), 5.0, 1e-12);
    EXPECT_NEAR(median({10.0, 2.0, 4.0, 8.0}), 6.0, 1e-12);

    // Hand-computed Tukey IQR:
    // [1, 2, 3, 4] -> lower [1,2] Q1=1.5, upper [3,4] Q3=3.5, IQR=2.0
    EXPECT_NEAR(iqr({4.0, 1.0, 3.0, 2.0}), 2.0, 1e-12);
    // [1, 2, 3, 4, 10] -> lower [1,2] Q1=1.5, upper [4,10] Q3=7.0, IQR=5.5
    EXPECT_NEAR(iqr({10.0, 1.0, 3.0, 2.0, 4.0}), 5.5, 1e-12);
    EXPECT_NEAR(iqr({7.0}), 0.0, 1e-12);
}

void test_mann_whitney_u() {
    // Worked textbook example:
    // A = [1, 2, 3, 4, 5], B = [6, 7, 8, 9, 10]
    // R1 = 15, U1 = 0, U2 = 25, z = -2.61116, p ~ 0.00902
    auto res = mann_whitney_u({1, 2, 3, 4, 5}, {6, 7, 8, 9, 10});
    EXPECT_NEAR(res.u1, 0.0, 1e-12);
    EXPECT_NEAR(res.u2, 25.0, 1e-12);
    EXPECT_NEAR(res.z, -2.6111648393, 1e-6);
    EXPECT_NEAR(res.p_value, 0.0090234, 1e-4);

    // Ties case: A = [1, 2, 2, 4], B = [2, 3, 4, 5]
    auto ties = mann_whitney_u({1, 2, 2, 4}, {2, 3, 4, 5});
    EXPECT_TRUE(!std::isnan(ties.p_value));
    EXPECT_NEAR(ties.u1 + ties.u2, 16.0, 1e-12);
    EXPECT_TRUE(ties.p_value > 0.05);

    // Identical samples (all equal -> sigma == 0) must not produce NaN.
    auto same_const = mann_whitney_u({5, 5, 5, 5}, {5, 5, 5, 5});
    EXPECT_TRUE(!std::isnan(same_const.p_value));
    EXPECT_NEAR(same_const.z, 0.0, 1e-12);
    EXPECT_NEAR(same_const.p_value, 1.0, 1e-12);

    // Identical non-constant samples
    auto same_spread = mann_whitney_u({1, 3, 5, 7}, {1, 3, 5, 7});
    EXPECT_NEAR(same_spread.u1, same_spread.u2, 1e-12);
    EXPECT_NEAR(same_spread.p_value, 1.0, 1e-12);
}

void test_vargha_delaney_a12() {
    EXPECT_NEAR(vargha_delaney_a12({10, 11, 12}, {1, 2, 3}), 1.0, 1e-12);
    EXPECT_NEAR(vargha_delaney_a12({1, 2, 3}, {10, 11, 12}), 0.0, 1e-12);
    EXPECT_NEAR(vargha_delaney_a12({1, 2, 3}, {1, 2, 3}), 0.5, 1e-12);

    // Ties case + symmetry check: A12(A, B) + A12(B, A) == 1.0
    std::vector<double> a = {1, 2, 2, 5};
    std::vector<double> b = {2, 3, 4};
    double ab = vargha_delaney_a12(a, b);
    double ba = vargha_delaney_a12(b, a);
    EXPECT_NEAR(ab + ba, 1.0, 1e-12);
    // Manual pairwise count:
    // (1 vs 2,3,4)=0; (2 vs 2,3,4)=0.5; (2 vs 2,3,4)=0.5; (5 vs 2,3,4)=3 => 4 / 12
    EXPECT_NEAR(ab, 4.0 / 12.0, 1e-12);
}

void test_bootstrap_median_ci() {
    std::vector<double> noisy = {1, 2, 5, 8, 12, 20, 45, 80, 120};
    auto ci1 = bootstrap_median_ci(noisy, 2000, 0.05, 42);
    auto ci2 = bootstrap_median_ci(noisy, 2000, 0.05, 42);
    EXPECT_NEAR(ci1.low, ci2.low, 1e-12);
    EXPECT_NEAR(ci1.high, ci2.high, 1e-12);
    EXPECT_NEAR(ci1.estimate, median(noisy), 1e-12);
    EXPECT_TRUE(ci1.low <= ci1.estimate && ci1.estimate <= ci1.high);

    std::vector<double> constant = {7, 7, 7, 7, 7, 7};
    auto ci_const = bootstrap_median_ci(constant, 1000, 0.05, 42);
    EXPECT_NEAR(ci_const.low, 7.0, 1e-12);
    EXPECT_NEAR(ci_const.high, 7.0, 1e-12);
    EXPECT_TRUE((ci1.high - ci1.low) > (ci_const.high - ci_const.low));
}

}  // namespace

int main() {
    test_median_and_iqr();
    test_mann_whitney_u();
    test_vargha_delaney_a12();
    test_bootstrap_median_ci();
    std::cout << "All fract_stats tests passed.\n";
    return 0;
}
