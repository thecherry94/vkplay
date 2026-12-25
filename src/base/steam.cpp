#include "base/steam.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

// Offsets as slangc lays SteamFrame out behind an address.
static_assert(offsetof(SteamFrame, options) == 144 && offsetof(SteamFrame, cells) == 192 && offsetof(SteamFrame, environment) == 200 &&
              offsetof(SteamFrame, lights) == 256 && offsetof(SteamFrame, plumes) == 304 && sizeof(SteamFrame) == 304 + 48 * kMaxPlumes);
// One dispatch, at most three rays for each place.
static_assert(kMaxPlumes * kSteamCells * kSteamShares * kSteamTries * 3 <= kMaxPathSegmentsPerDispatch);

constexpr uint32_t kWorld = 6, kFogLight = 7, kFrame = 8;       // bindings in shaders/steam.slang
constexpr float kBillow = 0.85f, kStretch = 1.7f;    // BILLOW and STRETCH in steam_column.slang

}   // namespace

// book-begin: read-plumes
bool parse_plumes(std::string_view text, std::vector<Plume>& plumes, uint32_t& line)
{
    std::vector<Plume> out;
    for (line = 1; !text.empty(); ++line) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view rest = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        rest = rest.substr(0, rest.find('#'));
        float v[9] = {};
        size_t count = 0;
        for (size_t at; (at = rest.find_first_not_of(" \t\r,")) != std::string_view::npos;) {
            rest.remove_prefix(at);
            const std::string_view word = rest.substr(0, rest.find_first_of(" \t\r,"));
            float value = 0;
            const auto [ptr, ec] = std::from_chars(word.data(), word.data() + word.size(), value);
            if (count == 9 || ec != std::errc() || ptr != word.data() + word.size() || !(std::abs(value) <= 1e5f)) return false;
            v[count++] = value;
            rest.remove_prefix(word.size());
        }
        if (count == 0) continue;
        const Plume p = {{v[0], v[1], v[2]}, v[3], v[4], v[5], v[6], {v[7], v[8]}};
        const auto within = [](float x, float least, float most) { return x >= least && x <= most; };
        if ((count != 7 && count != 9) || out.size() == kMaxPlumes || !within(p.radius, 0.01f, 10) || !within(p.height, 0.05f, 100) || !within(p.density, 0, 1000) ||
            !within(p.speed, 0, 20) || !(glm::length(p.lean) <= 4 * p.height)) {
            return false;
        }
        out.push_back(p);
    }
    line = 0;
    plumes = std::move(out);
    return true;
}
// book-end: read-plumes

std::vector<Plume> plumes_of_model(const std::filesystem::path& model)
{
    const std::filesystem::path file = model.parent_path() / "steam.txt";
    std::error_code error;
    std::vector<uint8_t> bytes;
    if (model.empty() || !std::filesystem::is_regular_file(file, error)) return {};
    std::vector<Plume> plumes;
    uint32_t line = 0;
    if (!read_file(file, bytes) || !parse_plumes({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, plumes, line)) {
        log_warn("no steam: line {} of '{}' is not `x y z radius height density speed [lean_x lean_z]`, or there are more than {}", line, path_text(file), kMaxPlumes);
        return {};
    }
    log_info("{} plumes of steam, switched on with --set steam=1", plumes.size());
    return plumes;
}

// book-begin: steam-memory
uint32_t steam_memory(const Plume& p, glm::vec3 before, glm::vec3 now, uint32_t most)
{
    constexpr float kSameSide = 0.12f;      // radians, about 7 degrees
    const glm::vec3 middle = p.base + 0.4f * glm::vec3(p.lean.x, p.height, p.lean.y), a = middle - before, b = middle - now;
    const float turned = std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b));     // per frame
    if (!(turned * static_cast<float>(most) > kSameSide)) return most;
    return static_cast<uint32_t>(std::max(kSameSide / turned, 4.0f));
}
// book-end: steam-memory

// book-begin: steam-turns
std::vector<uint32_t> steam_turns(std::span<const Plume> plumes, const ViewRays& view, uint32_t frame, bool all, uint32_t mistake)
{
    const Frustum frustum = frustum_from(view);
    std::vector<uint32_t> turns, others;
    for (uint32_t i = 0; i < std::min<size_t>(plumes.size(), kMaxPlumes); ++i) {
        const Plume& p = plumes[i];
        // At the top it is three times as wide and sways by as much again, and the wind leans it over.
        const glm::vec3 around = glm::vec3(4 * p.radius, 0, 4 * p.radius) + glm::abs(glm::vec3(p.lean.x, 0, p.lean.y));
        const bool seen = frustum_sees_box(frustum, p.base - around, p.base + around + glm::vec3(0, p.height, 0));
        (all || seen ? turns : others).push_back(i);
    }
    if (!others.empty() && mistake != kBreakSteamAsleep) turns.push_back(others[frame % others.size()]);
    return turns;
}
// book-end: steam-turns

void steam_remember(SteamPast& past, const SteamFrame& frame, const AirLit& lit)
{
    for (uint32_t i = 0; i < steam_turns(frame); ++i) {
        const uint32_t plume = frame.options.y >> (3 * i) & 7;
        past.camera[plume] = glm::vec3(frame.view.camera);
        past.lit[plume] = lit;
    }
}

SteamFrame steam_frame(const SteamSettings& s, const std::vector<Plume>& plumes, const FogSettings& fog_settings, const ViewRays& view, const PathLight& light,
                       const PathScene& scene, uint32_t frame, const SteamPast* before, double clock)
{
    const FogSettings fog = fog_settings_checked(fog_settings);
    const AirLit lit = air_lit(fog, light, scene);
    const auto within = [](float x, float least, float most) { return std::isfinite(x) ? std::clamp(x, least, most) : least; };
    const uint32_t count = static_cast<uint32_t>(std::min<size_t>(plumes.size(), kMaxPlumes));
    SteamFrame out = {
        .view = view,
        .light = light,
        .fog = {fog.density, 1.0f / fog.height, fog.forward, before ? 1.0f : 0.0f},
        .options = {frame, 0, count, fog.mistake},          // y: below
        .vertices = scene.vertices,
        .indices = scene.indices,
        .instances = scene.instances,
        .materials = scene.materials,
        .environment = scene.environment,
        .lights = scene.lights,
    };
    out.lights.candidates = scene.lights.count > 0 ? fog.lamps : 0;
    for (uint32_t i = 0; i < count; ++i) {
        const Plume& p = plumes[i];
        // In double, and turned over where the noise repeats: days on the
        // clock are as good as seconds.
        uint32_t most = std::clamp(s.frames, 1u, 1024u);
        if (before && fog.mistake != kBreakOldLight) most = air_memory(before->lit[i], lit, most, fog.mistake);
        if (before && most > 1 && fog.mistake != kBreakSteamOldSide) most = steam_memory(p, before->camera[i], glm::vec3(view.camera), most);
        const double risen = fog.mistake == kBreakSteamStands ? 0 : std::fmod(p.speed * clock / (double{kStretch} * (kBillow * p.radius)), 256.0);
        out.plumes[i] = {glm::vec4(p.base, p.radius),
                         {p.height, p.density * within(s.amount, 0.0f, 10.0f), static_cast<float>(risen), within(s.billows, 0.0f, 1.0f)},
                         {p.lean, static_cast<float>(most), 0.0f}};
    }
    const std::vector<uint32_t> turns = steam_turns(plumes, view, frame, before == nullptr, fog.mistake);
    for (size_t i = 0; i < turns.size(); ++i) out.options.y |= turns[i] << (3 * i);
    out.options.y |= static_cast<uint32_t>(turns.size()) << 24;
    return out;
}

bool steam_create(Gpu& gpu, VkDescriptorSetLayout textures, Steam& out)
{
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = kWorld, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = kFogLight, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        pass_frame_binding(kFrame),
    };
    if (!gbuffer_set_layout_create(gpu, out.set_layout, bindings) ||
        !pass_layout_create(gpu, textures, out.set_layout, 0, out.layout)) {
        return false;
    }
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(SteamFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    return buffer_create(gpu, sizeof(glm::vec4) * kSteamStored, usage, false, out.cells) &&
           compute_pipeline_create(gpu, "steam.spv", "cs_steam_light", out.layout, out.shine) &&
           compute_pipeline_create(gpu, "steam.spv", "cs_steam_remember", out.layout, out.remember) &&
           compute_pipeline_create(gpu, "steam.spv", "cs_steam", out.layout, out.mix);
}

void steam_destroy(Gpu& gpu, Steam& steam)
{
    for (GpuBuffer& frame : steam.frames) buffer_destroy(gpu, frame);
    buffer_destroy(gpu, steam.cells);
    for (VkPipeline pipeline : {steam.shine, steam.remember, steam.mix}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (steam.layout) vkDestroyPipelineLayout(gpu.device, steam.layout, nullptr);
    if (steam.set_layout) vkDestroyDescriptorSetLayout(gpu.device, steam.set_layout, nullptr);
    steam = {};
}

// book-begin: draw-steam
void steam_trace(Gpu& gpu, Steam& steam, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                 const GpuImage& hdr, const ViewRays& view, const PathLight& light, uint32_t frame, double clock,
                 const std::vector<Plume>& plumes, const SteamSettings& settings, const FogSettings& air)
{
    if (plumes.empty() || !(settings.amount > 0.0f) || !steam.cells.buffer) return;
    SteamFrame data = steam_frame(settings, plumes, air, view, light, scene, frame, !steam.fresh && frame > 0 ? &steam.past : nullptr, clock);
    data.cells = buffer_address(gpu, steam.cells);
    buffer_write(gpu, steam.frames[slot], &data, sizeof(data));
    steam.traced = steam_turns(data);
    steam.drawn = data.options.z;
    steam.fresh = false;
    steam_remember(steam.past, data, air_lit(fog_settings_checked(air), light, scene));

    const VkWriteDescriptorSetAccelerationStructureKHR tlas = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &scene.tlas,
    };
    const VkWriteDescriptorSet world = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &tlas,
        .dstBinding = kWorld,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, steam.layout, 0, 1, &scene.textures, 0, nullptr);
    gbuffer_push(cmd, steam.layout, 1, gbuffer, hdr, {&world, 1});
    pass_frame_push(cmd, steam.layout, kFrame, steam.frames[slot], sizeof(SteamFrame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "steam light");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, steam.shine);
    vkCmdDispatch(cmd, steam.traced * kSteamCells * kSteamShares / 64, 1, 1);
    gpu_timer_end(timers, cmd, timer);
}

void steam_draw(Steam& steam, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& hdr, const GpuImage* fog_light)
{
    const uint32_t traced = std::exchange(steam.traced, 0);
    if (std::exchange(steam.drawn, 0) == 0) return;
    gbuffer_push(cmd, steam.layout, 1, gbuffer, hdr);
    // Something must be bound even if there is no fog and nobody reads it.
    pass_images_push(cmd, steam.layout, std::initializer_list<PassImage>{{kFogLight, fog_light ? fog_light : &hdr}});
    pass_frame_push(cmd, steam.layout, kFrame, steam.frames[slot], sizeof(SteamFrame));
    const uint32_t timer = gpu_timer_begin(timers, cmd, "steam");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, steam.remember);
    vkCmdDispatch(cmd, traced * kSteamCells / 64, 1, 1);
    compute_barrier(cmd);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, steam.mix);
    vkCmdDispatch(cmd, (hdr.extent.width + 7) / 8, (hdr.extent.height + 7) / 8, 1);
    compute_barrier(cmd);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: draw-steam
