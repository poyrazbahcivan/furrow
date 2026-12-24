// Tiny test harness: CHECK(cond), CHECK_NEAR(a,b,tol); main() from RUN_TESTS.
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace check {
inline int failures = 0;
inline int checks = 0;
struct Case { const char* name; std::function<void()> fn; };
inline std::vector<Case>& cases() { static std::vector<Case> c; return c; }
struct Reg { Reg(const char* n, std::function<void()> f) { cases().push_back({n, f}); } };
}  // namespace check

#define TEST(name) static void name(); static check::Reg reg_##name(#name, name); static void name()
#define CHECK(c) do { ++check::checks; if (!(c)) { ++check::failures; std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_NEAR(a, b, tol) do { ++check::checks; const double va_ = (a), vb_ = (b); if (!(std::fabs(va_ - vb_) <= (tol))) { ++check::failures; std::printf("  FAIL %s:%d: %s = %.6g, expected %.6g +/- %.3g\n", __FILE__, __LINE__, #a, va_, vb_, double(tol)); } } while (0)
#define RUN_TESTS() int main() { for (auto& c : check::cases()) { int f0 = check::failures; c.fn(); std::printf("%s %s\n", check::failures == f0 ? "ok  " : "FAIL", c.name); } std::printf("%d checks, %d failures\n", check::checks, check::failures); return check::failures ? 1 : 0; }
