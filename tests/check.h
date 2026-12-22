// check.h - The smallest useful test helper: print each failure, count them.
#ifndef CHECK_H
#define CHECK_H
#include <math.h>
#include <stdio.h>

static int g_checks = 0, g_failures = 0;

#define CHECK(condition) do { \
    g_checks++; \
    if (!(condition)) { \
        g_failures++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    } \
} while (0)

#define CHECK_NEAR(a, b, tolerance) CHECK(fabs((double)(a) - (double)(b)) <= (tolerance))

// Use as the last line of main().
#define CHECK_REPORT() (printf("%d checks, %d failures\n", g_checks, g_failures), g_failures != 0)
#endif
