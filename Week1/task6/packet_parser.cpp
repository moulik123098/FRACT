#include "packet_parser.hpp"

#include <cstring>

#ifndef BUG_MODE
#define BUG_MODE 0
#endif

static void handle_type_1(const uint8_t* payload, size_t actual_len) {
    char stack_buf[16];
#if BUG_MODE == 0 || BUG_MODE == 1
    // Bug 1 (Stack buffer overflow): triggers when payload starts with "ST"
    // and exceeds the 16-byte stack buffer without bounds checking.
    if (actual_len >= 4 && payload[0] == 'S' && payload[1] == 'T') {
        std::memcpy(stack_buf, payload, actual_len);
    } else
#endif
    {
        size_t n = actual_len < sizeof(stack_buf) ? actual_len : sizeof(stack_buf);
        std::memcpy(stack_buf, payload, n);
    }
    volatile char sink = stack_buf[0];
    (void)sink;
}

static void handle_type_2(const uint8_t* payload, size_t actual_len) {
    if (actual_len == 0) return;
    uint8_t* msg = new uint8_t[actual_len];
    std::memcpy(msg, payload, actual_len);

#if BUG_MODE == 0 || BUG_MODE == 2
    // Bug 2 (Use-after-free): prematurely frees `msg` on "FRE" prefix,
    // then reads from `msg` below.
    if (actual_len >= 3 && payload[0] == 'F' && payload[1] == 'R' &&
        payload[2] == 'E') {
        delete[] msg;
        volatile uint8_t uaf_read = msg[0];
        (void)uaf_read;
        return;
    }
#endif

    volatile uint8_t sink = msg[0];
    (void)sink;
    delete[] msg;
}

static void handle_type_3(const uint8_t* payload, size_t actual_len) {
    uint8_t* heap_buf = new uint8_t[16];
#if BUG_MODE == 0 || BUG_MODE == 3
    // Bug 3 (Heap buffer overflow): triggers when payload starts with "HP"
    // and actual_len > 16.
    if (actual_len >= 4 && payload[0] == 'H' && payload[1] == 'P') {
        std::memcpy(heap_buf, payload, actual_len);
    } else
#endif
    {
        size_t n = actual_len < 16 ? actual_len : 16;
        std::memcpy(heap_buf, payload, n);
    }
    volatile uint8_t sink = heap_buf[0];
    (void)sink;
    delete[] heap_buf;
}

void parse_packet(const uint8_t* data, size_t size) {
    if (size < 4) return;
    if (data[0] != 'P' || data[1] != 'K') return;

    uint8_t pkt_type = data[2];
    uint8_t declared_len = data[3];
    const uint8_t* payload = data + 4;
    size_t actual_len = size - 4;

    if (actual_len < declared_len) return;

    switch (pkt_type) {
        case 0x01:
            handle_type_1(payload, actual_len);
            break;
        case 0x02:
            handle_type_2(payload, actual_len);
            break;
        case 0x03:
            handle_type_3(payload, actual_len);
            break;
        default:
            break;
    }
}
