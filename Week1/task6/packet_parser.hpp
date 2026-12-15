#pragma once

#include <cstddef>
#include <cstdint>

// Parses a binary packet: [ 'P', 'K', type (1B), declared_len (1B), payload... ]
// Compile with -DBUG_MODE=1 (stack), 2 (use-after-free), 3 (heap), or 0 (all).
void parse_packet(const uint8_t* data, size_t size);
