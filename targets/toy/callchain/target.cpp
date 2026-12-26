#include "../common/target_iface.hpp"

#include <cstdint>
#include <cstring>

__attribute__((noinline)) static void trigger_bug(const uint8_t* data, size_t size) {
    uint8_t* record = new uint8_t[8];
    size_t n = size < 8 ? size : 8;
    std::memcpy(record, data, n);

    if (size >= 8 && data[3] == 0x7f) {
        // Bug: use-after-free when data[3] == 0x7f.
        delete[] record;
        volatile uint8_t bad = record[0];
        (void)bad;
        return;
    }

    volatile uint8_t ok = record[0];
    (void)ok;
    delete[] record;
}

__attribute__((noinline)) static void stage_process(const uint8_t* data, size_t size) {
    if (size >= 4 && data[2] == 'N') {
        trigger_bug(data, size);
    }
}

__attribute__((noinline)) static void stage_dispatch(const uint8_t* data, size_t size) {
    if (size >= 3 && data[1] == 'H') {
        stage_process(data, size);
    }
}

__attribute__((noinline)) static void stage_validate(const uint8_t* data, size_t size) {
    if (size >= 2 && data[0] == 'C') {
        stage_dispatch(data, size);
    }
}

__attribute__((noinline)) static void stage_parse(const uint8_t* data, size_t size) {
    if (size >= 1) {
        stage_validate(data, size);
    }
}

void target(const uint8_t* data, size_t size) {
    stage_parse(data, size);
}
