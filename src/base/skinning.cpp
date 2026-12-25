#include "base/skinning.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/unwatched.h"

#include <algorithm>

namespace {

constexpr VkDeviceSize kWayBytes = 3 * sizeof(float);
constexpr uint32_t kBreakOneList = 166;    // a mistake: the next frame's joints overwrite those of the last

void barrier(VkCommandBuffer cmd, VkPipelineStageFlags2 from, VkAccessFlags2 written, VkPipelineStageFlags2 to, VkAccessFlags2 access)
{
    const VkMemoryBarrier2 memory = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = from,
        .srcAccessMask = written,
        .dstStageMask = to,
        .dstAccessMask = access,
    };
    const VkDependencyInfo info = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &memory};
    vkCmdPipelineBarrier2(cmd, &info);
}

uint32_t rest_vertices(const Model& model) { return static_cast<uint32_t>(model.rest.size / (kRestWords * sizeof(uint32_t))); }

}   // namespace

bool skinning_create(Gpu& gpu, const MovingScene& scene, const Model& model, Skinning& out)
{
    if (model.skins.empty() && model.sway.jobs.empty()) return true;
    const uint32_t of_skins = rest_vertices(model);
    const VkBufferUsageFlags shader = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    for (const uint32_t way : model.sway.first_way) out.starts.push_back(way == kNoWay ? kNoWay : of_skins + way);          // the turn stands above
    out.starts.resize(out.starts.size() + scene.instances.size() - model.skins.size(), kNoWay);
    for (const SkinJob& job : model.skins) out.starts.push_back(job.first_rest);
    if (!buffer_create(gpu, (of_skins + model.sway.bent_vertices) * kWayBytes, shader | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out.ways) ||
        !buffer_create_with_data(gpu, shader, out.starts.data(), out.starts.size() * sizeof(uint32_t), out.first_way)) {
        return false;
    }
    if (model.skins.empty()) return true;
    for (GpuBuffer& joints : out.joints) {
        if (!buffer_create(gpu, 2 * scene.joints.size() * sizeof(JointMatrix), shader, true, joints)) return false;
    }
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(SkinPush)};
    const VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("skins: cannot create the pipeline layout");
        return false;
    }
    return compute_pipeline_create(gpu, "skin.spv", "cs_skin", out.layout, out.pipeline);
}

void skinning_destroy(Gpu& gpu, Skinning& skinning)
{
    buffer_destroy(gpu, skinning.ways);
    buffer_destroy(gpu, skinning.first_way);
    for (GpuBuffer& joints : skinning.joints) buffer_destroy(gpu, joints);
    if (skinning.pipeline) vkDestroyPipeline(gpu.device, skinning.pipeline, nullptr);
    if (skinning.layout) vkDestroyPipelineLayout(gpu.device, skinning.layout, nullptr);
    skinning = {};
}

// book-begin: record
bool skinning_record(Gpu& gpu, Skinning& skinning, VkCommandBuffer cmd, uint32_t slot, const MovingScene& scene, const Model& model, bool fresh,
                     uint32_t mistake, bool& changed)
{
    const bool woken = std::ranges::find(scene.bending, Bending::Wakes) != scene.bending.end();
    const std::vector<SkinJob> jobs = jobs_now(scene, model.skins, mistake);
    changed = !jobs.empty() && (!skinning.written || woken || skinning.bent != scene.bent);
    // One more round after the last movement: then all ways are 0.
    if (jobs.empty() || (!changed && skinning.resting)) return true;
    GpuBuffer& joints = skinning.joints[mistake == kBreakOneList ? 0 : slot];
    const VkDeviceSize bytes = scene.joints.size() * sizeof(JointMatrix);
    if (!buffer_write(gpu, joints, scene.joints.data(), bytes)) return false;
    if (woken && !buffer_write(gpu, joints, scene.joints_before.data(), bytes, bytes)) return false;

    // The vertices exist once. Whoever read them in the frame before must be
    // done: the rasterizer, rays, builds of structures. And what that frame has
    // written, or in the first one the upload, is read here as the old place.
    constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kVertex = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
                                    kBuild = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    constexpr VkAccessFlags2 kRead = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, kWrite = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    barrier(cmd, kCompute | kVertex | kBuild | VK_PIPELINE_STAGE_2_COPY_BIT, kWrite | VK_ACCESS_2_TRANSFER_WRITE_BIT, kCompute, kRead | kWrite);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, skinning.pipeline);
    SkinPush push = {
        .rest = buffer_address(gpu, model.rest),
        .joints = buffer_address(gpu, joints),
        .vertices = buffer_address(gpu, model.vertices),
        .ways = buffer_address(gpu, skinning.ways),
        .fresh = fresh || !skinning.written ? 1u : 0u,
        .mistake = mistake,
    };
    for (const SkinJob& job : jobs) {          // each writes vertices of its own: no waiting between them
        push.job = job;
        vkCmdPushConstants(cmd, skinning.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (job.count + kSkinGroup - 1) / kSkinGroup, 1, 1);
    }
    barrier(cmd, kCompute, kWrite, kCompute | kVertex | kBuild, kRead | VK_ACCESS_2_SHADER_READ_BIT);
    skinning.resting = !changed;
    skinning.bent = scene.bent;
    skinning.written = true;
    return true;
}
// book-end: record

VkDeviceAddress skinning_ways(Gpu& gpu, const Skinning& skinning, uint32_t number, uint32_t turns)
{
    if (number >= skinning.starts.size() || skinning.starts[number] == kNoWay) return 0;
    const uint32_t turn = skinning.starts[number] >> kTurnShift, first = skinning.starts[number] & ((1u << kTurnShift) - 1);
    return turn == 0 || (turn & turns) != 0 ? buffer_address(gpu, skinning.ways) + first * kWayBytes : 0;
}

VkDeviceAddress skinning_ways_of_wind(Gpu& gpu, const Skinning& skinning, const Model& model)
{
    return skinning.ways.buffer ? buffer_address(gpu, skinning.ways) + rest_vertices(model) * kWayBytes : 0;
}
