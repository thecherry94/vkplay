// Pipelines made side by side (base/pipeline_batch.h): all are there once somebody has waited, one that
// cannot be made is told of, and who leaves early leaves nothing behind.
#include "base/bloom.h"
#include "base/compute.h"
#include "base/gbuffer.h"
#include "base/pipeline_batch.h"
#include "base/tonemap.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

void pipelines(Gpu& gpu)
{
    PipelineBatch batch(gpu);
    CHECK(gpu.pipelines == &batch);
    Bloom bloom;
    Tonemap tonemap;        // one that draws, whose description is gone when its turn comes
    CHECK(bloom_create(gpu, bloom) && tonemap_create(gpu, VK_FORMAT_R8G8B8A8_SRGB, tonemap));
    CHECK(batch.finish());
    CHECK(gpu.pipelines == nullptr && bloom.down && bloom.up && tonemap.pipeline);
    bloom_destroy(gpu, bloom);
    tonemap_destroy(gpu, tonemap);
    // Without one, at once.
    CHECK(bloom_create(gpu, bloom) && bloom.down && bloom.up);

    std::optional<PipelineBatch> again(std::in_place, gpu);
    VkPipeline none = VK_NULL_HANDLE, good = VK_NULL_HANDLE;
    CHECK(compute_pipeline_create(gpu, "no-such-shader.spv", "cs_main", bloom.layout, none));
    CHECK(compute_pipeline_create(gpu, "bloom.spv", "cs_bloom_up", bloom.layout, good));
    CHECK(!again->finish() && !none && good);
    vkDestroyPipeline(gpu.device, good, nullptr);
    // A variant that cannot be made is no failure: there is a plain one to take instead.
    again.emplace(gpu);
    CHECK(compute_pipeline_create(gpu, "no-such-shader.spv", "cs_main", bloom.layout, none, 7));
    CHECK(again->finish() && !none);

    // Whoever gives up early may destroy what the pipelines are made from right after the batch.
    again.emplace(gpu);
    VkPipeline late[20] = {};
    for (VkPipeline& p : late) CHECK(compute_pipeline_create(gpu, "bloom.spv", "cs_bloom_down", bloom.layout, p));
    again.reset();
    CHECK(gpu.pipelines == nullptr);
    for (VkPipeline p : late) {
        CHECK(p != VK_NULL_HANDLE);
        vkDestroyPipeline(gpu.device, p, nullptr);
    }
    bloom_destroy(gpu, bloom);
}

void order_and_failures(Gpu& gpu)
{
    PipelineBatch batch(gpu);
    std::atomic<int> begun = 0, done = 0;
    std::atomic<bool> go = false;
    const auto block = [&] {
        ++begun;
        while (!go) std::this_thread::yield();
        ++done;
        return true;
    };
    for (int i = 0; i < 16; ++i) batch.add(block, false);       // as many as there may be threads
    while (begun < static_cast<int>(std::min(16u, std::max(2u, std::thread::hardware_concurrency())))) std::this_thread::yield();
    int first = 0;
    batch.add([&] { throw std::runtime_error("on purpose"); return true; }, false);
    batch.add([&] { first = done == 0 ? 0 : 1; return true; }, true);
    go = true;
    int asked = 0;
    batch.add([&] { std::this_thread::sleep_for(std::chrono::milliseconds(350)); return true; }, false);
    CHECK(!batch.finish([&](size_t left) { asked += left > 0; }));      // one of them has failed
    CHECK(done == 16 && first == 1 && asked >= 2);
}

}   // namespace

int main(int argc, char** argv)
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) return 1;
    pipelines(gpu);
    order_and_failures(gpu);
    gpu_destroy(gpu);
    if (validation_error_count() > 0) ++g_failures;
    std::printf(g_failures == 0 ? "pipelines side by side: all good\n" : "%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
