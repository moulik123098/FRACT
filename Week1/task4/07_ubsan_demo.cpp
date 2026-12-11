#include <climits>
#include <iostream>

int main() {
    volatile int max_val = INT_MAX;
    int overflowed = max_val + 1;  // Signed integer overflow (UB)

    volatile int shift = 35;
    int bad_shift = 1 << shift;    // Shift >= width of int (UB)

    std::cout << "overflowed=" << overflowed << " bad_shift=" << bad_shift << "\n";
    return 0;
}
