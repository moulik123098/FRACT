#pragma once

#include <cstddef>
#include <cstdint>

// Checks `num_conditions` sequential byte conditions (up to 16) against `expected`.
// Writes the deepest condition reached (0..num_conditions) into `depth_out` if non-null.
bool check_sequential_target(const uint8_t* data, size_t size,
                             const uint8_t* expected, int num_conditions,
                             int* depth_out = nullptr);
