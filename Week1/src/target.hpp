#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fract::week1 {

/**
 * @brief Checks whether `input` begins with `expected_prefix`.
 *
 * Returns false if `expected_prefix` is empty (so an empty target sequence
 * does not trivially match every input unless explicitly checked).
 */
bool check_prefix(const uint8_t* input, size_t input_len,
                  const std::vector<uint8_t>& expected_prefix);

bool check_prefix(const std::vector<uint8_t>& input,
                  const std::vector<uint8_t>& expected_prefix);

/**
 * @brief Parses a sequence specification into bytes.
 *
 * If `is_hex` is true, or `spec` starts with "hex:", parses hexadecimal pairs
 * (ignoring spaces and optional "0x" prefixes). Otherwise treats `spec` as raw
 * UTF-8/ASCII bytes.
 */
std::vector<uint8_t> parse_sequence_spec(const std::string& spec, bool is_hex = false);

/**
 * @brief Formats a byte buffer as lowercase hex (e.g., "41 42 43").
 */
std::string format_hex(const std::vector<uint8_t>& data);

/**
 * @brief Formats a byte buffer with printable ASCII and \xHH escapes.
 */
std::string format_escaped(const std::vector<uint8_t>& data);

}  // namespace fract::week1
