// Unit tests for the benchmark's statistics.
#include "base/benchmark.h"

#include <cmath>
#include <cstdio>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool same(double a, double b)
{
    return std::fabs(a - b) < 1e-12;
}

int main()
{
    Summary s = summarize({3.0, 1.0, 2.0});   // unsorted on purpose
    CHECK(s.count == 3 && same(s.median, 2.0) && same(s.min, 1.0) && same(s.max, 3.0));
    CHECK(same(s.p95, 3.0));

    s = summarize({4.0, 1.0, 3.0, 2.0});
    CHECK(same(s.median, 2.5));

    std::vector<double> hundred;
    for (int i = 100; i >= 1; --i) hundred.push_back(i);
    s = summarize(hundred);
    CHECK(same(s.p95, 95.0) && same(s.median, 50.5));

    s = summarize({7.0});
    CHECK(s.count == 1 && same(s.median, 7.0) && same(s.p95, 7.0));

    s = summarize({});
    CHECK(s.count == 0 && same(s.median, 0.0) && same(s.p95, 0.0));

    if (g_failures == 0) std::printf("all benchmark tests passed\n");
    return g_failures;
}
