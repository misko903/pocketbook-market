#include "test.h"

TEST(sanity) { CHECK_EQ(1 + 1, 2); }

int main() {
    for (auto& c : kt::cases()) {
        int before = kt::failures();
        c.fn();
        std::cout << (kt::failures() == before ? "ok   " : "FAIL ") << c.name << "\n";
    }
    std::cout << kt::cases().size() << " tests, " << kt::failures() << " failures\n";
    return kt::failures() == 0 ? 0 : 1;
}
