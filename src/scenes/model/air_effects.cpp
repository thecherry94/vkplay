#include "scenes/model/air_effects.h"

#include "scenes/model/model_settings.h"
#include "scenes/model/opening.h"

#include "base/log.h"
#include "base/vk_util.h"
#include "base/wind.h"

#include <cmath>
#include <utility>

constexpr uint32_t kBreakFlamesMissTheHour = 434;   // a deliberate mistake: they are shown with the exposure somebody chose, without that of the hour

bool air_create(Gpu& gpu, VkDescriptorSetLayout textures, const std::filesystem::path& model, AirEffects& out)
{
    out.plumes = plumes_of_model(model);
    return fog_create(gpu, textures, out.fog) && steam_create(gpu, textures, out.steam) && rain_create(gpu, textures, out.rain) &&
           particles_create(gpu, textures, kHdrFormat, particles_of_model(model), out.particles);
}

void air_take(AirEffects& air, Weather weather, std::span<const PaneShape> panes, std::span<const GpuInstance> moving, uint32_t mistake)
{
    air.rain_map = std::move(weather.map);
    air.drips = std::move(weather.drips);
    plumes_find_wind(air.plumes, air.rain_map);
    air.rained_panes = rained_panes(panes, moving, air.rain_map, mistake);
}

void air_destroy(Gpu& gpu, AirEffects& air)
{
    fog_destroy(gpu, air.fog);
    steam_destroy(gpu, air.steam);
    particles_destroy(gpu, air.particles);
    rain_destroy(gpu, air.rain);
    pane_drops_destroy(gpu, air.pane_drops);
}

void air_forget_size(Gpu& gpu, AirEffects& air)
{
    rings_forget_size(gpu, air.rain);
    pane_drops_forget_size(gpu, air.pane_drops);
}

bool can_rain(const AirEffects& air) { return !air.no_memory_for_rain && !air.rain_map.squares.empty(); }
bool rains(const AirEffects& air, const ModelSettings& settings) { return settings.rain > 0.0f && can_rain(air); }
bool steams(const AirEffects& air, const ModelSettings& settings) { return !air.plumes.empty() && settings.steam.amount > 0.0f; }
bool burns(const AirEffects& air, const ModelSettings& settings) { return settings.particles && !air.particles.lines.empty(); }
float wetness(const AirEffects& air, const ModelSettings& settings) { return can_rain(air) ? settings.wetness() : 0.0f; }

RainData rain_on_surfaces(const AirEffects& air, const ModelSettings& settings, double clock, bool rings_after)
{
    const float rings = rains(air, settings) && settings.rings != 0 && !rings_after ? settings.rain : 0.0f, wet = wetness(air, settings);
    return rings > 0.0f || wet > 0.0f || air.rain.squares.buffer ? rain_data(air.rain, rings, clock, static_cast<uint32_t>(settings.mistake), wet) : RainData{};
}

void rain_on_panes(Gpu& gpu, AirEffects& air, ModelSettings& settings, VkDescriptorSetLayout textures)
{
    if (!rains(air, settings) || !settings.pane_drops || air.rained_panes.empty()) return;
    settings.pane_drops = pane_drops_create(gpu, textures, std::exchange(air.rained_panes, {}), air.pane_drops);
}

void rain_prepare(Gpu& gpu, AirEffects& air, ModelSettings& settings, VkDescriptorSetLayout textures, bool only_the_map)
{
    if ((only_the_map || rains(air, settings) || wetness(air, settings) > 0.0f) && !air.rain.cells.buffer) air.no_memory_for_rain = !rain_upload(gpu, air.rain_map, air.rain);
    rain_on_panes(gpu, air, settings, textures);
}

bool flicker(AirEffects& air, const ModelSettings& settings, double clock, VkCommandBuffer cmd, const GpuBuffer& materials, const GpuBuffer& lamps)
{
    if (air.flickers.empty() && air.flame_lamps == 0) return false;
    const ParticleLines& lines = air.particles.lines;
    const bool on = burns(air, settings), changed = flicker_record(air.flickers, lines, clock, on, settings.fire, cmd, materials);
    if (air.flame_lamps > 0) flame_lamps_record(lines, clock, on, settings.fire, cmd, lamps, air.flame_lamps);
    air.switched_lamp = switched_lamp(air.flickers, lines);
    return changed || (on && settings.hold < 0.0f);
}

// book-begin: fog
static FogSettings fog_now(const AirEffects& air, const ThisFrame& now, const ModelSettings& settings, bool small_groups)
{
    FogSettings fog = settings.fog;
    fog.mistake = now.mistake;
    fog.small_groups = small_groups;
    if (!settings.choose_lights) fog.lamps = 0;
    fog.switched = air.switched_lamp;
    return fog;
}

static RainData rain_falling(const AirEffects& air, const ThisFrame& now, const ModelSettings& settings)
{
    RainData rain = rain_data(air.rain, settings.rain, now.clock, now.mistake);
    rain.parts = (settings.streaks ? kStreaks : 0) | (settings.splashes ? kSplashes : 0) | (settings.drips && !air.drips.empty() ? kDrips : 0);
    return rain;
}

void air_trace(Gpu& gpu, AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& hdr, const ModelSettings& settings, bool small_groups)
{
    if (!now.air_shows) return;
    const SceneFrame& f = now.frame;
    const glm::vec2 gusts = settings.wind ? air.particles.lines.wind : glm::vec2(0);
    const FogSettings fog = fog_now(air, now, settings, small_groups);
    const bool raining = rains(air, settings);
    if (steams(air, settings)) {
        SteamSettings steam = settings.steam;
        if (!raining) steam.amount *= now.steam;       // air in which it rains takes up nothing
        steam_trace(gpu, air.steam, f.cmd, f.slot, f.timers, now.scene, gbuffer, hdr, now.view, now.light, now.number, now.clock,
                    settings.wind ? plumes_blown(air.plumes, gusts, now.clock, now.mistake) : air.plumes, steam, fog);
    }
    if (burns(air, settings)) {
        ParticleSettings fire = settings.fire;
        fire.wind = settings.wind;
        fire.mistake = now.mistake;
        fire.exposure = std::exp2(now.mistake == kBreakFlamesMissTheHour ? now.stops - (now.exposure - settings.exposure) : now.stops);
        particles_trace(gpu, air.particles, f.cmd, f.slot, f.timers, now.scene, gbuffer, now.whole, now.output.view_proj, now.view, now.clock, now.mirrors, fire);
    }
    if (raining) {
        const glm::vec3 eye = now.output.camera_position;
        rain_trace(gpu, air.rain, f.cmd, f.slot, f.timers, now.scene, gbuffer, hdr, now.whole, now.light, settings.choose_lights ? settings.fog.lamps : 0,
                   rain_falling(air, now, settings), settings.drips ? drips_near(air.drips, eye, now.whole.ahead) : DripsNear(),
                   settings.wind ? rain_leans(wind_at(gusts, now.clock, eye.z), now.mistake) : RainFrame().leans);
    }
    fog_trace(gpu, air.fog, f.cmd, f.slot, f.timers, now.scene, gbuffer, hdr, now.view, now.light, now.number, fog);
}

void air_add_fog(AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& hdr)
{
    if (!now.air_shows) return;
    const SceneFrame& f = now.frame;
    fog_draw(air.fog, f.cmd, f.slot, f.timers, gbuffer, hdr);
    steam_draw(air.steam, f.cmd, f.slot, f.timers, gbuffer, hdr, air.fog.light);
}
// book-end: fog

// book-begin: rain
// Rings on puddles, drops on panes, and streaks in front of it all.
static void lay_rain_over(Gpu& gpu, AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& picture, ModelSettings& settings,
                          std::span<const GpuInstance> moving)
{
    const SceneFrame& o = now.output;
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    image_barrier(o.cmd, picture.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, kLightReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, compute, both);
    const RainData rain = rain_falling(air, now, settings);
    if (now.rings_after && !rings_draw(gpu, air.rain, o.cmd, o.slot, o.timers, gbuffer, picture, now.mirrors, now.whole, now.view, rain)) {
        log_warn("no memory for rings on the water, doing without");
        settings.rings = 0;
    }
    if (settings.pane_drops && !pane_drops_draw(gpu, air.pane_drops, o.cmd, o.slot, o.timers, gbuffer, picture, now.whole, o.view_proj, moving, rain)) {
        log_warn("no memory for drops on panes, doing without");
        settings.pane_drops = false;
    }
    rain_draw(air.rain, o.cmd, o.slot, o.timers, gbuffer, picture);
    image_barrier(o.cmd, picture.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute, both, kLightReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}
// book-end: rain

void air_lay_over(Gpu& gpu, AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& picture, ModelSettings& settings,
                  std::span<const GpuInstance> moving)
{
    if (!now.air_shows) return;
    const SceneFrame& o = now.output;
    if (burns(air, settings)) particles_draw(air.particles, o.cmd, o.slot, o.timers, gbuffer, picture, now.mirrors, now.scene, kLightReaders);
    const bool any_of_it = settings.streaks || settings.splashes || settings.drips || now.rings_after || settings.pane_drops;
    if (rains(air, settings) && any_of_it) lay_rain_over(gpu, air, now, gbuffer, picture, settings, moving);
}
