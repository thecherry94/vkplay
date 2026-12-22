#include "base/auto_exposure.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

static_assert(sizeof(ExposurePush) == 56 && sizeof(ExposureMemory) == 4 * (128 * 9 + 2));

ExposureSettings exposure_settings_checked(ExposureSettings s)
{
    const auto within = [](float x, float least, float most, float otherwise) { return std::isfinite(x) ? std::clamp(x, least, most) : otherwise; };
    const ExposureSettings usual;
    s.strength = within(s.strength, 0.0f, 1.0f, usual.strength);
    s.darkest = within(s.darkest, 0.0f, 0.9f, usual.darkest);
    s.brightest = within(s.brightest, 0.0f, 0.95f - s.darkest, usual.brightest);   // something has to be left
    s.least = within(s.least, -16.0f, 16.0f, usual.least);
    s.most = within(s.most, s.least, 16.0f, std::max(usual.most, s.least));
    s.lighter = within(s.lighter, 0.0f, 1000.0f, usual.lighter);
    s.darker = within(s.darker, 0.0f, 1000.0f, usual.darker);
    return s;
}

// book-begin: speed
// The rest of the way shrinks by the same factor in the same time, however
// many frames that time is cut into.
ExposurePush exposure_push(VkExtent2D picture, const ExposureSettings& settings, float dt, bool at_once)
{
    const ExposureSettings s = exposure_settings_checked(settings);
    if (s.mistake == kBreakSlowCut) at_once = false;
    const auto share = [&](float speed) { return at_once ? 1.0f : 1.0f - std::exp(-std::max(dt, 0.0f) * speed); };
    return {
        .memory = 0,
        .report = 0,
        .picture = {picture.width, picture.height},
        .darkest = s.darkest,
        .brightest = s.brightest,
        .strength = s.strength,
        .least = s.least,
        .most = s.most,
        .to_lighter = share(s.lighter),
        .to_darker = share(s.darker),
        .mistake = s.mistake,
    };
}
// book-end: speed

bool auto_exposure_create(Gpu& gpu, AutoExposure& out)
{
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(std::size(bindings)),
        .pBindings = bindings,
    };
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ExposurePush)};
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the descriptor layout of the automatic exposure");
        return false;
    }
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &out.set_layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout of the automatic exposure");
        return false;
    }
    constexpr VkBufferUsageFlags kUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    ExposureMemory nothing = {};
    nothing.factor = 1.0f;
    const glm::vec2 no_report(0);
    for (GpuBuffer& report : out.reports) {
        if (!buffer_create(gpu, sizeof(no_report), kUsage, true, report) || !buffer_write(gpu, report, &no_report, sizeof(no_report))) return false;
    }
    // To be copied: only so that a test can look at it.
    return buffer_create_with_data(gpu, kUsage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &nothing, sizeof(nothing), out.memory) &&
           picture_sampler_create(gpu, out.sampler) &&
           compute_pipeline_create(gpu, "auto_exposure.spv", "cs_measure", out.layout, out.measure) &&
           compute_pipeline_create(gpu, "auto_exposure.spv", "cs_gather", out.layout, out.gather) &&
           compute_pipeline_create(gpu, "auto_exposure.spv", "cs_adapt", out.layout, out.adapt);
}

void auto_exposure_destroy(Gpu& gpu, AutoExposure& exposure)
{
    for (VkPipeline pipeline : {exposure.measure, exposure.gather, exposure.adapt}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (exposure.layout) vkDestroyPipelineLayout(gpu.device, exposure.layout, nullptr);
    if (exposure.set_layout) vkDestroyDescriptorSetLayout(gpu.device, exposure.set_layout, nullptr);
    if (exposure.sampler) vkDestroySampler(gpu.device, exposure.sampler, nullptr);
    buffer_destroy(gpu, exposure.memory);
    for (GpuBuffer& report : exposure.reports) buffer_destroy(gpu, report);
    exposure = {};
}

// book-begin: draw
VkDeviceAddress auto_exposure_draw(Gpu& gpu, AutoExposure& exposure, VkCommandBuffer cmd, uint32_t slot, const GpuImage& hdr,
                                   const ExposureSettings& settings, float dt, bool cut)
{
    // What the frame last recorded in this slot, which has finished, has found.
    GpuBuffer& report = exposure.reports[slot];
    vmaInvalidateAllocation(gpu.allocator, report.allocation, 0, VK_WHOLE_SIZE);
    glm::vec2 found;
    std::memcpy(&found, report.mapped, sizeof(found));
    exposure.stops = found.x;
    exposure.brightness = found.y;

    ExposurePush push = exposure_push(hdr.extent, settings, dt, cut || exposure.fresh);
    push.memory = buffer_address(gpu, exposure.memory);
    push.report = buffer_address(gpu, report);
    exposure.fresh = false;

    const VkDescriptorImageInfo picture = {.imageView = hdr.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const VkDescriptorImageInfo sampler = {.sampler = exposure.sampler};
    const VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &picture},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler},
    };
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, exposure.layout, 0, static_cast<uint32_t>(std::size(writes)), writes);
    vkCmdPushConstants(cmd, exposure.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);

    // The previous frame may still be at it: its passes have written the
    // memory, its tone mapping reads the factor.
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    const VkAccessFlags2 read = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, write = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    memory_barrier(cmd, compute | fragment, write, compute, read | write);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, exposure.measure);
    const auto groups = [](uint32_t pixels) { return ((pixels + 3) / 4 + 7) / 8; };
    vkCmdDispatch(cmd, groups(hdr.extent.width), groups(hdr.extent.height), 1);
    memory_barrier(cmd, compute, write, compute, read | write);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, exposure.gather);
    vkCmdDispatch(cmd, 1, 1, 1);
    memory_barrier(cmd, compute, write, compute, read | write);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, exposure.adapt);
    vkCmdDispatch(cmd, 1, 1, 1);
    memory_barrier(cmd, compute, write, fragment | VK_PIPELINE_STAGE_2_HOST_BIT, read | VK_ACCESS_2_HOST_READ_BIT);
    return push.memory + offsetof(ExposureMemory, factor);
}
// book-end: draw
