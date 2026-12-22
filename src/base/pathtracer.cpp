#include "base/pathtracer.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace {

// Offsets as slangc lays the shader's structs out behind an address.
static_assert(sizeof(PathEnvironment) == 56 && offsetof(PathEnvironment, size) == 24);
static_assert(offsetof(PathFrame, options) == 128 && offsetof(PathFrame, vertices) == 160 &&
              offsetof(PathFrame, counters) == 192 && offsetof(PathFrame, environment) == 200 && offsetof(PathFrame, triangles) == 256 &&
              sizeof(PathFrame) == 272);

// Must match PathCounters in shaders/pathtrace.slang.
struct PathCounters {
    uint32_t dropped, gave_up;
};

// Must match Push in shaders/pathtrace.slang.
struct PathPush {
    VkDeviceAddress frame;
    uint32_t first_row, row_count, sample;
    uint32_t unused = 0;
};

constexpr uint32_t kWorldBinding = 0, kSumBinding = 1, kHdrBinding = 2;

// Memory the GPU writes and the CPU reads.
bool counters_create(Gpu& gpu, GpuBuffer& out)
{
    const VkBufferCreateInfo buffer_info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = sizeof(PathCounters),
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    };
    const VmaAllocationCreateInfo alloc_info = {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VmaAllocationInfo info = {};
    if (vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &out.buffer, &out.allocation, &info) != VK_SUCCESS) {
        log_error("cannot create the path tracer's counters");
        out = {};
        return false;
    }
    out.mapped = info.pMappedData;
    out.size = sizeof(PathCounters);
    std::memset(out.mapped, 0, sizeof(PathCounters));
    return vmaFlushAllocation(gpu.allocator, out.allocation, 0, VK_WHOLE_SIZE) == VK_SUCCESS;
}

// Takes over what a finished frame counted, and starts again from 0.
void counters_collect(Gpu& gpu, PathTracer& tracer, uint32_t slot)
{
    GpuBuffer& buffer = tracer.counters[slot];
    if (!buffer.mapped) return;
    vmaInvalidateAllocation(gpu.allocator, buffer.allocation, 0, VK_WHOLE_SIZE);
    PathCounters counted = {};
    std::memcpy(&counted, buffer.mapped, sizeof(counted));
    if (counted.dropped + counted.gave_up == 0) return;
    if (tracer.dropped == 0 && counted.dropped > 0) log_warn("path tracer: {} paths came to no plain number and were left out", counted.dropped);
    tracer.dropped += counted.dropped;
    tracer.gave_up += counted.gave_up;
    std::memset(buffer.mapped, 0, sizeof(PathCounters));
    vmaFlushAllocation(gpu.allocator, buffer.allocation, 0, VK_WHOLE_SIZE);
}

// Rows of one sample per pixel that a frame may trace; may be more than the
// picture has, for several samples.
uint64_t rows_per_frame(VkExtent2D extent, const PathSettings& s)
{
    const uint64_t rays_per_row = uint64_t{std::max(extent.width, 1u)} * path_rays(s.bounces);
    const uint64_t wanted = uint64_t{s.samples_per_frame} * extent.height;
    return std::clamp<uint64_t>(wanted, 1, std::max<uint64_t>(kMaxPathRaysPerFrame / rays_per_row, 1));
}

uint32_t rows_per_dispatch(VkExtent2D extent, const PathSettings& s)
{
    const uint64_t rows = kMaxPathSegmentsPerDispatch / (uint64_t{std::max(extent.width, 1u)} * path_segments(s.bounces));
    return static_cast<uint32_t>(rows >= 8 ? rows / 8 * 8 : std::max<uint64_t>(rows, 1));   // whole groups of 8x8 if possible
}

// The shader stages that trace. Named together everywhere: one variant may
// follow another from frame to frame.
VkShaderStageFlags shader_stages(const Gpu& gpu)
{
    return VK_SHADER_STAGE_COMPUTE_BIT | (gpu.reorder == Reorder::None ? 0 : VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_ANY_HIT_BIT_KHR);
}
VkPipelineStageFlags2 pipeline_stages(const Gpu& gpu)
{
    return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | (gpu.reorder == Reorder::None ? 0 : VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR);
}

// Null for the reference, and if the pipeline cannot be had.
const FastPaths* fast_paths(Gpu& gpu, PathTracer& tracer, uint32_t features)
{
    const uint32_t in_shader = features & ~uint32_t{kSideBySide};
    if (in_shader == 0) return nullptr;
    const auto [entry, added] = tracer.fast.try_emplace(in_shader);
    FastPaths& fast = entry->second;
    if (added) {
        if (features & kPipeline) {
            fast.usable = ray_pipeline_create(gpu,
                                              {.shader_file = gpu.reorder == Reorder::Ext ? "pathfast_ext.spv" : "pathfast_nv.spv",
                                               .start_entry = "rg_fast",
                                               .miss_entry = "ms_nothing",
                                               .any_hit_entry = "ah_solid",
                                               .layout = tracer.layout,
                                               .constant = in_shader},
                                              fast.rays);
        } else {
            fast.usable = compute_pipeline_create(gpu, "pathfast.spv", "cs_fast", tracer.layout, fast.compute, in_shader);
        }
        if (!fast.usable) log_error("path tracer: rays={} cannot be had, the reference is used instead", features);
    }
    return fast.usable ? &fast : nullptr;
}

}   // namespace

uint32_t path_features_checked(uint32_t features, bool can_reorder, bool has_triangles)
{
    features &= kAllPathFeatures;
    if (features & kReorder) features |= kPipeline;
    if (!can_reorder) features &= ~uint32_t{kPipeline | kReorder};
    if (features & (kPipeline | kOneLight)) features |= kLateLight;
    if (features & kTextureCones) features |= kCompactHits;
    if (!has_triangles) features &= ~uint32_t{kCompactHits | kTextureCones};
    return features;
}

// book-begin: bands
PathSettings path_settings_checked(PathSettings s)
{
    s.bounces = std::clamp(s.bounces, 1u, kMaxBounces);
    s.samples = std::min(s.samples, kMaxPathSamples);
    s.samples_per_frame = std::clamp(s.samples_per_frame, 1u, kMaxSamplesPerFrame);
    if (!(s.most_light > 0.0f) || !std::isfinite(s.most_light)) s.most_light = 0.0f;
    return s;
}

std::vector<PathBand> path_bands(PathProgress& progress, VkExtent2D extent, const PathSettings& settings)
{
    const PathSettings s = path_settings_checked(settings);
    const uint32_t enough = s.samples > 0 ? s.samples : kMaxPathSamples;
    const uint32_t most = rows_per_dispatch(extent, s);
    uint64_t rows = rows_per_frame(extent, s);
    std::vector<PathBand> bands;
    while (rows > 0 && progress.sample < enough && progress.row < extent.height) {
        const uint32_t count = static_cast<uint32_t>(std::min<uint64_t>({most, extent.height - progress.row, rows}));
        bands.push_back({progress.row, count, progress.sample});
        rows -= count;
        progress.row += count;
        if (progress.row == extent.height) progress = {progress.sample + 1, 0};
    }
    return bands;
}

uint32_t path_frames(VkExtent2D extent, const PathSettings& settings, uint32_t samples)
{
    const PathSettings s = path_settings_checked(settings);
    const uint64_t rows = uint64_t{std::min(samples, kMaxPathSamples)} * extent.height, each = rows_per_frame(extent, s);
    return static_cast<uint32_t>(std::min<uint64_t>((rows + each - 1) / each, UINT32_MAX));
}
// book-end: bands

// book-begin: one-frame
PathSettings path_settings_one_frame(PathSettings settings, VkExtent2D extent)
{
    PathSettings s = path_settings_checked(settings);
    s.samples = s.samples_per_frame;
    while (path_frames(extent, s, s.samples) > 1) {
        if (s.samples > 1) s.samples = --s.samples_per_frame;
        else if (s.bounces > 1) --s.bounces;
        else break;
    }
    return s;
}
// book-end: one-frame

PathEnvironment path_environment(Gpu& gpu, const Environment& environment)
{
    const EnvironmentRef ref = environment_ref(gpu, environment);
    return {ref.texels, ref.rows, ref.columns, ref.size, ref.params};
}

bool pathtracer_create(Gpu& gpu, VkDescriptorSetLayout textures, PathTracer& out)
{
    const VkShaderStageFlags stages = shader_stages(gpu);
    const auto binding = [stages](uint32_t number, VkDescriptorType type) {
        return VkDescriptorSetLayoutBinding{
            .binding = number, .descriptorType = type, .descriptorCount = 1, .stageFlags = stages};
    };
    const VkDescriptorSetLayoutBinding bindings[] = {
        binding(kWorldBinding, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR),
        binding(kSumBinding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE),
        binding(kHdrBinding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE),
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 3,
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the path tracer's descriptor layout");
        return false;
    }
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    const VkPushConstantRange range = {stages, 0, sizeof(PathPush)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the path tracer's pipeline layout");
        return false;
    }
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (!buffer_create(gpu, sizeof(PathFrame),
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true,
                           out.frames[i]) ||
            !counters_create(gpu, out.counters[i])) {
            return false;
        }
    }
    return compute_pipeline_create(gpu, "pathtrace.spv", "cs_trace", out.layout, out.trace) &&
           compute_pipeline_create(gpu, "pathtrace.spv", "cs_show", out.layout, out.show);
}

bool pathtracer_resize(Gpu& gpu, VkExtent2D extent, PathTracer& tracer)
{
    image_destroy(gpu, tracer.sum);
    tracer.sum_ready = false;
    tracer.progress = {};
    return image_create(gpu, {.extent = extent, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                        tracer.sum);
}

void pathtracer_destroy(Gpu& gpu, PathTracer& tracer)
{
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        counters_collect(gpu, tracer, i);
        buffer_destroy(gpu, tracer.frames[i]);
        buffer_destroy(gpu, tracer.counters[i]);
    }
    if (tracer.used) {
        log_info("path tracer: {} samples per pixel, {} paths dropped, {} rays cut off", tracer.progress.sample,
                 tracer.dropped, tracer.gave_up);
    }
    for (VkPipeline pipeline : {tracer.trace, tracer.show}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (auto& [features, fast] : tracer.fast) {
        if (fast.compute) vkDestroyPipeline(gpu.device, fast.compute, nullptr);
        ray_pipeline_destroy(gpu, fast.rays);
    }
    if (tracer.layout) vkDestroyPipelineLayout(gpu.device, tracer.layout, nullptr);
    if (tracer.set_layout) vkDestroyDescriptorSetLayout(gpu.device, tracer.set_layout, nullptr);
    image_destroy(gpu, tracer.sum);
    tracer = {};
}

// book-begin: draw
void pathtracer_draw(Gpu& gpu, PathTracer& tracer, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                     const ViewRays& view, const PathLight& light, const PathSettings& settings, const GpuImage& hdr)
{
    const PathSettings s = path_settings_checked(settings);
    counters_collect(gpu, tracer, slot);   // of the frame last recorded in this slot, which has finished

    const uint32_t features = path_features_checked(s.features, gpu.reorder != Reorder::None, scene.triangles != 0 && scene.first_triangles != 0);
    const FastPaths* fast = fast_paths(gpu, tracer, features);
    if (s.features != tracer.asked && s.features != features) log_info("path tracer: rays={} runs as rays={}", s.features, features);
    tracer.asked = s.features;

    // Every member is four bytes wide or fills its place, so there are no
    // gaps, and comparing the bytes compares the values.
    PathFrame frame = {
        .view = view,
        .light = light,
        .options = {s.bounces, s.seed, s.mistake, s.furnace ? 1u : 0u},
        .limits = {s.most_light, static_cast<float>(features), s.centred ? 1.0f : 0.0f, 0.0f},
        .vertices = scene.vertices,
        .indices = scene.indices,
        .instances = scene.instances,
        .materials = scene.materials,
        .environment = scene.environment,
        .triangles = scene.triangles,
        .first_triangles = scene.first_triangles,
    };
    if (!tracer.used || std::memcmp(&frame, &tracer.last, sizeof(frame)) != 0) tracer.progress = {};
    tracer.used = true;
    tracer.last = frame;
    frame.counters = buffer_address(gpu, tracer.counters[slot]);
    buffer_write(gpu, tracer.frames[slot], &frame, sizeof(frame));

    const VkPipelineStageFlags2 tracing = pipeline_stages(gpu);
    const VkAccessFlags2 read_write = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    // The previous frame's dispatches must have written the sum.
    image_barrier(cmd, tracer.sum.image, tracer.sum_ready ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED,
                  VK_IMAGE_LAYOUT_GENERAL, tracing, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, tracing, read_write);
    tracer.sum_ready = true;
    // And its tone mapping, or an upscaler, must have read the HDR image.
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, tracing, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);

    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const VkDescriptorImageInfo sum_info = {.imageView = tracer.sum.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkDescriptorImageInfo hdr_info = {.imageView = hdr.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet writes[3] = {};
    for (VkWriteDescriptorSet& write : writes) {
        write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
    }
    writes[0].dstBinding = kWorldBinding;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    writes[0].pNext = &world;
    writes[1].dstBinding = kSumBinding;
    writes[1].pImageInfo = &sum_info;
    writes[2].dstBinding = kHdrBinding;
    writes[2].pImageInfo = &hdr_info;
    const auto bind = [&](VkPipelineBindPoint point) {
        vkCmdBindDescriptorSets(cmd, point, tracer.layout, 0, 1, &scene.textures, 0, nullptr);
        vkCmdPushDescriptorSet(cmd, point, tracer.layout, 1, 3, writes);
    };
    bind(VK_PIPELINE_BIND_POINT_COMPUTE);
    const bool sorted = fast && fast->rays.pipeline;
    if (sorted) bind(VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR);

    const VkExtent2D extent = tracer.sum.extent;
    PathPush push = {.frame = buffer_address(gpu, tracer.frames[slot])};
    const VkShaderStageFlags stages = shader_stages(gpu);
    if (sorted) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, fast->rays.pipeline);
    else vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, fast ? fast->compute : tracer.trace);
    const std::vector<PathBand> bands = path_bands(tracer.progress, extent, s);
    for (size_t i = 0; i < bands.size(); ++i) {
        const PathBand& band = bands[i];
        push.first_row = band.first_row;
        push.row_count = band.row_count;
        push.sample = band.sample;
        vkCmdPushConstants(cmd, tracer.layout, stages, 0, sizeof(push), &push);
        if (sorted) ray_pipeline_trace(fast->rays, cmd, extent.width, band.row_count);
        else vkCmdDispatch(cmd, (extent.width + 7) / 8, (band.row_count + 7) / 8, 1);
        // The next sample needs this one's sum. The bands of one sample touch
        // different rows: they need not wait for each other, and waiting
        // leaves the GPU half empty at the end of each. They stay pieces of
        // their own, between which it can be interrupted.
        const bool same_sample = i + 1 < bands.size() && bands[i + 1].sample == band.sample;
        if ((features & kSideBySide) && same_sample) continue;
        image_barrier(cmd, tracer.sum.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, tracing,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, tracing, read_write);
    }

    // During the very first sample the rows below have no value yet.
    push.first_row = tracer.progress.sample == 0 ? tracer.progress.row : extent.height;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, tracer.show);
    vkCmdPushConstants(cmd, tracer.layout, stages, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);

    // The CPU reads the counters once the frame has finished.
    const VkMemoryBarrier2 counted = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = tracing,
        .srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT,
        .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT,
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &counted};
    vkCmdPipelineBarrier2(cmd, &dependency);
}
// book-end: draw
