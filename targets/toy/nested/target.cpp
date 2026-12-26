#include "../common/target_iface.hpp"

#include <cstdint>
#include <cstring>

static volatile int g_branch_sink = 0;

void target(const uint8_t* data, size_t size) {
    if (size < 7) return;

    // 6 sequential conditional checks before reaching the vulnerable copy.
    if (data[0] != 'F') return;
    g_branch_sink = 1;
    if (data[1] != 'U') return;
    g_branch_sink = 2;
    if (data[2] != 'Z') return;
    g_branch_sink = 3;
    if (data[3] != 'Z') return;
    g_branch_sink = 4;
    if (data[4] != '!') return;
    g_branch_sink = 5;
    if (data[5] != 0x42) return;
    g_branch_sink = 6;

    // Bug: fixed 8-byte stack buffer, unchecked copy of remaining payload.
    char buf[8];
    std::memcpy(buf, data + 6, size - 6);
    volatile char sink = buf[0];
    (void)sink;
}
