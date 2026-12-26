#include "../common/target_iface.hpp"

#include <cstdint>
#include <cstring>

static uint8_t compute_checksum(const uint8_t* payload, size_t len) {
    uint8_t sum = 0x5A;
    for (size_t i = 0; i < len; ++i) {
        sum ^= static_cast<uint8_t>(payload[i] + static_cast<uint8_t>(i));
    }
    return sum;
}

void target(const uint8_t* data, size_t size) {
    if (size < 2) return;

    uint8_t len = data[0];
    uint8_t expected_sum = data[1];
    if (len == 0 || size < static_cast<size_t>(2) + len) {
        return;
    }

    const uint8_t* payload = data + 2;
    if (compute_checksum(payload, len) != expected_sum) {
        return;
    }

    // Bug: fixed 12-byte heap allocation, unchecked `len`.
    char* buf = new char[12];
    std::memcpy(buf, payload, len);
    volatile char sink = buf[0];
    (void)sink;
    delete[] buf;
}
