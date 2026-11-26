// Minimal header-only unit-test harness (no external dependencies).
//
//   TEST(name) { CHECK(cond); CHECK_EQ_INT(a, b); CHECK_NEAR(a, b, eps); }
//   int main(void) { RUN(name); RUN_XFAIL(name, "reason"); return TEST_SUMMARY(); }
//
// RUN_XFAIL marks a test that documents a known defect / open specification
// question: a failure is reported as XFAIL and does not fail the suite, while an
// unexpected pass (XPASS) does, so the defect list stays honest.
#pragma once
#include <math.h>
#include <stdio.h>

static int t_failed_checks;     // failed checks in the current test
static int t_pass, t_fail, t_xfail, t_xpass;

#define TEST(name) static void name(void)

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            t_failed_checks++;                                                       \
            printf("    %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);      \
        }                                                                            \
    } while (0)

#define CHECK_EQ_INT(a, b)                                                           \
    do {                                                                             \
        long long _a = (long long)(a), _b = (long long)(b);                          \
        if (_a != _b) {                                                              \
            t_failed_checks++;                                                       \
            printf("    %s:%d: %s == %s failed (%lld vs %lld)\n", __FILE__, __LINE__, \
                   #a, #b, _a, _b);                                                  \
        }                                                                            \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                        \
    do {                                                                             \
        double _a = (double)(a), _b = (double)(b);                                   \
        if (fabs(_a - _b) > (eps)) {                                                 \
            t_failed_checks++;                                                       \
            printf("    %s:%d: %s ~= %s failed (%g vs %g)\n", __FILE__, __LINE__,    \
                   #a, #b, _a, _b);                                                  \
        }                                                                            \
    } while (0)

#define RUN(name)                                                                    \
    do {                                                                             \
        t_failed_checks = 0;                                                         \
        name();                                                                      \
        if (t_failed_checks) {                                                       \
            t_fail++;                                                                \
            printf("FAIL  %s\n", #name);                                             \
        } else {                                                                     \
            t_pass++;                                                                \
            printf("PASS  %s\n", #name);                                             \
        }                                                                            \
    } while (0)

#define RUN_XFAIL(name, reason)                                                      \
    do {                                                                             \
        t_failed_checks = 0;                                                         \
        name();                                                                      \
        if (t_failed_checks) {                                                       \
            t_xfail++;                                                               \
            printf("XFAIL %s  (known: %s)\n", #name, reason);                        \
        } else {                                                                     \
            t_xpass++;                                                               \
            printf("XPASS %s  (expected failure now passes; update docs)\n", #name); \
        }                                                                            \
    } while (0)

#define TEST_SUMMARY()                                                               \
    (printf("-- %d passed, %d failed, %d xfail, %d xpass\n", t_pass, t_fail,         \
            t_xfail, t_xpass),                                                       \
     (t_fail || t_xpass) ? 1 : 0)
