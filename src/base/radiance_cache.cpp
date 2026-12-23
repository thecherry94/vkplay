#include "base/radiance_cache.h"

#include "base/compute.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <iterator>

namespace {

// Offsets as slangc lays the shader's struct out behind an address.
static_assert(offsetof(CacheFrame, camera) == 32 && offsetof(CacheFrame, options) == 64 && sizeof(CacheFrame) == 80);

// Must match CacheCounters in shaders/radiance_cache.slang.
struct CacheCounters {
    uint32_t filled, refused;
};

// As PathPush in pathtracer.cpp: the shaders share the declaration.
struct CachePush {
    VkDeviceAddress frame;
    uint32_t first_row, row_count, view;
    uint32_t unused = 0;
};

constexpr uint32_t kWorldBinding = 0, kHdrBinding = 2;   // of pathtrace.slang
constexpr VkDeviceSize kCacheFrameAt = 512;              // in the buffer that begins with the PathFrame
static_assert(sizeof(PathFrame) <= kCacheFrameAt);

float number(float value, float least, float most, float otherwise)
{
    return std::isfinite(value) ? std::clamp(value, least, most) : otherwise;
}

void wait_for_memory(VkCommandBuffer cmd, VkPipelineStageFlags2 from, VkAccessFlags2 written, VkPipelineStageFlags2 to, VkAccessFlags2 used)
{
    const VkMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = from,
        .srcAccessMask = written,
        .dstStageMask = to,
        .dstAccessMask = used,
    };
    const VkDependencyInfo dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(cmd, &dependency);
}

// Takes over what a finished frame counted, and starts again from 0.
void counters_collect(Gpu& gpu, RadianceCache& cache, uint32_t slot)
{
    GpuBuffer& buffer = cache.counters[slot];
    if (!buffer.mapped) return;
    vmaInvalidateAllocation(gpu.allocator, buffer.allocation, 0, VK_WHOLE_SIZE);
    CacheCounters counted = {};
    std::memcpy(&counted, buffer.mapped, sizeof(counted));
    if (counted.filled == 0 && counted.refused == 0) return;
    cache.filled = counted.filled;
    cache.most_filled = std::max(cache.most_filled, counted.filled);
    if (cache.refused == 0 && counted.refused > 0) {
        log_info("radiance cache: no room for {} samples of one frame, at {} of {} cells", counted.refused, counted.filled, cache.settings.cells);
    }
    cache.refused += counted.refused;
    std::memset(buffer.mapped, 0, sizeof(counted));
    vmaFlushAllocation(gpu.allocator, buffer.allocation, 0, VK_WHOLE_SIZE);
}

void push_bindings(VkCommandBuffer cmd, const RadianceCache& cache, const PathScene& scene, const GpuImage* hdr)
{
    const VkWriteDescriptorSetAccelerationStructureKHR world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const VkDescriptorImageInfo hdr_info = {.imageView = hdr ? hdr->view : VK_NULL_HANDLE, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .pNext = &world,
         .dstBinding = kWorldBinding,
         .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
         .dstBinding = kHdrBinding,
         .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
         .pImageInfo = &hdr_info},
    };
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cache.layout, 0, 1, &scene.textures, 0, nullptr);
    vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cache.layout, 1, hdr ? 2 : 1, writes);
}

// Null: it cannot be had, and nobody tries again.
VkPipeline fill_pipeline(Gpu& gpu, RadianceCache& cache, uint32_t features)
{
    const auto [entry, added] = cache.fill.try_emplace(features & kInPathShader, VkPipeline{VK_NULL_HANDLE});
    if (added && !compute_pipeline_create(gpu, "cachefill.spv", "cs_fill", cache.layout, entry->second, entry->first)) entry->second = VK_NULL_HANDLE;
    return entry->second;
}

}   // namespace

// book-begin: checked
CacheSettings cache_settings_checked(CacheSettings s)
{
    s.cells = std::bit_ceil(std::clamp(s.cells, kMinCacheCells, kMaxCacheCells));
    s.every = std::clamp(s.every, 1u, kMaxCacheEvery);
    const CacheSettings standard;
    s.cell = number(s.cell, 1e-4f, 10.0f, standard.cell);
    s.smallest = number(s.smallest, 1e-3f, 100.0f, standard.smallest);
    s.frames = number(s.frames, 1.0f, 1000.0f, standard.frames);
    s.samples = number(s.samples, 0.1f, 4000.0f, standard.samples);
    s.roughness = number(s.roughness, 0.0f, 2.0f, standard.roughness);
    return s;
}
// book-end: checked

bool cache_set(CacheSettings& s, std::string_view name, float value)
{
    const auto count = [&](uint32_t most) { return value > 0.0f ? static_cast<uint32_t>(std::min(value, static_cast<float>(most))) : 0; };
    if (name == "cache_cells") s.cells = count(kMaxCacheCells);
    else if (name == "cache_every") s.every = count(kMaxCacheEvery);
    else if (name == "cache_size") s.cell = value;
    else if (name == "cache_smallest") s.smallest = value;
    else if (name == "cache_frames") s.frames = value;
    else if (name == "cache_samples") s.samples = value;
    else if (name == "cache_roughness") s.roughness = value;
    else return false;
    s = cache_settings_checked(s);
    return true;
}

// book-begin: kept
// A mean over n frames shows the light of about n frames ago. So it may be
// n frames long only if the light changes by next to nothing in that time:
// here one degree of the sun's way, or a twentieth of its strength.
float cache_kept(const PathLight& before, const PathLight& now, float frames)
{
    constexpr float kDegrees = 1.0f, kStrength = 0.05f;
    const auto change = [](float a, float b) { return std::abs(a - b) / std::max({std::abs(a), std::abs(b), 1e-6f}); };
    float steps = change(before.sun_light.w, now.sun_light.w) / kStrength;
    for (int c = 0; c < 3; ++c) steps += change(before.sun_light[c], now.sun_light[c]) / (3 * kStrength);
    if (glm::vec3(now.sun_light) != glm::vec3(0) && before.to_sun != now.to_sun) {
        // From the difference: the cosine of a small angle is too close to 1.
        const float half = glm::length(glm::vec3(now.to_sun) - glm::vec3(before.to_sun)) * 0.5f;
        steps += glm::degrees(2 * std::asin(std::min(half, 1.0f)) + std::abs(now.to_sun.w - before.to_sun.w)) / kDegrees;
    }
    const float wanted = std::max(frames, 1.0f);
    const float n = steps > 0 ? std::clamp(1 / steps, 1.0f, wanted) : steps == 0 ? wanted : 1.0f;
    return 1 - 1 / n;
}
// book-end: kept

VkExtent2D cache_fill_extent(VkExtent2D extent, const CacheSettings& settings)
{
    const uint32_t every = cache_settings_checked(settings).every;
    return {std::max((extent.width + every - 1) / every, 1u), std::max((extent.height + every - 1) / every, 1u)};
}

std::vector<PathBand> cache_fill_bands(VkExtent2D extent, const CacheSettings& settings, uint32_t light_candidates)
{
    PathProgress from_the_top;
    return path_bands(from_the_top, cache_fill_extent(extent, settings), {.bounces = kCacheMostStops + 1, .samples = 1, .light_candidates = light_candidates});
}

CacheFrame cache_frame(const CacheSettings& settings, glm::vec3 camera, float kept, uint32_t mistake, uint32_t frame)
{
    const CacheSettings s = cache_settings_checked(settings);
    return {
        .camera = glm::vec4(camera, s.cell),
        .rules = {s.smallest, kept, s.samples, s.roughness},
        .options = {s.cells / kCacheBucket - 1, mistake, frame, s.every},
    };
}

bool radiance_cache_create(Gpu& gpu, VkDescriptorSetLayout textures, const CacheSettings& settings, RadianceCache& out)
{
    out.settings = cache_settings_checked(settings);
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = kWorldBinding, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = kHdrBinding, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(std::size(bindings)),
        .pBindings = bindings,
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS) {
        log_error("cannot create the radiance cache's descriptor layout");
        return false;
    }
    const VkDescriptorSetLayout sets[] = {textures, out.set_layout};
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(CachePush)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the radiance cache's pipeline layout");
        return false;
    }
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDeviceSize cells = out.settings.cells;
    if (!buffer_create(gpu, cells * sizeof(uint32_t), usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out.keys) ||
        !buffer_create(gpu, cells * 4 * sizeof(uint32_t), usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out.sums) ||
        !buffer_create(gpu, cells * sizeof(glm::vec4), usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out.light)) {
        return false;
    }
    out.empty = true;
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (!buffer_create(gpu, kCacheFrameAt + sizeof(CacheFrame), usage, true, out.frames[i]) ||
            !buffer_create_for_reading(gpu, sizeof(CacheCounters), usage, out.counters[i])) {
            return false;
        }
    }
    log_info("radiance cache: {} cells, {:.1f} MiB, one path per {}x{} pixels fills it. Not for reference pictures", out.settings.cells,
             static_cast<double>(cells) * 36 / (1024.0 * 1024.0), out.settings.every, out.settings.every);
    return compute_pipeline_create(gpu, "cachefill.spv", "cs_resolve", out.layout, out.resolve) &&
           compute_pipeline_create(gpu, "cachefill.spv", "cs_show_cells", out.layout, out.show);
}

void radiance_cache_destroy(Gpu& gpu, RadianceCache& cache)
{
    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        counters_collect(gpu, cache, i);
        buffer_destroy(gpu, cache.frames[i]);
        buffer_destroy(gpu, cache.counters[i]);
    }
    if (cache.frame > 0) log_info("radiance cache: {}", radiance_cache_text(cache));
    for (VkPipeline pipeline : {cache.resolve, cache.show}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    for (const auto& [features, pipeline] : cache.fill) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (cache.layout) vkDestroyPipelineLayout(gpu.device, cache.layout, nullptr);
    if (cache.set_layout) vkDestroyDescriptorSetLayout(gpu.device, cache.set_layout, nullptr);
    for (GpuBuffer* buffer : {&cache.keys, &cache.sums, &cache.light}) buffer_destroy(gpu, *buffer);
    cache = {};
}

std::string radiance_cache_text(const RadianceCache& cache)
{
    const double cells = std::max(cache.settings.cells, 1u);
    return std::format("{:.1f} % of {} cells in use ({:.1f} % at most), {} samples refused in {} frames", 100.0 * cache.filled / cells,
                       cache.settings.cells, 100.0 * cache.most_filled / cells, cache.refused, cache.frame);
}

// book-begin: update
VkDeviceAddress radiance_cache_update(Gpu& gpu, RadianceCache& cache, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers,
                                      const PathScene& scene, const ViewRays& view, const PathLight& light,
                                      const PathSettings& paths)
{
    counters_collect(gpu, cache, slot);   // of the frame last recorded in this slot, which has finished

    const PathSettings s = path_settings_for(scene, paths);
    const uint32_t features = path_features(gpu, scene, s);
    const VkPipeline fill = fill_pipeline(gpu, cache, features);
    if (!fill) return 0;

    const float kept = cache.frame == 0 ? 0.0f : cache_kept(cache.last_light, light, cache.settings.frames);
    if (cache.last_mistake != s.mistake) cache.empty = true;
    CacheFrame table = cache_frame(cache.settings, glm::vec3(view.camera), kept, s.mistake, cache.frame);
    table.keys = buffer_address(gpu, cache.keys);
    table.sums = buffer_address(gpu, cache.sums);
    table.light = buffer_address(gpu, cache.light);
    table.counters = buffer_address(gpu, cache.counters[slot]);
    const VkDeviceAddress address = buffer_address(gpu, cache.frames[slot]);
    PathFrame frame = path_frame(scene, view, light, s, features);
    frame.cache = address + kCacheFrameAt;
    std::byte both[kCacheFrameAt + sizeof(CacheFrame)] = {};
    std::memcpy(both, &frame, sizeof(frame));
    std::memcpy(both + kCacheFrameAt, &table, sizeof(table));
    if (!buffer_write(gpu, cache.frames[slot], both, sizeof(both))) return 0;
    cache.last_light = light;
    cache.last_mistake = s.mistake;
    ++cache.frame;

    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 read = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, write = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    if (cache.empty) {
        wait_for_memory(cmd, compute, write, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        for (const GpuBuffer* buffer : {&cache.keys, &cache.sums, &cache.light}) vkCmdFillBuffer(cmd, buffer->buffer, 0, VK_WHOLE_SIZE, 0);
        wait_for_memory(cmd, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute, read | write);
        cache.empty = false;
    } else {
        wait_for_memory(cmd, compute, write, compute, read | write);   // the frame before, still reading and writing it
    }

    // The bands of one frame may run side by side: what they share is added
    // up with atomics.
    uint32_t timer = gpu_timer_begin(timers, cmd, "cache fill");
    push_bindings(cmd, cache, scene, nullptr);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, fill);
    CachePush push = {.frame = address};
    const VkExtent2D blocks = cache_fill_extent({view.size.x, view.size.y}, cache.settings);
    for (const PathBand& band : cache_fill_bands({view.size.x, view.size.y}, cache.settings, s.light_candidates)) {
        push.first_row = band.first_row;
        push.row_count = band.row_count;
        vkCmdPushConstants(cmd, cache.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (blocks.width + 7) / 8, (band.row_count + 7) / 8, 1);
    }
    gpu_timer_end(timers, cmd, timer);

    wait_for_memory(cmd, compute, write, compute, read | write);
    timer = gpu_timer_begin(timers, cmd, "cache resolve");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cache.resolve);
    vkCmdDispatch(cmd, cache.settings.cells / kCacheBucket / 64, 1, 1);   // at most 2^22 / 512 = 8192 groups, short work each
    gpu_timer_end(timers, cmd, timer);
    wait_for_memory(cmd, compute, write, compute | VK_PIPELINE_STAGE_2_HOST_BIT, read | VK_ACCESS_2_HOST_READ_BIT);
    return address + kCacheFrameAt;
}
// book-end: update

void radiance_cache_show(Gpu& gpu, RadianceCache& cache, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                         CacheView view, const GpuImage& hdr)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    push_bindings(cmd, cache, scene, &hdr);
    const CachePush push = {.frame = buffer_address(gpu, cache.frames[slot]), .first_row = 0, .row_count = 0, .view = static_cast<uint32_t>(view)};
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cache.show);
    vkCmdPushConstants(cmd, cache.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
    vkCmdDispatch(cmd, (hdr.extent.width + 7) / 8, (hdr.extent.height + 7) / 8, 1);
}
