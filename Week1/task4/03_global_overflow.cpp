#include <iostream>

int g_arr[4] = {1, 2, 3, 4};

int main() {
    volatile int idx = 4;
    g_arr[idx] = 99;  // Out-of-bounds write past global array
    std::cout << g_arr[0] << "\n";
    return 0;
}
