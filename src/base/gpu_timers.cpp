#include "base/gpu_timers.h"

#include "base/log.h"

bool gpu_timers_create(Gpu& gpu, GpuTimers& out)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu.physical, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu.physical, &count, families.data());
    const uint32_t bits = families[gpu.queue_family].timestampValidBits;
    if (bits == 0) {
        log_error("{} cannot measure time on its graphics queue", gpu.name);
        return false;
    }
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(gpu.physical, &properties);

    out.device = gpu.device;
    out.valid_mask = bits >= 64 ? ~0ull : (1ull << bits) - 1;
    out.ms_per_tick = static_cast<double>(properties.limits.timestampPeriod) * 1e-6;   // the period is in nanoseconds
    for (VkQueryPool& pool : out.pools) {
        const VkQueryPoolCreateInfo info = {
            .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .queryType = VK_QUERY_TYPE_TIMESTAMP,
            .queryCount = GpuTimers::kMaxPasses * 2,
        };
        if (vkCreateQueryPool(gpu.device, &info, nullptr, &pool) != VK_SUCCESS) {
            log_error("cannot create a timestamp query pool");
            return false;
        }
    }
    return true;
}

void gpu_timers_destroy(Gpu& gpu, GpuTimers& timers)
{
    for (VkQueryPool pool : timers.pools) {
        if (pool) vkDestroyQueryPool(gpu.device, pool, nullptr);
    }
    timers = {};
}

// book-begin: collect
bool gpu_timers_collect(GpuTimers& timers, uint32_t slot)
{
    std::vector<std::string>& names = timers.names[slot];
    if (names.empty()) return false;

    uint64_t ticks[GpuTimers::kMaxPasses * 2] = {};
    const uint32_t count = static_cast<uint32_t>(names.size()) * 2;
    const VkResult result = vkGetQueryPoolResults(timers.device, timers.pools[slot], 0, count, sizeof(ticks), ticks,
                                                  sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
    timers.results.clear();
    if (result == VK_SUCCESS) {
        for (size_t i = 0; i < names.size(); ++i) {
            // Masked after subtracting, so a counter that wrapped around in
            // between still gives the right difference.
            const uint64_t elapsed = (ticks[i * 2 + 1] - ticks[i * 2]) & timers.valid_mask;
            timers.results.push_back({names[i], static_cast<double>(elapsed) * timers.ms_per_tick});
        }
    }
    names.clear();
    return result == VK_SUCCESS;
}
// book-end: collect

bool gpu_timers_begin_frame(GpuTimers& timers, VkCommandBuffer cmd, uint32_t slot)
{
    const bool collected = gpu_timers_collect(timers, slot);
    timers.slot = slot;
    vkCmdResetQueryPool(cmd, timers.pools[slot], 0, GpuTimers::kMaxPasses * 2);
    return collected;
}

// book-begin: timestamps
uint32_t gpu_timer_begin(GpuTimers* timers, VkCommandBuffer cmd, const char* name)
{
    if (!timers) return GpuTimers::kMaxPasses;
    if (timers->names[timers->slot].size() >= GpuTimers::kMaxPasses) {
        if (timers->left_out.empty()) {
            timers->left_out = name;
            log_warn("not timed: '{}' and what follows it. There is room for {} passes per frame", name, GpuTimers::kMaxPasses);
        }
        return GpuTimers::kMaxPasses;
    }
    std::vector<std::string>& names = timers->names[timers->slot];
    const uint32_t pass = static_cast<uint32_t>(names.size());
    names.push_back(name);
    // Written once everything before it has finished ...
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timers->pools[timers->slot], pass * 2);
    return pass;
}

void gpu_timer_end(GpuTimers* timers, VkCommandBuffer cmd, uint32_t pass)
{
    if (!timers || pass >= GpuTimers::kMaxPasses) return;
    // ... so the difference is the time this pass alone took.
    vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timers->pools[timers->slot], pass * 2 + 1);
}
// book-end: timestamps
