// Work spread over threads: every piece is done once, a mistake gets out, and no more memory is taken than there is.
#include "base/share_work.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what) { if (!ok) ++g_failures, std::printf("FAIL %s\n", what); }

}   // namespace

int main()
{
    std::vector<std::atomic<int>> done(1000);
    share_work(1000, 8, [&](uint32_t i) { ++done[i]; });
    expect(std::ranges::all_of(done, [](const auto& n) { return n == 1; }), "each piece once");
    bool thrown = false;
    try { share_work(100, 4, [](uint32_t i) { if (i == 7) throw std::runtime_error("seven"); }); } catch (const std::runtime_error&) { thrown = true; }
    expect(thrown, "what a thread throws arrives here");

    // Ten units of memory for twelve threads that want three each, and now and then one that wants twenty.
    MemoryForWork memory(10);
    std::atomic<int> taken = 0, most = 0, large = 0;
    share_work(600, 12, [&](uint32_t i) {
        const int wants = i % 50 == 49 ? 20 : 3;
        const MemoryForWork::Share share(memory, static_cast<uint64_t>(wants));
        const int now = taken += wants;
        if (wants == 20) { if (now == 20) ++large; } else { int was = most; while (now > was && !most.compare_exchange_weak(was, now)) {} }
        std::this_thread::sleep_for(std::chrono::microseconds(50));
        taken -= wants;
    });
    expect(most <= 10, "never more than there is");
    expect(most >= 6, "several at the same time");
    expect(large == 12, "what wants more than all of it is alone");
    std::printf("%d failures, at most %d of 10 taken\n", g_failures, most.load());
    return g_failures ? 1 : 0;
}
