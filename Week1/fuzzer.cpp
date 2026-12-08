#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// Target function: checks whether `input` starts with `target_seq`.
bool check_target(const std::vector<uint8_t>& input,
                  const std::vector<uint8_t>& target_seq) {
    if (target_seq.empty() || input.size() < target_seq.size()) {
        return false;
    }
    for (size_t i = 0; i < target_seq.size(); ++i) {
        if (input[i] != target_seq[i]) {
            return false;
        }
    }
    return true;
}

// 1. Flip a random bit in a random byte.
void flip_bit(std::vector<uint8_t>& buf, std::mt19937_64& rng) {
    if (buf.empty()) return;
    size_t idx = rng() % buf.size();
    uint8_t bit = static_cast<uint8_t>(rng() & 7u);
    buf[idx] ^= static_cast<uint8_t>(1u << bit);
}

// 2. Replace a random byte with a random value.
void replace_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng) {
    if (buf.empty()) return;
    size_t idx = rng() % buf.size();
    buf[idx] = static_cast<uint8_t>(rng() & 0xffu);
}

// 3. Insert a random byte at a random position.
void insert_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng, size_t max_len) {
    if (buf.size() >= max_len) return;
    size_t pos = rng() % (buf.size() + 1);
    uint8_t val = static_cast<uint8_t>(rng() & 0xffu);
    buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(pos), val);
}

// 4. Delete a random byte while keeping at least `min_len` bytes.
void delete_byte(std::vector<uint8_t>& buf, std::mt19937_64& rng, size_t min_len) {
    if (buf.size() <= min_len) return;
    size_t pos = rng() % buf.size();
    buf.erase(buf.begin() + static_cast<std::ptrdiff_t>(pos));
}

void mutate(std::vector<uint8_t>& buf, std::mt19937_64& rng,
            size_t min_len, size_t max_len) {
    switch (rng() % 4) {
        case 0: flip_bit(buf, rng); break;
        case 1: replace_byte(buf, rng); break;
        case 2: insert_byte(buf, rng, max_len); break;
        case 3: delete_byte(buf, rng, min_len); break;
    }
}

struct TrialResult {
    bool found = false;
    double elapsed_ms = 0.0;
    uint64_t iterations = 0;
};

TrialResult run_trial(const std::vector<uint8_t>& target_seq,
                      double timeout_sec, uint64_t seed) {
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    const size_t min_len = 1;
    const size_t max_len = std::max<size_t>(16, target_seq.size() * 2);

    std::mt19937_64 rng(seed);
    std::vector<uint8_t> current = {'s', 'e', 'e', 'd'};

    uint64_t iters = 0;
    while (true) {
        ++iters;
        if (check_target(current, target_seq)) {
            double ms = std::chrono::duration<double, std::milli>(clock::now() - start).count();
            return {true, ms, iters};
        }
        if ((iters & 0x3FFFu) == 0) {
            double sec = std::chrono::duration<double>(clock::now() - start).count();
            if (sec >= timeout_sec) {
                return {false, sec * 1000.0, iters};
            }
        }
        mutate(current, rng, min_len, max_len);
    }
}

void run_trials_for_seq(const std::string& seq_str, int trials, double timeout_sec) {
    std::vector<uint8_t> target(seq_str.begin(), seq_str.end());
    std::cout << "Target \"" << seq_str << "\" (length " << target.size() << "):\n";

    int successes = 0;
    double total_ms = 0.0;
    std::random_device rd;

    for (int t = 1; t <= trials; ++t) {
        uint64_t seed = (static_cast<uint64_t>(rd()) << 32) ^ rd() ^ (t * 0x9e3779b97f4a7c15ULL);
        TrialResult r = run_trial(target, timeout_sec, seed);
        std::cout << "  Trial " << t << ": "
                  << (r.found ? "FOUND  " : "TIMEOUT")
                  << " | " << std::fixed << std::setprecision(3) << std::setw(8) << r.elapsed_ms << " ms"
                  << " | " << r.iterations << " iters\n";
        if (r.found) {
            ++successes;
            total_ms += r.elapsed_ms;
        }
    }

    if (successes > 0) {
        std::cout << "  -> Success: " << successes << "/" << trials
                  << ", Mean time: " << std::fixed << std::setprecision(3)
                  << (total_ms / successes) << " ms\n\n";
    } else {
        std::cout << "  -> Success: 0/" << trials << " (all timed out at "
                  << timeout_sec << " s)\n\n";
    }
}

int main(int argc, char* argv[]) {
    int trials = 5;
    double timeout_sec = 3.0;

    // Optional CLI usage: ./fuzzer <target_seq> [trials] [timeout_sec]
    if (argc >= 2) {
        std::string seq = argv[1];
        if (argc >= 3) trials = std::stoi(argv[2]);
        if (argc >= 4) timeout_sec = std::stod(argv[3]);
        run_trials_for_seq(seq, trials, timeout_sec);
        return 0;
    }

    // Default experiment: test increasing sequence lengths.
    std::vector<std::string> sequences = {"F", "FR", "FRA", "FRAC"};
    for (const auto& seq : sequences) {
        run_trials_for_seq(seq, trials, timeout_sec);
    }
    return 0;
}
