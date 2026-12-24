// Minimal test runner: TEST(name) { CHECK(...); CHECK_EQ(a, b); }
#pragma once
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace kt {
struct Case { const char* name; void (*fn)(); };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
inline int& failures() { static int f = 0; return f; }
struct Reg { Reg(const char* n, void (*f)()) { cases().push_back({n, f}); } };
template <class A, class B>
void checkEq(const A& a, const B& b, const char* ea, const char* eb, const char* file, int line) {
    if (!(a == b)) {
        std::ostringstream os;
        os << file << ":" << line << ": CHECK_EQ(" << ea << ", " << eb << ") got [" << a << "] vs [" << b << "]";
        std::cerr << os.str() << "\n";
        ++failures();
    }
}
}  // namespace kt

#define TEST(name) \
    static void test_##name(); \
    static kt::Reg reg_##name(#name, test_##name); \
    static void test_##name()
#define CHECK(c) \
    do { if (!(c)) { std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK(" #c ") failed\n"; ++kt::failures(); } } while (0)
#define CHECK_EQ(a, b) kt::checkEq((a), (b), #a, #b, __FILE__, __LINE__)
