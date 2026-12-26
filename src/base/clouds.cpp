#include "base/clouds.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace {

// Offsets as slangc lays CloudFrame out behind an address.
static_assert(sizeof(CloudField) == 32 && offsetof(CloudFrame, map) == 32 && offsetof(CloudFrame, to_light) == 48 && offsetof(CloudFrame, land) == 96 && sizeof(CloudFrame) == 112);
constexpr uint32_t kPieces = kCloudMap.y / 8 * 4;   // a map in quarters of its rows of tiles
constexpr uint32_t kLumps = 128, kWisps = 64;   // LUMPS_SIZE, WISPS_SIZE in clouds.slang
constexpr double kRising = 1.5;                 // metres per second: so fast the heads of a cloud climb, as in fair weather
constexpr float kFarthestLight = 0.035f;        // radians between the light a map is made for and the one it is shown in
constexpr float kFarthestWind = 0.25f;          // kilometres that clouds may go while a map is made: whoever pushes a map further than that sees it torn. Ordinary wind takes minutes for it,
constexpr float kFewestForWind = 32.0f;         //   but in a time lapse it may be a storm: at least so many frames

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
    const VkWriteDescriptorSet read[] = {image_entry(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, lumps), image_entry(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, wisps), image_entry(2, VK_DESCRIPTOR_TYPE_SAMPLER, sampler)};
    const VkWriteDescriptorSet make = image_entry(3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, written);
    if (made) vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.layout, 0, 1, &make);
    else vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.layout, 0, static_cast<uint32_t>(std::size(read)), read);
}

CloudFrame frame_for(const Clouds& c, uint32_t map, float eye, CloudWork work)
{
    return {.field = c.turns.fields[map], .map = c.maps[map].address, .to_light = glm::vec4(c.turns.lights[map], eye),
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

glm::vec2 cloud_map_eye(glm::vec2 eye) { return glm::round(eye / kMapPlaces) * kMapPlaces; }

namespace {
constexpr float kFiner = 1.5f, kQuarter = 1.57079632679f;      // FINER in cloud_map.slang; radians
}
glm::vec2 cloud_map_place(glm::vec3 d)
{
    const float around = std::hypot(d.x, d.z), ring = std::pow(std::atan2(around, std::max(d.y, 0.0f)) / kQuarter, kFiner);
    const float turn = around > 0 ? std::atan2(d.x, -d.z) / kQuarter : 0, side = std::round(turn), along = 2 * (turn - side);
    const glm::vec2 p = glm::vec2(along, -1) * ring;
    const int quarter = (static_cast<int>(side) + 4) & 3;
    return 0.5f + 0.5f * (quarter == 0 ? p : quarter == 1 ? glm::vec2(-p.y, p.x) : quarter == 2 ? -p : glm::vec2(p.y, -p.x));
}
glm::vec3 cloud_map_direction(glm::vec2 place)
{
    const glm::vec2 p = 2.0f * place - 1.0f, a = glm::abs(p);
    const float ring = std::max(std::max(a.x, a.y), 1e-6f);
    const float turn = a.x > a.y ? (p.x > 0 ? 1 + 0.5f * p.y / ring : -1 - 0.5f * p.y / ring) : (p.y < 0 ? 0.5f * p.x / ring : 2 - 0.5f * p.x / ring);
    const float down = kQuarter * std::pow(ring, 1 / kFiner), bearing = kQuarter * turn;
    return {std::sin(down) * std::sin(bearing), std::cos(down), -std::sin(down) * std::cos(bearing)};
}

CloudField cloud_field(const CloudSettings& s, double seconds, float north, glm::vec2 eye)
{
    // Where the wind goes to, as an azimuth of the scene. What it has carried from there to here is looked for there.
    const float towards = glm::radians(north - s.wind_from - 180.0f);
    const auto gone = static_cast<float>(static_cast<double>(s.wind) * seconds / 1000.0);
    // Where the shader has to cut the pattern of clouds so that they cover 0, 10, 20 .. 100 % of the
    // sky: its curve, measured (test_clouds curve) and turned round. The last one is thick, too.
    // Since heads eat less from flat domes (STEEP in cloud_shape.slang) the sky is up to 1.1 % less covered than asked for. A cut is also what decides
    // which clouds one sees: 0.003 more, and smoke stands on the highest cloud of the meadow at clouds=0.3.
    constexpr float kCuts[] = {0.240f, 0.334f, 0.380f, 0.415f, 0.447f, 0.477f, 0.508f, 0.543f, 0.586f, 0.646f, 0.900f};
    const float place = s.amount * 10;
    const auto low = std::min(static_cast<uint32_t>(place), 9u);
    const float cut = glm::mix(kCuts[low], kCuts[low + 1], place - static_cast<float>(low));
    return {.layer = {s.height, kCloudDepth, cut, kCloudLost},
            .offset = {-std::sin(towards) * gone + eye.x / 1000.0f, -std::cos(towards) * gone + eye.y / 1000.0f, static_cast<float>(kRising * seconds / 1000.0), s.amount}};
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
        t.last = {now.offset.x, now.offset.y};
        return {.all = true};
    }
    const float carried = glm::length(glm::vec2(now.offset.x, now.offset.y) - t.last);
    t.last = {now.offset.x, now.offset.y};
    if (t.done >= kPieces) {          // the third map is complete, and the blend has arrived at the second
        const uint32_t oldest = t.older;
        t.older = t.newer;
        t.newer = t.making;
        t.making = oldest;
        t.done = 0;
    }
    t.before = t.done;
    if (t.done == 0) {
        if (clouds_rest(t, now, to_light)) return {};
        t.fields[t.making] = now;
        t.lights[t.making] = to_light;
        const float light = kFarthestLight / std::max(moved, 1e-6f), wind = std::max(kFarthestWind / std::max(carried, 1e-6f), kFewestForWind);
        t.frames = static_cast<uint32_t>(std::clamp(std::min(light, wind), 1.0f, static_cast<float>(kCloudFrames)));
    }
    // Somebody wants other clouds: a second for each map instead of four, and for what is left of this one.
    if (t.fields[t.older].layer != now.layer || t.fields[t.newer].layer != now.layer) t.frames = std::min(t.frames, 64u);
    const uint32_t each = (kPieces + t.frames - 1) / t.frames;
    const CloudWork work = {.first = t.done, .count = std::min(each, kPieces - t.done)};
    t.done += work.count;
    return work;
}

float cloud_blend(const CloudTurns& t, uint32_t mistake)
{
    if (mistake == kBreakCloudsJump) return 1.0f;
    return static_cast<float>(t.before) / static_cast<float>(kPieces);
}

CloudField clouds_shown(const CloudTurns& t, const CloudField& now)
{
    const CloudField &older = t.fields[t.older], &newer = t.fields[t.newer];
    if (t.fresh || (older.layer == now.layer && newer.layer == now.layer)) return now;
    const float blend = cloud_blend(t);
    return {.layer = glm::mix(older.layer, newer.layer, blend), .offset = {now.offset.x, now.offset.y, now.offset.z, glm::mix(older.offset.w, newer.offset.w, blend)}};
}
// book-end: turns

bool clouds_create(Gpu& gpu, Clouds& out)
{
    constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
    if (!push_set_layout_create(gpu, kTypes, VK_SHADER_STAGE_COMPUTE_BIT, out.set_layout) ||
        !pipeline_layout_create(gpu, {&out.set_layout, 1}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(VkDeviceAddress), out.layout)) {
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
        const CloudFrame both[2] = {frame_for(c, c.turns.older, eye, {first, kBand}), frame_for(c, c.turns.newer, eye, {first, kBand})};
        if (!buffer_write(gpu, c.frames[0], both, sizeof(both)) || !gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                for (uint32_t i = 0; i < 2; ++i) march(cmd, c, c.frames[0].address + i * sizeof(CloudFrame), kBand);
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
    const CloudFrame frame = frame_for(c, c.turns.making, eye, c.work);
    buffer_write(gpu, c.frames[slot], &frame, sizeof(frame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "clouds");
    march(cmd, c, c.frames[slot].address, c.work.count);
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
                              .map = c.shades[slot].address,
                              .to_light = glm::vec4(to_light, 0),
                              .size = {kShadeSide, kShadeSide, 0, 0},
                              .work = {mistake, 0, 0, 0},
                              .land = {corner / 1000.0f, kShadeTexel / 1000.0f, 0}};
    if (!buffer_write(gpu, c.shade_frames[slot], &frame, sizeof(frame))) return false;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "cloud shadows");
    bind(cmd, c, nullptr);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, c.shade);
    const VkDeviceAddress address = c.shade_frames[slot].address;
    vkCmdPushConstants(cmd, c.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(address), &address);
    vkCmdDispatch(cmd, kShadeSide / 8, kShadeSide / 8, 1);
    compute_barrier(cmd);
    gpu_timer_end(timers, cmd, timer);
    out = {.light = glm::vec4(light, 1), .place = {corner, 1 / kShadeTexel, static_cast<float>(kShadeSide)}, .map = c.shades[slot].address};
    return true;
}
