#include "base/water.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/model.h"
#include "base/pipeline.h"
#include "base/text_lines.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace {

// Offsets as slangc lays Water out (water.slang).
static_assert(offsetof(WaterData, level) == 16 && offsetof(WaterData, fall) == 32 && offsetof(WaterData, clearness) == 48 && offsetof(WaterData, rings) == 64 &&
              offsetof(WaterData, swell) == 256 && offsetof(WaterData, churn) == 352 && offsetof(WaterData, slopes) == 416 && sizeof(WaterData) == 432);

// Must match Push in shaders/water_light.slang.
struct Push {
    VkDeviceAddress water, net;
    glm::vec4 to_sun;
    uint32_t cells_x, cells_z;
    uint32_t mistake;
};
constexpr VkShaderStageFlags kStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

constexpr double kTurn = 2 * std::numbers::pi;

}   // namespace

// book-begin: parse-pool
bool parse_pool(std::string_view text, Pool& pool, uint32_t& line)
{
    Pool out;
    bool found = false;
    const bool ok = each_line(text, line, [&](std::string_view rest) {
        const std::string_view name = next_word(rest);
        float v[6] = {};
        size_t count = 0;
        if (name.empty()) return true;
        if (!next_numbers(rest, 1e4f, v, count)) return false;
        if (name == "pool" && count == 6 && !found) {
            out.rect = {v[0], v[1], v[2], v[3]};
            out.level = v[4];
            out.bottom = v[5];
            found = true;
            return within(v[2] - v[0], 0.1f, 8000) && within(v[3] - v[1], 0.1f, 8000) && within(v[4] - v[5], 0.01f, 100);
        }
        if (name == "wind" && count == 3) {
            out.wind = {v[0], v[1], v[2]};
            return within(v[0], 0.1f, 25) && within(v[1], -360, 360) && within(v[2], 10, 10000);
        }
        if (name == "body" && count == 3) {
            out.body = {v[0], v[1], v[2]};
            return within(v[0], 0, 1) && within(v[1], 0, 1) && within(v[2], 0, 1);
        }
        if ((name == "depths" || name == "edge") && count == 4) {
            (name == "edge" ? out.edge : out.depths) = {v[0], v[1], v[2], v[3]};
            return within(v[2], 1, 10000) && within(v[3], 1, 10000);
        }
        if (name == "fall" && count == 5) {
            out.fall = {v[0], v[1]};
            out.strength = v[2];
            out.foam = v[3];
            out.from = v[4];
            return within(v[2], 0, 10) && within(v[3], 0.001f, 10);
        }
        out.swell = v[0];
        return name == "swell" && count == 1 && within(v[0], 0, 0.2f);
    });
    if (!ok || !found) return false;
    const glm::vec2 corner(out.rect.x, out.rect.y), other(out.rect.z, out.rect.w);
    if (out.strength > 0 && (glm::any(glm::lessThan(out.fall, corner)) || glm::any(glm::greaterThan(out.fall, other)))) return false;
    pool = out;
    return true;
}
// book-end: parse-pool

std::optional<Pool> pool_of_model(const std::filesystem::path& model)
{
    std::string text;
    if (!text_beside(model, "water.txt", text)) return {};
    Pool pool;
    uint32_t line = 0;
    if (!parse_pool(text, pool, line)) {
        log_warn("the water lies still: line {} of water.txt beside the model is not `pool x0 z0 x1 z1 level bottom`, `fall x z strength foam from` or `swell slope`", line);
        return {};
    }
    return pool;
}

const MaterialData* water_in_pool(const ModelData& data, const Pool& pool)
{
    const glm::vec3 inside = {(pool.rect.x + pool.rect.z) * 0.5f, pool.level - 0.005f, (pool.rect.y + pool.rect.w) * 0.5f};
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        if (!(data.materials[p.material].clear > 0)) continue;
        glm::vec3 lo, hi;
        world_box(instance.world, p.min, p.max, lo, hi);
        if (glm::all(glm::lessThanEqual(lo, inside)) && glm::all(glm::greaterThanEqual(hi, inside)) && std::abs(hi.y - pool.level) < 0.002f) return &data.materials[p.material];
    }
    log_warn("there is no water in the pool: no clear body has its upper side at the level that water.txt names, {} m", pool.level);
    return nullptr;
}

uint32_t mark_pool(const Pool& pool, std::span<ModelDraw> draws)
{
    const auto is_pool = [&](const ModelDraw& d) {
        return d.clear && std::abs(d.max.y - pool.level) < 0.002f && d.min.x < pool.rect.z && d.max.x > pool.rect.x && d.min.z < pool.rect.w && d.max.z > pool.rect.y;
    };
    const auto first = std::ranges::find_if(draws, is_pool);
    if (first == draws.end()) return 0;
    const uint32_t material = first->material;
    if (std::ranges::any_of(draws, [&](const ModelDraw& d) { return d.clear && is_pool(d) != (d.material == material); })) return 0;
    for (ModelDraw& d : draws) {
        d.pool = is_pool(d);
        d.clear = d.clear && !d.pool;
    }
    return material + 1;
}

// book-begin: wave-speed
double wave_speed(double per_metre, double depth)
{
    constexpr double kGravity = 9.81, kTension = 7.3e-5;     // the second: surface tension of water by its density
    return std::sqrt((kGravity * per_metre + kTension * per_metre * per_metre * per_metre) * std::tanh(per_metre * depth));
}
// book-end: wave-speed

// book-begin: water-at
WaterData water_at(const Pool& pool, const MaterialData& material, double clock, bool waves)
{
    WaterData w;
    w.rect = pool.rect;
    w.level = {pool.level, pool.bottom, waves ? 1.0f : 0.0f, 0};
    w.fall = {pool.fall, pool.strength, pool.foam};
    w.clearness = {glm::vec3(material.base_color), material.clear > 0 ? material.clear : 1.333f};
    w.churn = {std::fmod(std::max(clock, 0.0), 2700.0), pool.from, 0, 0};         // 3000 lives of the foam
    if (pool.wind.speed > 0) {
        const glm::vec2 to = blows_to(pool.wind), drift = to * static_cast<float>(std::fmod(0.35 * pool.wind.speed * clock, 1e5));
        w.lake = {1, 0, drift};
        w.wind = {to, 1 / kWaveMapSize[0], 1 / kWaveMapSize[1]};
        const double high = 0.0016 * std::sqrt(9.81 * pool.wind.fetch) * pool.wind.speed / 9.81;      // of the waves, by JONSWAP
        w.surf = {static_cast<float>(std::fmod(std::max(clock, 0.0), kWavesRepeat)), waves ? static_cast<float>(0.3 * high) : 0.0f};
        w.body = {pool.body, 1.4e-6f};          // the sun is a quarter of a degree wide to each side, and a facet has to lean by half of that
    }
    const double depth = pool.level - pool.bottom;
    const auto phase = [&](double per_metre, double start) {
        return static_cast<float>(std::remainder(start - std::fmod(wave_speed(per_metre, depth) * clock, kTurn), kTurn));
    };
    for (uint32_t i = 0; i < kRings; ++i) {
        // From 16 cm down to 1.3 cm, no two of them in a simple proportion. Longest first: those get to the walls.
        const double length = 0.16 * std::pow(0.013 / 0.16, i / double(kRings - 1)) * (1 + 0.07 * std::sin(2.4 * i)), per_metre = kTurn / length;
        // Close by they are about as steep as each other. The longest carry most of the water, but lean little.
        const double steep = 0.055 * std::min(1.0, length / 0.05) * std::sqrt(std::min(1.0, 0.09 / length));
        // Short ones die soon: what rubs in a wave grows with the square of its number per metre.
        const double reach = std::min(4.0, 0.35 * std::pow(length / 0.02, 1.5));
        w.rings[i] = {per_metre, steep, phase(per_metre, 2.39996 * i * i), 1 / reach};
    }
    for (uint32_t i = 0; i < kSwell; ++i) {
        const double length = 0.55 * std::pow(0.72, i), per_metre = kTurn / length, towards = 0.7 + 2.39996 * i;
        w.swell[i] = {per_metre * std::cos(towards), per_metre * std::sin(towards), pool.swell / std::sqrt(kSwell / 2.0), phase(per_metre, 1.7 * i)};
    }
    return w;
}
// book-end: water-at

// book-begin: water-point
WaterPoint water_point(const WaterData& w, glm::vec2 at, float size)
{
    const auto carries = [&](float per_metre) { return std::clamp(2.0f - per_metre * size / 3.14159265f, 0.0f, 1.0f); };
    WaterPoint p = {};
    if (!(w.level.z > 0)) return p;
    const auto rings = [&](glm::vec2 from, float share, uint32_t count) {
        const glm::vec2 off = at - from;
        const float r = std::sqrt(glm::dot(off, off) + 0.03f * 0.03f), spread = share * std::sqrt(0.05f / r);
        for (uint32_t i = 0; i < count; ++i) {
            const glm::vec4 ring = w.rings[i];
            const float steep = ring.y * spread * std::exp(-r * ring.w) * carries(ring.x);
            p.height += steep / ring.x * std::cos(ring.x * r + ring.z);
            p.slope -= off / r * (steep * std::sin(ring.x * r + ring.z));
        }
    };
    const glm::vec2 from(w.fall);
    if (w.fall.z > 0) {
        rings(from, w.fall.z, kRings);
        for (const glm::vec2 image : {glm::vec2(2 * w.rect.x - from.x, from.y), glm::vec2(2 * w.rect.z - from.x, from.y), glm::vec2(from.x, 2 * w.rect.y - from.y),
                                      glm::vec2(from.x, 2 * w.rect.w - from.y)}) {
            rings(image, 0.7f * w.fall.z, kRings / 2);
        }
    }
    for (const glm::vec4& s : w.swell) {
        const glm::vec2 way(s);
        const float angle = glm::dot(way, at) + s.w, steep = s.z / std::max(glm::length(way), 1e-3f);
        p.height += steep * std::cos(angle);
        p.slope -= way * (steep * std::sin(angle));
    }
    return p;
}
// book-end: water-point

// book-begin: afloat
glm::mat4 afloat(const WaterData& w, const glm::mat4& world)
{
    const glm::vec3 at(world[3]);
    const float above = at.y - w.level.x;
    if (!(w.level.z > 0) || !(above > -kFloats && above < kFloats) || at.x < w.rect.x || at.z < w.rect.y || at.x > w.rect.z || at.z > w.rect.w) return world;
    const float share = 1 - glm::smoothstep(0.4f * kFloats, kFloats, above);
    const WaterPoint p = water_point(w, {at.x, at.z}, 0.03f);
    // The surface's own axes take the place of the level ones; the thing is turned about where it lies.
    const glm::vec3 up = glm::normalize(glm::vec3(-p.slope.x * share, 1, -p.slope.y * share)), x = glm::normalize(glm::vec3(up.y, -up.x, 0)), z = glm::cross(x, up);
    const glm::mat3 turn(x, up, z);
    glm::mat4 now = glm::mat4(turn * glm::mat3(world));
    now[3] = glm::vec4(at + glm::vec3(0, p.height * share, 0), 1);
    return now;
}
// book-end: afloat

bool water_create(Gpu& gpu, TextureTable& table, Water& out)
{
    if (!pipeline_layout_create(gpu, {}, kStages, sizeof(Push), out.layout) ||
        !graphics_pipeline_create(gpu, {.shader_file = "water_light.spv", .vertex_entry = "vs_light", .fragment_entry = "fs_light", .color_format = VK_FORMAT_R16G16B16A16_SFLOAT,
                                        .cull = VK_CULL_MODE_NONE, .adds = true, .layout = out.layout}, out.draw) ||
        !compute_pipeline_create(gpu, "water_light.spv", "cs_net", out.layout, out.corners) ||
        !buffer_create(gpu, sizeof(glm::vec4) * (kPatternCells.x + 1) * (kPatternCells.y + 1), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false, out.net) ||
        !image_create(gpu, {.extent = kPatternSize, .format = VK_FORMAT_R16G16B16A16_SFLOAT,
                            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, out.pattern) ||
        !picture_sampler_create(gpu, out.sampler)) {
        return false;
    }
    out.number = texture_table_add(gpu, table, out.pattern.view, out.sampler);
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(WaterData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, frame)) return false;
    }
    return out.number != UINT32_MAX;
}

void water_destroy(Gpu& gpu, Water& water)
{
    for (GpuBuffer& frame : water.frames) buffer_destroy(gpu, frame);
    buffer_destroy(gpu, water.net);
    image_destroy(gpu, water.pattern);
    if (water.sampler) vkDestroySampler(gpu.device, water.sampler, nullptr);
    for (VkPipeline pipeline : {water.draw, water.corners}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (water.layout) vkDestroyPipelineLayout(gpu.device, water.layout, nullptr);
    water = {};
}

VkDeviceAddress water_draw(Gpu& gpu, Water& water, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, WaterData data, glm::vec4 to_sun, bool sun, uint32_t mistake)
{
    data.level.w = static_cast<float>(water.number);
    buffer_write(gpu, water.frames[slot], &data, sizeof(data));
    const VkDeviceAddress address = water.frames[slot].address;
    if (!sun && !water.fresh) return address;       // whoever has no sun asks for no pattern

    const uint32_t timer = gpu_timer_begin(timers, cmd, "water");
    constexpr VkPipelineStageFlags2 kReaders = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    const Push push = {address, water.net.address, to_sun, kPatternCells.x, kPatternCells.y, mistake};
    vkCmdPushConstants(cmd, water.layout, kStages, 0, sizeof(push), &push);
    if (sun) {
        // The frame before may still be reading the net.
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, water.corners);
        vkCmdDispatch(cmd, (kPatternCells.x + 8) / 8, (kPatternCells.y + 8) / 8, 1);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    }
    image_barrier(cmd, water.pattern.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, kReaders, 0,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT);
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = water.pattern.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, kPatternSize},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &rendering);
    if (sun) {
        set_viewport_scissor(cmd, kPatternSize);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, water.draw);
        vkCmdDraw(cmd, 6 * kPatternCells.x * kPatternCells.y, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    image_barrier(cmd, water.pattern.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, kReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gpu_timer_end(timers, cmd, timer);
    water.fresh = false;
    return address;
}
