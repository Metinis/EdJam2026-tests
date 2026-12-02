// Small header-only test harness.
//
//   TEST(name) { CHECK(cond); CHECK_EQ_INT(a, b); CHECK_NEAR(a, b, tol); }
//   int main(void) { RUN(name); RUN_XFAIL(name, "reason"); return TEST_SUMMARY(); }
//
// RUN_XFAIL is for a known defect. Its failure doesn't fail the suite, but if it starts
// passing it is reported as XPASS and fails the suite, so the defect list gets updated.
#pragma once
#include "types.h"
#include <inttypes.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

// Floats this close count as equal, because float maths leaves tiny rounding errors.
#define FLOAT_TOL 1e-6

#define LEN(a) (sizeof(a) / sizeof *(a))

#define TEST(name) static void name(void)

static int s_failedChecks;
static int s_passed;
static int s_failed;
static int s_xfailed;
static int s_xpassed;

static inline void checkTrue(bool ok, const char* text, const char* file, int line) {
    if (!ok) {
        s_failedChecks++;
        printf("    %s:%d: CHECK(%s) failed\n", file, line, text);
    }
}

static inline void checkEqInt(i64 a, i64 b, const char* aText, const char* bText, const char* file,
                              int line) {
    if (a != b) {
        s_failedChecks++;
        printf("    %s:%d: %s == %s failed (%" PRId64 " vs %" PRId64 ")\n", file, line, aText,
               bText, a, b);
    }
}

static inline void checkNear(f64 a, f64 b, f64 tol, const char* aText, const char* bText,
                             const char* file, int line) {
    if (fabs(a - b) > tol) {
        s_failedChecks++;
        printf("    %s:%d: %s ~= %s failed (%g vs %g)\n", file, line, aText, bText, a, b);
    }
}

static inline void runTest(void (*test)(void), const char* name, bool knownDefect,
                           const char* reason) {
    s_failedChecks = 0;
    test();
    bool failed = s_failedChecks > 0;

    if (!knownDefect) {
        if (failed) {
            s_failed++;
            printf("FAIL  %s\n", name);
        } else {
            s_passed++;
            printf("PASS  %s\n", name);
        }
        return;
    }

    if (failed) {
        s_xfailed++;
        printf("XFAIL %s  (known: %s)\n", name, reason);
    } else {
        s_xpassed++;
        printf("XPASS %s  (expected failure now passes; update docs)\n", name);
    }
}

// Exit code 1 if any test failed or a known defect now passes.
static inline int testSummary(void) {
    printf("-- %d passed, %d failed, %d xfail, %d xpass\n", s_passed, s_failed, s_xfailed,
           s_xpassed);
    return (s_failed > 0 || s_xpassed > 0) ? 1 : 0;
}

// The macros only add the source text, file and line. Each check records a failure and
// carries on, so a test reports every failing check.
#define CHECK(cond)           checkTrue((cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ_INT(a, b)    checkEqInt((i64)(a), (i64)(b), #a, #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, tol) checkNear((f64)(a), (f64)(b), (tol), #a, #b, __FILE__, __LINE__)

#define RUN(name)               runTest(name, #name, false, NULL)
#define RUN_XFAIL(name, reason) runTest(name, #name, true, reason)
#define TEST_SUMMARY()          testSummary()
