#include <iostream>

int main() {
    int* buf = new int[4]{1, 2, 3, 4};
    volatile int idx = 4;
    buf[idx] = 99;  // Out-of-bounds write past heap buffer
    std::cout << buf[0] << "\n";
    delete[] buf;
    return 0;
}
