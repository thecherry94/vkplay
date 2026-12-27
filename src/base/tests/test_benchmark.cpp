// Unit tests for the benchmark: its statistics, what it writes down about a
// run, and passes that there is no room for. No GPU.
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
    CHECK(s.max_at == 0);
    CHECK(summarize({2.0, 5.0, 1.0, 5.0}).max_at == 1);   // the first of two that are equally slow
    CHECK(same(s.p95, 3.0));

    s = summarize({4.0, 1.0, 3.0, 2.0});
    CHECK(same(s.median, 2.5));

    std::vector<double> hundred;
    for (int i = 100; i >= 1; --i) hundred.push_back(i);
    s = summarize(hundred);
    CHECK(same(s.p95, 95.0) && same(s.p99, 99.0) && same(s.median, 50.5));

    s = summarize({7.0});
    CHECK(s.count == 1 && same(s.median, 7.0) && same(s.p95, 7.0) && same(s.p99, 7.0));

    s = summarize({});
    CHECK(s.count == 0 && same(s.median, 0.0) && same(s.p95, 0.0) && same(s.p99, 0.0));

    CHECK(benchmark_settings({}) == "");
    Options run;
    run.path = "orbit:1,3";
    run.settings = {{"fog", 0.5f, 0}, {"night", 1, 0}};
    CHECK(benchmark_settings(run) == "path=orbit:1,3 fog=0.5 night=1");
    run.path = "";
    run.flight = "C:/somewhere/flights/lane.txt";
    run.environment = "skies/noon.hdr";
    run.settings.push_back({"fog", 0, 40});
    CHECK(benchmark_settings(run) == "flight=lane.txt environment=noon.hdr fog=0.5 night=1 fog=0@40");   // names only: folders differ between machines

    // A pass too many is left out, whatever is on; and somebody hears of it.
    GpuTimers timers;
    timers.names[0].assign(GpuTimers::kMaxPasses, "pass");
    CHECK(gpu_timer_begin(&timers, VK_NULL_HANDLE, "one more") == GpuTimers::kMaxPasses && timers.names[0].size() == GpuTimers::kMaxPasses);
    CHECK(timers.left_out == "one more");
    CHECK(gpu_timer_begin(&timers, VK_NULL_HANDLE, "another") == GpuTimers::kMaxPasses && timers.left_out == "one more");   // once is enough

    if (g_failures == 0) std::printf("all benchmark tests passed\n");
    return g_failures;
}
