// What all tests of the rules share: one line for each thing that is wrong, and how many there were.
#pragma once

#include <cstdio>

inline int g_wrong = 0;

#define CHECK(cond, ...)                                                                                            \
    do {                                                                                                            \
        if (!(cond)) {                                                                                              \
            ++g_wrong;                                                                                              \
            std::printf("FAIL %s:%d  %s   ", __FILE__, __LINE__, #cond), std::printf(__VA_ARGS__), std::printf("\n"); \
        }                                                                                                           \
    } while (0)

inline int all_checked(const char* what)
{
    std::printf(g_wrong ? "%s: %d wrong\n" : "%s: all right\n", what, g_wrong);
    return g_wrong ? 1 : 0;
}
