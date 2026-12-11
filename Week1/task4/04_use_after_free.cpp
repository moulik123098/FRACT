#include <iostream>

int main() {
    int* ptr = new int(42);
    delete ptr;
    std::cout << *ptr << "\n";  // Read after memory was freed
    return 0;
}
