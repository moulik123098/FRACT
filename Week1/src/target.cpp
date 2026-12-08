#include "target.hpp"

#include <cctype>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace fract::week1 {

namespace {

int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

}  // namespace

bool check_prefix(const uint8_t* input, size_t input_len,
                  const std::vector<uint8_t>& expected_prefix) {
    if (expected_prefix.empty() || input == nullptr) {
        return false;
    }
    if (input_len < expected_prefix.size()) {
        return false;
    }
    for (size_t i = 0; i < expected_prefix.size(); ++i) {
        if (input[i] != expected_prefix[i]) {
            return false;
        }
    }
    return true;
}

bool check_prefix(const std::vector<uint8_t>& input,
                  const std::vector<uint8_t>& expected_prefix) {
    return check_prefix(input.data(), input.size(), expected_prefix);
}

std::vector<uint8_t> parse_sequence_spec(const std::string& spec, bool is_hex) {
    std::string body = spec;
    if (!is_hex && spec.rfind("hex:", 0) == 0) {
        is_hex = true;
        body = spec.substr(4);
    }

    if (!is_hex) {
        return std::vector<uint8_t>(body.begin(), body.end());
    }

    std::string cleaned;
    cleaned.reserve(body.size());
    for (size_t i = 0; i < body.size(); ++i) {
        char c = body[i];
        if (std::isspace(static_cast<unsigned char>(c)) || c == ':') {
            continue;
        }
        if (c == '0' && i + 1 < body.size() && (body[i + 1] == 'x' || body[i + 1] == 'X')) {
            ++i;
            continue;
        }
        cleaned.push_back(c);
    }

    if (cleaned.size() % 2 != 0) {
        throw std::invalid_argument("Hex sequence must have an even number of nibbles");
    }

    std::vector<uint8_t> out;
    out.reserve(cleaned.size() / 2);
    for (size_t i = 0; i < cleaned.size(); i += 2) {
        int hi = hex_val(cleaned[i]);
        int lo = hex_val(cleaned[i + 1]);
        if (hi < 0 || lo < 0) {
            throw std::invalid_argument("Invalid hex character in sequence");
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return out;
}

std::string format_hex(const std::vector<uint8_t>& data) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < data.size(); ++i) {
        if (i > 0) oss << ' ';
        oss << std::setw(2) << static_cast<unsigned>(data[i]);
    }
    return oss.str();
}

std::string format_escaped(const std::vector<uint8_t>& data) {
    std::ostringstream oss;
    oss << '"';
    for (uint8_t b : data) {
        if (b == '\\') {
            oss << "\\\\";
        } else if (b == '"') {
            oss << "\\\"";
        } else if (b >= 0x20 && b <= 0x7e) {
            oss << static_cast<char>(b);
        } else {
            oss << "\\x" << std::hex << std::setw(2) << std::setfill('0')
                << static_cast<unsigned>(b) << std::dec;
        }
    }
    oss << '"';
    return oss.str();
}

}  // namespace fract::week1
