#pragma once
// Minimal test helper: CHECK records a failure and keeps going; main returns the failure count.
#include <cstdio>

inline int g_failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); g_failures++; } } while (0)

#define TEST_RESULT() (g_failures == 0 ? (std::puts("ok"), 0) : (std::fprintf(stderr, "%d check(s) failed\n", g_failures), 1))
