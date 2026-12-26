#include "../common/target_iface.hpp"

#include <cstdint>
#include <cstring>

void target(const uint8_t* data, size_t size) {
    if (size < 6) return;

    // 4-byte magic check: "FRAC"
    if (data[0] != 'F' || data[1] != 'R' || data[2] != 'A' || data[3] != 'C') {
        return;
    }

    uint16_t len = static_cast<uint16_t>(data[4]) |
                   (static_cast<uint16_t>(data[5]) << 8);
    if (len == 0 || size < static_cast<size_t>(6) + len) {
        return;
    }

    // Bug: fixed 16-byte stack buffer, unchecked `len`.
    char buf[16];
    std::memcpy(buf, data + 6, len);
    volatile char sink = buf[0];
    (void)sink;
}
