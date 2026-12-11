#include <iostream>

int main() {
    int arr[4] = {1, 2, 3, 4};
    volatile int idx = 4;
    arr[idx] = 99;  // Out-of-bounds write past stack array
    std::cout << arr[0] << "\n";
    return 0;
}
