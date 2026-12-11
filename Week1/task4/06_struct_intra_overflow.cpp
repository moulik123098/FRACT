#include <cstring>
#include <iostream>

struct User {
    char name[8];
    int is_admin;
};

int main() {
    User* u = new User{};
    u->is_admin = 0;

    // Overflow `name` (8 bytes) by 4 bytes into adjacent member `is_admin`.
    const char payload[12] = {'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 1, 0, 0, 0};
    std::memcpy(u->name, payload, sizeof(payload));

    std::cout << "is_admin = " << u->is_admin << " (ASan did not abort!)\n";
    delete u;
    return 0;
}
