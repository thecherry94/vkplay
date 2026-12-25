#include "base/clouds.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace {

// Offsets as slangc lays CloudFrame out behind an address.
static_assert(sizeof(CloudField) == 32 && offsetof(CloudFrame, map) == 32 && offsetof(CloudFrame, to_light) == 48 && offsetof(CloudFrame, land) == 96 && sizeof(CloudFrame) == 112);
constexpr uint32_t kPieces = kCloudMap.y / 8 * 4;   // a map in quarters of a row of tiles
constexpr uint32_t kLumps = 128, kWisps = 32;   // LUMPS_SIZE, WISPS_SIZE in clouds.slang
constexpr float kFarthestLight = 0.035f;        // radians between the light a map is made for and the one it is shown in

bool noise_create(Gpu& gpu, uint32_t side, GpuImage& out)
{
    const VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_3D,
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .extent = {side, side, side},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    const VmaAllocationCreateInfo allocation = {.usage = VMA_MEMORY_USAGE_AUTO};
    if (gpu.out_of_memory || vmaCreateImage(gpu.allocator, &info, &allocation, &out.image, &out.allocation, nullptr) != VK_SUCCESS) {
        log_error("cannot create the noise of the clouds, {} cubed", side);
        out = {};
        return false;
    }
    const VkImageViewCreateInfo view = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = out.image,
        .viewType = VK_IMAGE_VIEW_TYPE_3D,
        .format = info.format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    if (vkCreateImageView(gpu.device, &view, nullptr, &out.view) != VK_SUCCESS) {
        log_error("cannot create a view of the clouds' noise");
        image_destroy(gpu, out);
        return false;
    }
    out.format = info.format;
    out.extent = {side, side};
    out.mip_levels = 1;
    return true;
}

// `made`: the noise that is written; null while clouds are looked through.
void bind(VkCommandBuffer cmd, const Clouds& c, const GpuImage* made)
{
    const VkDescriptorImageInfo lumps = {.imageView = c.lumps.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}, wisps = {.imageView = c.wisps.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkDescriptorImageInfo sampler = {.sampler = c.sampler}, written = {.imageView = made ? made->view : VK_NULL_HANDLE, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const auto write = [](uint32_t binding, VkDescriptorType type, const VkDescriptorImageInfo& info) {
        return VkWriteDescriptorSet{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = binding, .descriptorCount = 1, .descriptorType = type, .pImageInfo = &info};
    };
    const VkWriteDescriptorSet read[] = {write(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, lumps), write(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, wisps), write(2, VK_DESCRIPTOR_TYPE_SAMPLER, sampler)};
    const VkWriteDescriptorSet make = write(3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, written);
    if (made) vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.layout, 0, 1, &make);
    else vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.layout, 0, static_cast<uint32_t>(std::size(read)), read);
}

CloudFrame frame_for(Gpu& gpu, const Clouds& c, uint32_t map, float eye, CloudWork work)
{
    return {.field = c.turns.fields[map], .map = buffer_address(gpu, c.maps[map]), .to_light = glm::vec4(c.turns.lights[map], eye),
            .size = {kCloudMap, work.first, work.count}};
}

void march(VkCommandBuffer cmd, const Clouds& c, VkDeviceAddress frame, uint32_t pieces)
{
    bind(cmd, c, nullptr);
    vkCmdPushConstants(cmd, c.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(frame), &frame);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.march);
    vkCmdDispatch(cmd, kCloudMap.x / 32, pieces, 1);
}

}   // namespace

CloudSettings clouds_checked(CloudSettings s)
{
    const auto within = [](float x, float least, float most, float otherwise) { return std::isfinite(x) ? std::clamp(x, least, most) : otherwise; };
    const CloudSettings usual;
    s.amount = within(s.amount, 0.0f, 1.0f, 0.0f);
    s.wind = within(s.wind, 0.0f, 100.0f, usual.wind);
    s.wind_from = within(s.wind_from, -360.0f, 360.0f, usual.wind_from);
    s.height = within(s.height, 0.3f, 6.0f, usual.height);
    return s;
}

CloudField cloud_field(const CloudSettings& s, double seconds, float north)
{
    // Where the wind goes to, as an azimuth of the scene. What it has carried from there to here is looked for there.
    const float towards = glm::radians(north - s.wind_from - 180.0f);
    const auto gone = static_cast<float>(static_cast<double>(s.wind) * seconds / 1000.0);
    // Where the shader has to cut the pattern of clouds so that they cover 0, 10, 20 .. 100 % of the
    // sky: its curve, measured (test_clouds curve) and turned round. The last one is thick, too.
    constexpr float kCuts[] = {0.240f, 0.382f, 0.433f, 0.467f, 0.498f, 0.527f, 0.559f, 0.595f, 0.640f, 0.697f, 0.900f};
    const float place = s.amount * 10;
    const auto low = std::min(static_cast<uint32_t>(place), 9u);
    const float cut = glm::mix(kCuts[low], kCuts[low + 1], place - static_cast<float>(low));
    return {.layer = {s.height, kCloudDepth, cut, kCloudLost},
            .offset = {-std::sin(towards) * gone, -std::cos(towards) * gone, static_cast<float>(seconds / 600.0), s.amount}};
}

bool clouds_rest(const CloudTurns& t, const CloudField& now, glm::vec3 to_light)
{
    const auto is_now = [&](uint32_t map) {
        return t.fields[map].layer == now.layer && t.fields[map].offset == now.offset && glm::length(t.lights[map] - to_light) < 1e-4f;
    };
    return !t.fresh && is_now(t.older) && is_now(t.newer);
}

// book-begin: turns
CloudWork cloud_turn(CloudTurns& t, const CloudField& now, glm::vec3 to_light, float moved)
{
    if (t.fresh) {
        t = {};
        t.fresh = false;
        t.fields[t.older] = t.fields[t.newer] = now;
        t.lights[t.older] = t.lights[t.newer] = to_light;
        return {.all = true};
    }
    if (t.done >= kPieces) {          // the third map is complete, and the blend has arrived at the second
        const uint32_t oldest = t.older;
        t.older = t.newer;
        t.newer = t.making;
        t.making = oldest;
        t.done = 0;
    }
    if (t.done == 0) {
        if (clouds_rest(t, now, to_light)) return {};
        t.fields[t.making] = now;
        t.lights[t.making] = to_light;
        t.frames = static_cast<uint32_t>(std::clamp(kFarthestLight / std::max(moved, 1e-6f), 1.0f, static_cast<float>(kCloudFrames)));
        // Somebody wants other clouds: a second for each map instead of four.
        if (t.fields[t.newer].layer != now.layer) t.frames = std::min(t.frames, 64u);
    }
    const uint32_t each = (kPieces + t.frames - 1) / t.frames;
    const CloudWork work = {.first = t.done, .count = std::min(each, kPieces - t.done)};
    t.done += work.count;
    return work;
}

float cloud_blend(const CloudTurns& t, uint32_t mistake)
{
    if (mistake == kBreakCloudsJump) return 1.0f;
    const uint32_t each = (kPieces + t.frames - 1) / t.frames;
    return t.done == 0 ? 0.0f : static_cast<float>((t.done - 1) / each * each) / static_cast<float>(kPieces);     // before this frame's tiles
}
// book-end: turns

bool clouds_create(Gpu& gpu, Clouds& out)
{
    const auto binding = [](uint32_t number, VkDescriptorType type) {
        return VkDescriptorSetLayoutBinding{.binding = number, .descriptorType = type, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    };
    const VkDescriptorSetLayoutBinding bindings[] = {binding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE), binding(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE),
                                                     binding(2, VK_DESCRIPTOR_TYPE_SAMPLER), binding(3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE)};
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(std::size(bindings)),
        .pBindings = bindings,
    };
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(VkDeviceAddress)};
    VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &out.set_layout, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    if (vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &out.set_layout) != VK_SUCCESS ||
        vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the layout of the clouds");
        return false;
    }
    constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    for (GpuBuffer& map : out.maps) {
        if (!buffer_create(gpu, VkDeviceSize{8} * kCloudMap.x * kCloudMap.y, kReadByAddress | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, map)) return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, 2 * sizeof(CloudFrame), kReadByAddress, true, frame)) return false;
    }
    return sampler_create(gpu, out.sampler) && noise_create(gpu, kLumps, out.lumps) && noise_create(gpu, kWisps, out.wisps) &&
           compute_pipeline_create(gpu, "clouds.spv", "cs_clouds", out.layout, out.march) &&
           compute_pipeline_create(gpu, "clouds.spv", "cs_lumps", out.layout, out.make_lumps) &&
           compute_pipeline_create(gpu, "clouds.spv", "cs_wisps", out.layout, out.make_wisps);
}

bool clouds_noise(Gpu& gpu, Clouds& c)
{
    if (!c.make_lumps || !c.make_wisps) return c.march != VK_NULL_HANDLE;      // it is there already
    const bool ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const auto make = [&](const GpuImage& image, VkPipeline pipeline, uint32_t side) {
            image_to_general(cmd, image);
            bind(cmd, c, &image);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdDispatch(cmd, side / 4, side / 4, side / 4);
        };
        make(c.lumps, c.make_lumps, kLumps);
        make(c.wisps, c.make_wisps, kWisps);
        compute_barrier(cmd);
    });
    for (VkPipeline* pipeline : {&c.make_lumps, &c.make_wisps}) vkDestroyPipeline(gpu.device, std::exchange(*pipeline, VK_NULL_HANDLE), nullptr);
    return ok;
}

void clouds_destroy(Gpu& gpu, Clouds& c)
{
    for (VkPipeline pipeline : {c.march, c.make_lumps, c.make_wisps, c.shade}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (c.layout) vkDestroyPipelineLayout(gpu.device, c.layout, nullptr);
    if (c.set_layout) vkDestroyDescriptorSetLayout(gpu.device, c.set_layout, nullptr);
    if (c.sampler) vkDestroySampler(gpu.device, c.sampler, nullptr);
    image_destroy(gpu, c.lumps);
    image_destroy(gpu, c.wisps);
    for (GpuBuffer& map : c.maps) buffer_destroy(gpu, map);
    for (GpuBuffer& frame : c.frames) buffer_destroy(gpu, frame);
    for (GpuBuffer& buffer : c.shades) buffer_destroy(gpu, buffer);
    for (GpuBuffer& buffer : c.shade_frames) buffer_destroy(gpu, buffer);
    c = {};
}

bool clouds_begin(Gpu& gpu, Clouds& c, float eye)
{
    constexpr uint32_t kBand = 32;              // pieces per submission: short pieces of work
    for (uint32_t first = 0; first < kPieces; first += kBand) {
        const CloudFrame both[2] = {frame_for(gpu, c, c.turns.older, eye, {first, kBand}), frame_for(gpu, c, c.turns.newer, eye, {first, kBand})};
        if (!buffer_write(gpu, c.frames[0], both, sizeof(both)) || !gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                for (uint32_t i = 0; i < 2; ++i) march(cmd, c, buffer_address(gpu, c.frames[0]) + i * sizeof(CloudFrame), kBand);
                compute_barrier(cmd);
            })) {
            return false;
        }
    }
    return true;
}

void clouds_draw(Gpu& gpu, Clouds& c, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, float eye)
{
    if (c.work.count == 0) return;
    const CloudFrame frame = frame_for(gpu, c, c.turns.making, eye, c.work);
    buffer_write(gpu, c.frames[slot], &frame, sizeof(frame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "clouds");
    march(cmd, c, buffer_address(gpu, c.frames[slot]), c.work.count);
    gpu_timer_end(timers, cmd, timer);
    c.work = {};                                // done, and not twice
}

bool clouds_shade(Gpu& gpu, Clouds& c, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const CloudField& now, glm::vec3 to_light, glm::vec3 light, glm::vec3 centre, uint32_t mistake,
                  CloudShade& out)
{
    out = {};
    if (!c.shade) {
        constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        for (uint32_t i = 0; i < kFramesInFlight; ++i) {
            if (!buffer_create(gpu, VkDeviceSize{4} * kShadeSide * kShadeSide, kReadByAddress, false, c.shades[i]) ||
                !buffer_create(gpu, sizeof(CloudFrame), kReadByAddress, true, c.shade_frames[i])) {
                return false;
            }
        }
        if (!compute_pipeline_create(gpu, "clouds.spv", "cs_shade", c.layout, c.shade)) return false;
    }
    // In whole texels, so that a place has the same shade wherever the camera is.
    const glm::vec2 corner = (glm::floor(glm::vec2(centre.x, centre.z) / kShadeTexel) - 0.5f * static_cast<float>(kShadeSide)) * kShadeTexel;
    const CloudFrame frame = {.field = now,
                              .map = buffer_address(gpu, c.shades[slot]),
                              .to_light = glm::vec4(to_light, 0),
                              .size = {kShadeSide, kShadeSide, 0, 0},
                              .work = {mistake, 0, 0, 0},
                              .land = {corner / 1000.0f, kShadeTexel / 1000.0f, 0}};
    if (!buffer_write(gpu, c.shade_frames[slot], &frame, sizeof(frame))) return false;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "cloud shadows");
    bind(cmd, c, nullptr);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.shade);
    const VkDeviceAddress address = buffer_address(gpu, c.shade_frames[slot]);
    vkCmdPushConstants(cmd, c.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(address), &address);
    vkCmdDispatch(cmd, kShadeSide / 8, kShadeSide / 8, 1);
    compute_barrier(cmd);
    gpu_timer_end(timers, cmd, timer);
    out = {.light = glm::vec4(light, 1), .place = {corner, 1 / kShadeTexel, static_cast<float>(kShadeSide)}, .map = buffer_address(gpu, c.shades[slot])};
    return true;
}
