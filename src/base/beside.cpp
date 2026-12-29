#include "base/beside.h"

#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <string>
#include <utility>

namespace {

void destroy(Gpu& gpu, Beside::Job& job)
{
    if (job.fence) vkDestroyFence(gpu.device, job.fence, nullptr);
    if (job.pool) vkDestroyCommandPool(gpu.device, job.pool, nullptr);
    job = {};
}

bool create(Gpu& gpu, Beside::Job& job)
{
    const VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = gpu.beside_family};
    const VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (vkCreateCommandPool(gpu.device, &pool, nullptr, &job.pool) != VK_SUCCESS || vkCreateFence(gpu.device, &fence, nullptr, &job.fence) != VK_SUCCESS) return false;
    const VkCommandBufferAllocateInfo buffer = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = job.pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    return vkAllocateCommandBuffers(gpu.device, &buffer, &job.cmd) == VK_SUCCESS;
}

}   // namespace

bool beside_send(Gpu& gpu, Beside& beside, std::function<void(VkCommandBuffer)> record, std::function<void()> done)
{
    if (!gpu.beside) {
        beside.jobs.push_back({.done = std::move(done), .record = std::move(record)});
        return true;
    }
    Beside::Job job;
    if (!beside.idle.empty()) {
        job = std::move(beside.idle.back());
        beside.idle.pop_back();
        vkResetCommandPool(gpu.device, job.pool, 0);
        vkResetFences(gpu.device, 1, &job.fence);
    } else if (!create(gpu, job)) {
        log_error("no command buffer for work beside the picture");
        destroy(gpu, job);
        return false;
    }
    const VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    const uint32_t errors = validation_error_count();
    VkResult result = vkBeginCommandBuffer(job.cmd, &begin);
    if (result == VK_SUCCESS) {
        record(job.cmd);
        result = vkEndCommandBuffer(job.cmd);
    }
    // Commands known to be wrong can hang the card, as in gpu_run_commands.
    const bool refused = validation_error_count() != errors;
    if (result == VK_SUCCESS && !refused) {
        const VkCommandBufferSubmitInfo cmd = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = job.cmd};
        const VkSubmitInfo2 submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .commandBufferInfoCount = 1, .pCommandBufferInfos = &cmd};
        result = vkQueueSubmit2(gpu.beside, 1, &submit, job.fence);
    }
    if (result != VK_SUCCESS || refused) {
        log_error("work beside the picture was not sent ({})", refused ? "validation found errors in it" : "VkResult " + std::to_string(static_cast<int>(result)));
        destroy(gpu, job);
        return false;
    }
    job.done = std::move(done);
    beside.jobs.push_back(std::move(job));
    return true;
}

void beside_poll(Gpu& gpu, Beside& beside, VkCommandBuffer cmd, uint64_t frame)
{
    const auto finished = [&](const Beside::Job& job) {
        if (job.fence) return vkGetFenceStatus(gpu.device, job.fence) == VK_SUCCESS;
        return !job.record && frame >= job.frame + kFramesInFlight;         // then that frame has been waited for
    };
    bool any = std::exchange(beside.owes, false);
    while (!beside.jobs.empty() && finished(beside.jobs.front())) {
        Beside::Job job = std::move(beside.jobs.front());
        beside.jobs.pop_front();
        const std::function<void()> done = std::exchange(job.done, {});
        if (job.fence) beside.idle.push_back(std::move(job));
        if (done) done();                   // may send something itself
        any = true;
    }
    if (!gpu.beside) {
        const auto next = std::ranges::find_if(beside.jobs, [](const Beside::Job& job) { return static_cast<bool>(job.record); });
        if (next != beside.jobs.end()) {
            std::exchange(next->record, {})(cmd);
            next->frame = frame;
            any = true;
        }
    }
    // The fence says that it is written. That this queue's shaders and builds see it takes a barrier of this queue.
    if (any) memory_barrier(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

bool beside_finish(Gpu& gpu, Beside& beside)
{
    while (!beside.jobs.empty()) {
        Beside::Job job = std::move(beside.jobs.front());
        beside.jobs.pop_front();
        if (job.fence) {
            if (vkWaitForFences(gpu.device, 1, &job.fence, VK_TRUE, 10'000'000'000) != VK_SUCCESS) {
                log_error("work beside the picture does not end");
                beside.jobs.push_front(std::move(job));
                return false;
            }
        } else if (job.record) {
            if (!gpu_run_commands(gpu, job.record)) return false;
        } else {
            vkDeviceWaitIdle(gpu.device);                       // it went with a frame that is still being drawn
        }
        const std::function<void()> done = std::exchange(job.done, {});
        if (job.fence) beside.idle.push_back(std::move(job));
        if (done) done();
        beside.owes = true;
    }
    return true;
}

void beside_destroy(Gpu& gpu, Beside& beside)
{
    if (gpu.beside && !beside.jobs.empty()) vkQueueWaitIdle(gpu.beside);
    for (Beside::Job& job : beside.jobs) destroy(gpu, job);
    for (Beside::Job& job : beside.idle) destroy(gpu, job);
    beside = {};
}
