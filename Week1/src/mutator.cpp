#include "mutator.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace fract::week1 {

Mutator::Mutator(uint64_t rng_seed, size_t min_len, size_t max_len)
    : rng_(rng_seed), min_len_(min_len), max_len_(std::max(min_len, max_len)) {
    if (max_len_ == 0) {
        throw std::invalid_argument("Mutator max_len must be >= 1");
    }
}

size_t Mutator::random_index(size_t upper_inclusive) {
    std::uniform_int_distribution<size_t> dist(0, upper_inclusive);
    return dist(rng_);
}

uint8_t Mutator::random_byte() {
    return static_cast<uint8_t>(rng_() & 0xffu);
}

bool Mutator::flip_bit(std::vector<uint8_t>& buf) {
    if (buf.empty()) {
        return false;
    }
    const size_t byte_idx = random_index(buf.size() - 1);
    const uint8_t bit_idx = static_cast<uint8_t>(rng_() & 0x7u);
    buf[byte_idx] ^= static_cast<uint8_t>(1u << bit_idx);
    ++stats_.bit_flips;
    return true;
}

bool Mutator::replace_byte(std::vector<uint8_t>& buf) {
    if (buf.empty()) {
        return false;
    }
    const size_t byte_idx = random_index(buf.size() - 1);
    buf[byte_idx] = random_byte();
    ++stats_.byte_replacements;
    return true;
}

bool Mutator::insert_byte(std::vector<uint8_t>& buf) {
    if (buf.size() >= max_len_) {
        return false;
    }
    const size_t pos = random_index(buf.size());
    buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(pos), random_byte());
    ++stats_.byte_insertions;
    return true;
}

bool Mutator::delete_byte(std::vector<uint8_t>& buf) {
    if (buf.size() <= min_len_ || buf.empty()) {
        return false;
    }
    const size_t pos = random_index(buf.size() - 1);
    buf.erase(buf.begin() + static_cast<std::ptrdiff_t>(pos));
    ++stats_.byte_deletions;
    return true;
}

MutationStrategy Mutator::mutate_one(std::vector<uint8_t>& buf) {
    std::array<MutationStrategy, 4> candidates{};
    size_t count = 0;

    if (!buf.empty()) {
        candidates[count++] = MutationStrategy::FlipBit;
        candidates[count++] = MutationStrategy::ReplaceByte;
    }
    if (buf.size() < max_len_) {
        candidates[count++] = MutationStrategy::InsertByte;
    }
    if (buf.size() > min_len_ && !buf.empty()) {
        candidates[count++] = MutationStrategy::DeleteByte;
    }

    // Should not happen when max_len_ >= 1, but handle defensively.
    if (count == 0) {
        return MutationStrategy::ReplaceByte;
    }

    const MutationStrategy chosen = candidates[random_index(count - 1)];
    switch (chosen) {
        case MutationStrategy::FlipBit:
            flip_bit(buf);
            break;
        case MutationStrategy::ReplaceByte:
            replace_byte(buf);
            break;
        case MutationStrategy::InsertByte:
            insert_byte(buf);
            break;
        case MutationStrategy::DeleteByte:
            delete_byte(buf);
            break;
    }
    return chosen;
}

void Mutator::mutate_n(std::vector<uint8_t>& buf, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        mutate_one(buf);
    }
}

}  // namespace fract::week1
