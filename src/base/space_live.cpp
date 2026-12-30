#include "base/space_live.h"

#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

bool space_light_differs(const SpaceBodies& before, const SpaceBodies& now)
{
    if (before.all.size() != now.all.size() || before.sun != now.sun || glm::dot(before.to_sun, now.to_sun) < std::cos(glm::radians(1.0f))) return true;
    if (glm::length(before.scattered - now.scattered) > 0.06f * std::max(glm::length(before.scattered), glm::length(now.scattered))) return true;
    for (size_t i = 0; i < now.all.size(); ++i) {
        const SkyBody &a = before.all[i], &b = now.all[i];
        if (std::max(a.half, b.half) < 0.004f) continue;               // half a degree wide: too little light to matter
        const float wide = std::asin(std::min(b.half, 1.0f)), apart = std::atan2(glm::length(glm::cross(a.to, b.to)), glm::dot(a.to, b.to));
        if (a.ground != b.ground || a.seed != b.seed || apart > std::max(glm::radians(2.0f), 0.1f * wide)) return true;
        const float grown = std::asin(std::min(a.half, 1.0f)) / wide;
        if (grown < 0.95f || grown > 1.05f) return true;
    }
    return false;
}

bool space_live_step(Gpu& gpu, SpaceLive& live, VkCommandBuffer cmd, const SpaceSky& sky, const SpaceBodies& bodies, VkDeviceAddress eyes, float pixel, bool patient)
{
    ++live.frames;
    if (live.behind.empty()) live.behind = space_behind(sky);
    if (!live.making.valid() && (live.shown < 0 || space_light_differs(live.made_for, bodies))) {
        live.making_for = bodies;
        live.making = std::async(std::launch::async, [bodies, behind = live.behind]() mutable -> std::optional<EnvironmentData> {
            EnvironmentData data;
            return space_light_of(bodies, std::move(behind), data) ? std::optional(std::move(data)) : std::nullopt;
        });
    }
    if (!live.making.valid()) return false;
    const bool first = live.shown < 0;
    if (first || patient) live.making.wait();
    // The room that will be written was read by the frames before the last change: those have long been drawn by then.
    else if (live.making.wait_for(std::chrono::seconds(0)) != std::future_status::ready || live.frames - live.last <= kFramesInFlight) return false;
    if (patient && !first && live.frames - live.last <= kFramesInFlight) return false;
    std::optional<EnvironmentData> data = live.making.get();
    if (!data) return false;
    glm::vec2 address;
    std::memcpy(&address, &eyes, sizeof(address));
    data->rows.push_back(address);          // where environment_seen looks for whatever eyes see
    data->params.w = -pixel;

    const int next = first ? 0 : 1 - live.shown;
    const VkDeviceSize texels = data->texels.size() * sizeof(glm::vec4), columns = data->columns.size() * sizeof(glm::vec2), rows = data->rows.size() * sizeof(glm::vec2), all = texels + columns + rows;
    Environment& room = live.rooms[next];
    GpuBuffer& staging = live.staging[next];
    if (!room.buffer.buffer && (!buffer_create(gpu, all, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, room.buffer) ||
                                !buffer_create(gpu, all, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging))) {
        log_warn("no memory for the light of space, it stays as it was");
        return false;
    }
    if (!buffer_write(gpu, staging, data->texels.data(), texels) || !buffer_write(gpu, staging, data->columns.data(), columns, texels) || !buffer_write(gpu, staging, data->rows.data(), rows, texels + columns)) return false;
    room.columns_offset = texels, room.rows_offset = texels + columns, room.size = data->size, room.params = data->params;
    constexpr VkPipelineStageFlags2 readers = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    memory_barrier(cmd, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    const VkBufferCopy whole = {.size = all};
    vkCmdCopyBuffer(cmd, staging.buffer, room.buffer.buffer, 1, &whole);
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    live.shown = next, live.last = live.frames, live.made_for = live.making_for;
    return true;
}

void space_live_destroy(Gpu& gpu, SpaceLive& live)
{
    if (live.making.valid()) live.making.wait();
    for (Environment& room : live.rooms) environment_destroy(gpu, room);
    for (GpuBuffer& b : live.staging) buffer_destroy(gpu, b);
    live = {};
}
