#include "target.hpp"

// Prevent compiler from collapsing sequential checks into memcmp
// so each conditional check remains a distinct instrumented branch.
static volatile int g_prevent_merge = 0;

#define SEQ_CHECK(IDX)                                                       \
    do {                                                                     \
        if (num_conditions <= (IDX)) {                                       \
            if (depth_out) *depth_out = (IDX);                               \
            return true;                                                     \
        }                                                                    \
        if (size <= static_cast<size_t>(IDX) ||                              \
            data[(IDX)] != expected[(IDX)]) {                                \
            if (depth_out) *depth_out = (IDX);                               \
            return false;                                                    \
        }                                                                    \
        g_prevent_merge = (IDX) + 1;                                         \
    } while (false)

bool check_sequential_target(const uint8_t* data, size_t size,
                             const uint8_t* expected, int num_conditions,
                             int* depth_out) {
    if (num_conditions <= 0) {
        if (depth_out) *depth_out = 0;
        return false;
    }

    SEQ_CHECK(0);
    SEQ_CHECK(1);
    SEQ_CHECK(2);
    SEQ_CHECK(3);
    SEQ_CHECK(4);
    SEQ_CHECK(5);
    SEQ_CHECK(6);
    SEQ_CHECK(7);
    SEQ_CHECK(8);
    SEQ_CHECK(9);
    SEQ_CHECK(10);
    SEQ_CHECK(11);
    SEQ_CHECK(12);
    SEQ_CHECK(13);
    SEQ_CHECK(14);
    SEQ_CHECK(15);

    if (depth_out) *depth_out = 16;
    return true;
}
