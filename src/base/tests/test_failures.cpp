// What the program does when Vulkan calls fail that nearly never do. The
// failures are made up: a function that says so, or no memory.
#include "base/fast_paths.h"
#include "base/gpu.h"
#include "base/headless.h"
#include "base/model_data.h"

#include <cstdio>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

// A GPU that is gone says so when it is waited for. A run must not count its
// frames as drawn then, not even the last ones.
void a_lost_gpu_is_noticed(Gpu& gpu)
{
    uint32_t recorded = 0;
    const auto nothing = [&](VkCommandBuffer, uint32_t, uint64_t) { ++recorded; };
    CHECK(headless_run(gpu, 4, nothing) && recorded == 4);

    const PFN_vkWaitForFences wait = vkWaitForFences;
    vkWaitForFences = [](VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t) -> VkResult { return VK_ERROR_DEVICE_LOST; };
    recorded = 0;
    CHECK(!headless_run(gpu, 4, nothing));
    CHECK(recorded == 0);
    vkWaitForFences = wait;

    static PFN_vkDeviceWaitIdle idle;
    idle = vkDeviceWaitIdle;
    vkDeviceWaitIdle = [](VkDevice device) -> VkResult {
        idle(device);   // the commands must be finished before the test goes on
        return VK_ERROR_DEVICE_LOST;
    };
    CHECK(!headless_run(gpu, 4, nothing));
    vkDeviceWaitIdle = idle;
}

// The copy of the triangles only makes things faster: no memory for it is no
// reason to fail.
void faster_paths_are_optional(Gpu& gpu)
{
    ModelData data;
    CHECK(model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "path_scene.gltf", data));
    CompactTriangles compact;
    CHECK(compact_triangles(data, compact));
    FastTriangles triangles;
    gpu.out_of_memory = true;
    fast_triangles_create(gpu, compact, triangles);
    CHECK(triangles.triangles.buffer == VK_NULL_HANDLE && triangles.first.buffer == VK_NULL_HANDLE);
    gpu.out_of_memory = false;
    fast_triangles_create(gpu, compact, triangles);
    CHECK(triangles.triangles.buffer != VK_NULL_HANDLE && triangles.first.buffer != VK_NULL_HANDLE);
    fast_triangles_destroy(gpu, triangles);
}

}   // namespace

int main(int argc, char** argv)
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) return 1;
    a_lost_gpu_is_noticed(gpu);
    faster_paths_are_optional(gpu);
    gpu_destroy(gpu);
    const bool ok = g_failures == 0 && validation_error_count() == 0;
    if (ok) std::printf("every failure is handled\n");
    return ok ? 0 : 1;
}
