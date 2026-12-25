#include "base/world_rays.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>

namespace {

// Must match Push in shaders/world_rays.slang.
struct Push {
    VkDeviceAddress rays, hits, soft;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef
    uint32_t count, mistake, first_mover, unused;
};
static_assert(sizeof(Push) == 72);

constexpr VkBufferUsageFlags kUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

// Memory that the processor reads quickly; that of buffer_create is made for writing.
bool readable_buffer_create(Gpu& gpu, VkDeviceSize size, GpuBuffer& out)
{
    const VkBufferCreateInfo buffer_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = kUsage};
    const VmaAllocationCreateInfo alloc_info = {.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    VmaAllocationInfo info = {};
    if (vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &out.buffer, &out.allocation, &info) != VK_SUCCESS) return false;
    out.mapped = info.pMappedData;
    out.size = size;
    return true;
}

}   // namespace

bool world_rays_create(Gpu& gpu, VkDescriptorSetLayout textures, std::span<const MaterialData> materials, WorldRays& out)
{
    const VkDescriptorSetLayoutBinding world = {
        .binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 1,
        .pBindings = &world,
    };
    std::vector<uint32_t> soft(materials.size() / 32 + 1);
    for (size_t i = 0; i < materials.size(); ++i) soft[i / 32] |= uint32_t{materials[i].soft} << (i % 32);
    bool ok = vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) == VK_SUCCESS &&
              pass_layout_create(gpu, textures, out.set_layout, sizeof(Push), out.layout) &&
              buffer_create_with_data(gpu, kUsage, soft.data(), soft.size() * sizeof(uint32_t), out.soft);
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        ok = ok && buffer_create(gpu, kMostWorldRays * sizeof(WorldRay), kUsage, true, out.rays[i]) &&
             readable_buffer_create(gpu, kMostWorldRays * sizeof(WorldHit), out.hits[i]);
    }
    if (!ok) log_error("cannot prepare rays for questions about the scene");
    return ok && compute_pipeline_create(gpu, "world_rays.spv", "cs_world_rays", out.layout, out.pipeline);
}

void world_rays_destroy(Gpu& gpu, WorldRays& rays)
{
    if (rays.pipeline) vkDestroyPipeline(gpu.device, rays.pipeline, nullptr);
    if (rays.layout) vkDestroyPipelineLayout(gpu.device, rays.layout, nullptr);
    if (rays.set_layout) vkDestroyDescriptorSetLayout(gpu.device, rays.set_layout, nullptr);
    buffer_destroy(gpu, rays.soft);
    for (GpuBuffer& buffer : rays.rays) buffer_destroy(gpu, buffer);
    for (GpuBuffer& buffer : rays.hits) buffer_destroy(gpu, buffer);
    rays = {};
}

// book-begin: answers
std::span<const WorldHit> world_rays_answers(Gpu& gpu, WorldRays& rays, uint32_t slot)
{
    if (rays.asked[slot] == 0) return {};
    vmaInvalidateAllocation(gpu.allocator, rays.hits[slot].allocation, 0, VK_WHOLE_SIZE);
    return {static_cast<const WorldHit*>(rays.hits[slot].mapped), rays.asked[slot]};
}
// book-end: answers

// book-begin: ask-the-card
void world_rays_trace(Gpu& gpu, WorldRays& rays, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene,
                      std::span<const WorldRay> asked, uint32_t first_mover, uint32_t mistake)
{
    rays.asked[slot] = 0;
    if (asked.empty()) return;
    asked = asked.first(std::min<size_t>(asked.size(), kMostWorldRays));
    if (!buffer_write(gpu, rays.rays[slot], asked.data(), asked.size_bytes())) return;
    rays.asked[slot] = static_cast<uint32_t>(asked.size());

    const uint32_t timer = gpu_timer_begin(timers, cmd, "world rays");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, rays.pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, rays.layout, 0, 1, &scene.textures, 0, nullptr);
    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, .accelerationStructureCount = 1, .pAccelerationStructures = &scene.tlas};
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &world,
        .dstBinding = 0,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, rays.layout, 1, 1, &write);
    const Push push = {buffer_address(gpu, rays.rays[slot]), buffer_address(gpu, rays.hits[slot]), buffer_address(gpu, rays.soft),
                       scene.vertices, scene.indices, scene.instances, scene.materials, rays.asked[slot], mistake, first_mover, 0};
    vkCmdPushConstants(cmd, rays.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (push.count + 63) / 64, 1, 1);
    // Nobody on the card waits for this; the processor does, by the frame's fence.
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: ask-the-card
