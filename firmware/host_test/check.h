#pragma once

#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) {                                                                       \
            fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond, __FILE__, __LINE__);         \
            g_failures++;                                                                    \
        }                                                                                    \
    } while (0)

static inline int check_result(const char *suite)
{
    if (g_failures != 0) {
        fprintf(stderr, "%d host test check(s) failed\n", g_failures);
        return 1;
    }
    printf("All host %s tests passed\n", suite);
    return 0;
}
