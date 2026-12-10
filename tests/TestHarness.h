// Minimal dependency-free test harness (no gtest, so it builds anywhere).
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace testing {
struct Case {
    const char* name;
    void (*fn)();
};
inline std::vector<Case>& Registry() {
    static std::vector<Case> r;
    return r;
}
inline int& Failures() {
    static int f = 0;
    return f;
}
struct Registrar {
    Registrar(const char* n, void (*f)()) { Registry().push_back({n, f}); }
};
inline int RunAll() {
    int failedCases = 0;
    for (const Case& c : Registry()) {
        int before = Failures();
        c.fn();
        bool ok = Failures() == before;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", c.name);
        if (!ok) ++failedCases;
    }
    std::printf("%zu tests, %d failed\n", Registry().size(), failedCases);
    return failedCases == 0 ? 0 : 1;
}
}  // namespace testing

#define TEST(name)                                                  \
    static void name();                                             \
    static testing::Registrar registrar_##name(#name, &name);       \
    static void name()

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            std::printf("    %s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);     \
            ++testing::Failures();                                                       \
        }                                                                                \
    } while (0)

#define CHECK_EQ(a, b)                                                                   \
    do {                                                                                 \
        auto va_ = (a);                                                                  \
        auto vb_ = (b);                                                                  \
        if (!(va_ == vb_)) {                                                             \
            std::printf("    %s:%d: CHECK_EQ failed: %s == %s (%lld vs %lld)\n", __FILE__, __LINE__, \
                        #a, #b, (long long)va_, (long long)vb_);                         \
            ++testing::Failures();                                                       \
        }                                                                                \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                            \
    do {                                                                                 \
        double va_ = (a), vb_ = (b);                                                     \
        if (!(std::fabs(va_ - vb_) <= (tol))) {                                          \
            std::printf("    %s:%d: CHECK_NEAR failed: %s ~ %s (%g vs %g, tol %g)\n",    \
                        __FILE__, __LINE__, #a, #b, va_, vb_, double(tol));              \
            ++testing::Failures();                                                       \
        }                                                                                \
    } while (0)

#define CHECK_THROWS(expr)                                                               \
    do {                                                                                 \
        bool threw_ = false;                                                             \
        try { (void)(expr); } catch (...) { threw_ = true; }                             \
        if (!threw_) {                                                                   \
            std::printf("    %s:%d: expected exception: %s\n", __FILE__, __LINE__, #expr); \
            ++testing::Failures();                                                       \
        }                                                                                \
    } while (0)
