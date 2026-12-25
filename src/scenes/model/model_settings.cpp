#include "scenes/model/model_settings.h"

#include "base/light_list.h"
#include "base/pathtracer.h"
#include "base/upscaler.h"

#include <algorithm>
#include <cmath>

namespace {

// A setting typed as text to a whole number within limits, whatever it was.
int whole(float value, int least, int most)
{
    if (!(value > static_cast<float>(least))) return least;
    return value < static_cast<float>(most) ? static_cast<int>(value) : most;
}

// What is no number at all becomes the least.
float within(float value, float least, float most)
{
    return value > least ? std::min(value, most) : least;
}

// The settings of renderer 2.
bool set_realtime(ModelSettings& s, std::string_view name, float value)
{
    const auto count = [&](int least, uint32_t most) { return static_cast<uint32_t>(whole(value, least, static_cast<int>(most))); };
    if (name == "rt_bounces") s.realtime.bounces = count(1, kMaxRealtimeBounces);
    else if (name == "rt_metal_bounces") s.realtime.more_for_metal = count(0, kMaxMoreForMetal);
    else if (name == "rt_sky_ray") s.realtime.sky_ray = value != 0.0f;
    else if (name == "rt_mirrors") s.realtime.mirrors = value != 0.0f;
    else if (name == "rt_mirror_blur") s.realtime.mirror_blur = count(0, 64);
    else if (name == "rt_later_sky") s.realtime.later_sky_rays = value != 0.0f;
    else if (name == "rt_light_candidates") s.realtime.light_candidates = count(0, kMaxLightCandidates);
    else if (name == "rt_later_candidates") s.realtime.later_candidates = count(0, kMaxLightCandidates);
    else if (name == "rt_clamp") s.realtime.most_light = value > 0.0f ? value : 0.0f;
    else if (name == "rt_sum") s.add_up = value != 0.0f;
    else if (name == "moving_shadows") s.moving_shadows = value != 0.0f;
    else if (name == "moving_frames") s.shadows.most_frames = count(1, kMaxShadowFrames);
    else if (name == "moving_passes") s.shadows.passes = count(0, kMaxShadowPasses);
    else if (name == "moving_softness") s.shadows.softness = value;
    else if (name == "denoise") s.denoise = value != 0.0f;
    else if (name == "denoise_steps") s.denoiser.stages = count(0, kAllDenoiseStages);
    else if (name == "denoise_frames") s.denoiser.most_frames = count(1, kMaxDenoiserFrames);
    else if (name == "denoise_passes") s.denoiser.passes = count(0, kMaxFilterPasses);
    else if (name == "denoise_difference") s.denoiser.difference = value;
    else if (name == "denoise_old_light") s.denoiser.old_light = value;
    else return false;
    return true;
}

}   // namespace

bool model_setting_set(ModelSettings& s, std::string_view name, float value)
{
    if (name == "exposure") s.exposure = value;
    else if (name == "auto_exposure") s.auto_exposure = value != 0.0f;
    else if (name == "exposure_strength") s.metering.strength = value;
    else if (name == "bloom") s.bloom.share = value > 0.0f ? std::min(value, 1.0f) : 0.0f;
    else if (name == "bloom_width") s.bloom.width = value;
    else if (name == "fog") s.fog.density = within(value, 0.0f, 10.0f);
    else if (name == "rain") s.rain = value > 0.0f ? std::min(value, 1.0f) : 0.0f;
    else if (name == "rings") s.rings = whole(value, 0, 2);
    else if (name == "wet") s.wet = value >= 0.0f ? std::min(value, 1.0f) : -1.0f;
    else if (name == "streaks") s.streaks = value != 0.0f;
    else if (name == "splashes") s.splashes = value != 0.0f;
    else if (name == "drips") s.drips = value != 0.0f;
    else if (name == "pane_drops") s.pane_drops = value != 0.0f;
    else if (name == "waves") s.waves = value != 0.0f;
    else if (name == "sun_by_chance") s.sun_by_chance = value != 0.0f;
    else if (name == "steam") s.steam.amount = within(value, 0.0f, 10.0f);
    else if (name == "particles") s.particles = value != 0.0f;
    else if (name == "breeze") s.breeze = value > 0.0f ? std::min(value, 2.0f) : 0.0f;
    else if (name == "wind") s.wind = value != 0.0f;
    else if (name == "flames") s.fire.flames = value != 0.0f;
    else if (name == "glow") s.fire.glow = value >= 0.0f ? std::min(value, 10.0f) : -1.0f;
    else if (name == "sparks") s.fire.sparks = value != 0.0f;
    else if (name == "fog_height") s.fog.height = value;
    else if (name == "fog_forward") s.fog.forward = value;
    else if (name == "fog_lamps") s.fog.lamps = static_cast<uint32_t>(whole(value, 0, static_cast<int>(kMaxLightCandidates)));
    else if (name == "fog_frames") s.fog.frames = static_cast<uint32_t>(whole(value, 1, static_cast<int>(kMaxFogFrames)));
    else if (name == "fog_passes") s.fog.passes = static_cast<uint32_t>(whole(value, 0, static_cast<int>(kMaxFogPasses)));
    else if (name == "tonemapper") s.tonemapper = whole(value, 0, 3);
    else if (name == "view") s.view = whole(value, 0, kLastView);
    else if (name == "culling") s.culling = value != 0.0f;
    else if (name == "depth_first") s.depth_first = value != 0.0f;
    else if (name == "view_rays") s.view_rays = value != 0.0f;
    else if (name == "animate") s.speed = value > 0.0f ? std::min(value, 100.0f) : 0.0f;
    else if (name == "time") s.hold = value >= 0.0f ? std::min(value, 1e6f) : -1.0f;
    else if (name == "bend_unseen") s.bend_unseen = value != 0.0f;
    else if (name == "refits") s.refits = static_cast<uint32_t>(std::clamp(value, 0.0f, 100000.0f));
    else if (name == "animation") s.animation = value >= 0.0f && value < 1e6f ? static_cast<uint32_t>(value) : kAllAnimations;
    else if (name == "people") s.people = value != 0.0f;
    else if (name == "copies") s.copies = static_cast<uint32_t>(whole(value, 1, 1 << 20));
    else if (name == "share_triangles") s.share_triangles = static_cast<ShareTriangles>(whole(value, 0, 3));
    else if (name == "compress_textures") s.compress_textures = value != 0.0f;
    else if (name == "impatient") s.impatient = value != 0.0f;
    else if (name == "sun_azimuth") s.sun_azimuth = value;
    else if (name == "sun_elevation") s.sun_elevation = value;
    else if (name == "sun_strength") s.sun_strength = value;
    else if (name == "sun_size") s.sun_size = within(value, 0.0f, 90.0f);
    else if (name == "shadow_rays") s.shadow_rays = whole(value, 1, kMaxShadowRays);
    else if (name == "sky") s.sky = value > 0.0f ? value : 0.0f;
    else if (name == "night") s.night = value != 0.0f;
    else if (name == "clouds") s.night_sky.clouds = value;
    else if (name == "city") s.night_sky.city = value;
    else if (name == "city_azimuth") s.night_sky.city_azimuth = value;
    else if (name == "stars") s.night_sky.stars = value;
    else if (name == "land") s.night_sky.land = value != 0.0f;
    else if (name == "moon") s.moon = value;
    else if (name == "time_of_day") s.time_of_day = value >= 0.0f && std::isfinite(value) ? std::fmod(value, 24.0f) : -1.0f, s.day_hours = 0.0;
    else if (name == "day_speed") s.day_speed = std::isfinite(value) ? value : 0.0f;
    else if (name == "latitude") s.day.latitude = value;
    else if (name == "day_of_year") s.day.day = value;
    else if (name == "north") s.day.north = value;
    else if (name == "haze") s.day.haze = value;
    else if (name == "air") s.air = value != 0.0f;
    else if (name == "cloud_shadows") s.cloud_shadows = value != 0.0f;
    else if (name == "cloud_wind") s.clouds.wind = value;
    else if (name == "cloud_wind_from") s.clouds.wind_from = value;
    else if (name == "cloud_height") s.clouds.height = value;
    else if (name == "break") s.mistake = whole(value, 0, 1000);
    else if (name == "renderer") s.renderer = whole(value, 0, 2);
    else if (name == "bounces") s.bounces = whole(value, 1, static_cast<int>(kMaxBounces));
    else if (name == "samples") s.samples = whole(value, 0, static_cast<int>(kMaxPathSamples));
    else if (name == "samples_per_frame") s.samples_per_frame = whole(value, 1, static_cast<int>(kMaxSamplesPerFrame));
    else if (name == "seed") s.seed = whole(value, 0, 1 << 20);
    else if (name == "clamp") s.most_light = value > 0.0f ? value : 0.0f;
    else if (name == "lights") s.choose_lights = value != 0.0f;
    else if (name == "light_regions") s.light_regions = value != 0.0f;
    else if (name == "light_candidates") s.light_candidates = whole(value, 1, static_cast<int>(kMaxLightCandidates));
    else if (name == "sweep") s.sweep = value != 0.0f;
    else if (fast_set(s.fast, name, value)) return true;
    else if (name == "furnace") s.furnace = value != 0.0f;
    else if (name == "upscaler") s.upscaler = whole(value, 0, 3);
    else if (name == "reflections") s.reflections = whole(value, 0, 2);
    else if (name == "quality") s.quality = whole(value, 0, kUpscalerQualityCount - 1);
    else if (name == "scale") s.scale = within(value, 0.25f, 1.0f);
    else if (name == "mip_bias") s.mip_bias = within(value, -8.0f, 8.0f);
    else return set_realtime(s, name, value);
    return true;
}
