#include <cstdlib>
#include <iostream>

int main() {
    int* ptr = static_cast<int*>(std::malloc(sizeof(int)));
    *ptr = 42;
    std::cout << *ptr << "\n";

    int* volatile alias = ptr;  // Prevent optimizer from eliding malloc/free
    std::free(ptr);
    std::free(alias);           // Second free on already-freed pointer
    return 0;
}
