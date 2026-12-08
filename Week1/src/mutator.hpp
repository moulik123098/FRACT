#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace fract::week1 {

enum class MutationStrategy : uint8_t {
    FlipBit = 0,
    ReplaceByte = 1,
    InsertByte = 2,
    DeleteByte = 3,
};

struct MutationStats {
    uint64_t bit_flips = 0;
    uint64_t byte_replacements = 0;
    uint64_t byte_insertions = 0;
    uint64_t byte_deletions = 0;

    uint64_t total() const {
        return bit_flips + byte_replacements + byte_insertions + byte_deletions;
    }
};

/**
 * @brief Byte-level mutator implementing the four Week 1 mutation strategies:
 * bit flips, byte replacement, byte insertion, and byte deletion.
 */
class Mutator {
public:
    Mutator(uint64_t rng_seed, size_t min_len = 1, size_t max_len = 32);

    bool flip_bit(std::vector<uint8_t>& buf);
    bool replace_byte(std::vector<uint8_t>& buf);
    bool insert_byte(std::vector<uint8_t>& buf);
    bool delete_byte(std::vector<uint8_t>& buf);

    /**
     * @brief Applies one uniformly chosen applicable strategy to `buf`.
     */
    MutationStrategy mutate_one(std::vector<uint8_t>& buf);

    /**
     * @brief Applies `count` sequential mutations to `buf`.
     */
    void mutate_n(std::vector<uint8_t>& buf, uint32_t count);

    const MutationStats& stats() const { return stats_; }
    void reset_stats() { stats_ = MutationStats{}; }

    size_t min_len() const { return min_len_; }
    size_t max_len() const { return max_len_; }

private:
    size_t random_index(size_t upper_inclusive);
    uint8_t random_byte();

    std::mt19937_64 rng_;
    size_t min_len_;
    size_t max_len_;
    MutationStats stats_;
};

}  // namespace fract::week1
