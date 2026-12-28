#include "scenes/model/model_settings.h"

#include "base/light_list.h"
#include "base/pathtracer.h"
#include "base/upscaler.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <type_traits>

std::vector<ModelSetting> model_settings(ModelSettings& s)
{
    const auto up_to = [](uint32_t most) { return Limits{0, static_cast<float>(most)}; };
    const auto from_1_to = [](uint32_t most) { return Limits{1, static_cast<float>(most)}; };
    const auto heading = [](const char* words) { return ModelSetting{"", kAny, words, {}}; };
    return {
        heading("What is drawn"),
        {"renderer", {0, 2}, "0 the G-buffer, lit by sun and sky; 1 the path tracer, slow and right; 2 path-traced light in real time", &s.renderer},
        {"view", {0, kLastView}, "0 the picture; 1 to 8 what is known of the surfaces, 9 to 18 of the real-time light", &s.view},
        {"exposure", kAny, "stops, on top of the automatic ones", &s.exposure, {-6, 6}},
        {"auto_exposure", kYesNo, "an eye that gets used to the dark", &s.auto_exposure},
        {"exposure_strength", kAny, "0 to 1: how much of a difference in light it takes away", &s.metering.strength, {0, 1}},
        {"bloom", {0, 1}, "share of all light that a lens scatters; a clean one 0.05", &s.bloom.share, {0, 0.3f}},
        {"bloom_width", kAny, "0 to 1: how far", &s.bloom.width, {0, 1}},
        {"local_tone", {0, kMostLocalTone}, "at most how much of the difference in light between areas is taken away, such as sky and meadow; what is in them keeps its contrast", &s.local_tone.strength},
        {"tone_by_sun", kYesNo, "less of that by day, while the sun is high; 0: always all of it", &s.tone_by_sun},
        {"white_balance", {0, 1}, "how much of the way from the colour of lamps to white is gone; a camera 0.4", &s.metering.white},
        {"tonemapper", {0, 4}, "0 neutral, 1 ACES, 2 none, 3 warm, 4 that of Gran Turismo 7", &s.tonemapper},

        heading("Fewer pixels, enlarged afterwards"),
        {"upscaler", {0, 3}, "0 none, 1 our own, 2 DLSS, 3 DLSS Ray Reconstruction, which removes the noise as well", &s.upscaler},
        {"quality", {0, kUpscalerQualityCount - 1}, "for 2 and 3: 0 all pixels, 1 quality, 2 balanced, 3 performance (a quarter of them), 4 a ninth", &s.quality},
        {"render_lines", {0, 4320}, "for 2 and 3: so many lines instead, whatever the size of the output, but at least a third of its own; 0: as quality says", &s.render_lines},
        {"scale", {0.25f, 1}, "for 1: width of the small picture, as a share", &s.scale, {0.5f, 1}},
        {"mip_bias", {-8, 8}, "levels added to those of the textures", &s.mip_bias},
        {"shine_spread", {0, 2}, "for renderer 2: a small round mirror, such as an eye, is as rough as its normal turns within so much of a pixel; 0: as painted, and lamps in it flash", &s.shine_spread},
        {"reflections", {0, 2}, "what 3 is told of mirrors: 0 nothing, 1 how far away things are, 2 to look through them", &s.reflections},

        heading("Sun, sky and night"),
        {"sun_azimuth", kAny, "degrees: 0 is +Z, 90 is +X", &s.sun_azimuth, {-180, 180}},
        {"sun_elevation", kAny, "degrees", &s.sun_elevation, {0, 90}},
        {"sun_strength", kAny, "how bright it is", &s.sun_strength, {0, 20}},
        {"sun_size", {0, 90}, "degrees across; the real one has 0.53, 0 makes hard shadows", &s.sun_size, {0, 5}},
        {"shadow_rays", {1, kMaxShadowRays}, "per pixel, for renderer 0 and a sun with a size", &s.shadow_rays},
        {"sky", {0, kNoLimit}, "strength of the light from the surroundings", &s.sky, {0, 5}},
        {"night", kYesNo, "a calculated night, unless there is a photograph or a time of day", &s.night},
        {"clouds", kAny, "0 to 1: share of the sky, by night and with a time of day", &s.night_sky.clouds, {0, 1}},
        {"city", kAny, "strength of a town's light on the horizon", &s.night_sky.city, {0, 5}},
        {"city_azimuth", kAny, "degrees: where that town is", &s.night_sky.city_azimuth, {-180, 180}},
        {"stars", kAny, "their strength", &s.night_sky.stars, {0, 3}},
        {"land", kYesNo, "far streets below the horizon of the night, instead of one colour", &s.night_sky.land},
        {"moon", kAny, "its strength; at night it stands where the sun would", &s.moon, {0, 5}},
        {"space", kYesNo, "no sky: black, with a planet; wins over night and time of day", &s.space},
        {"planet_degrees", {0, 170}, "how wide the planet looks", &s.planet_degrees},
        {"planet_azimuth", kAny, "degrees, as the sun's", &s.planet_azimuth, {-180, 360}},
        {"planet_elevation", kAny, "degrees", &s.planet_elevation, {-90, 90}},
        {"planet_ring", kYesNo, "a ring of ice around it", &s.planet_ring},
        {"nebulae", kAny, "how bright they are, in space", &s.nebulae, {0, 5}},
        {"star_light", kAny, "how much light all stars give together", &s.star_light, {0, 20}},

        heading("A time of day"),
        {"time_of_day", {0, 24, -1}, "hours of sun time; below 0: none", &s.time_of_day},
        {"day_speed", kAny, "how many times faster than a real day", &s.day_speed, {0, 3600}},
        {"latitude", kAny, "degrees north", &s.day.latitude, {-80, 80}},
        {"day_of_year", kAny, "1 to 365", &s.day.day, {1, 365}},
        {"north", kAny, "degrees: its azimuth in the scene", &s.day.north, {0, 360}},
        {"haze", kAny, "0 to 1", &s.day.haze, {0, 1}},
        {"air", kYesNo, "air is seen before far things", &s.air},
        {"cloud_shadows", kYesNo, "they travel over the land; else the sun is everywhere as bright as for the camera", &s.cloud_shadows},
        {"cloud_wind", kAny, "metres per second, up there", &s.clouds.wind, {0, 50}},
        {"cloud_wind_from", kAny, "degrees of the compass: 270 is from the west", &s.clouds.wind_from},
        {"cloud_height", kAny, "kilometres", &s.clouds.height, {0.5f, 4}},

        heading("Air, rain, water and fire"),
        {"fog", {0, 10}, "share of light lost per metre; a wet night 0.04", &s.fog.density, {0, 0.2f}},
        {"fog_height", kAny, "metres over which it thins to 37 %", &s.fog.height, {0.5f, 200}},
        {"fog_forward", kAny, "-0.9 to 0.9: how much it glows towards the light", &s.fog.forward, {-0.9f, 0.9f}},
        {"fog_lamps", up_to(kMaxLightCandidates), "points on lamps looked at for each ray; 0: lamps do not light it", &s.fog.lamps},
        {"fog_frames", from_1_to(kMaxFogFrames), "in the mean of its light", &s.fog.frames},
        {"fog_passes", up_to(kMaxFogPasses), "of its blur", &s.fog.passes},
        {"steam", {0, 10}, "times that of steam.txt beside the model", &s.steam.amount, {0, 3}},
        {"rain", {0, 1}, "how hard", &s.rain},
        {"age", {0, 1}, "how used things look whose materials ask for it: dirt, faded paint, rust", &s.age},
        {"wet", {0, 1, -1}, "how wet things are, also without rain; below 0: as the rain is", &s.wet},
        {"rings", {0, 2}, "on puddles when it rains: 0 none, 1 drawn over the finished picture, 2 a matter of the surfaces", &s.rings},
        {"streaks", kYesNo, "falling drops", &s.streaks},
        {"splashes", kYesNo, "droplets where drops have landed", &s.splashes},
        {"drips", kYesNo, "strings of drops from edges", &s.drips},
        {"pane_drops", kYesNo, "drops on window panes", &s.pane_drops},
        {"waves", kYesNo, "of the pool of water.txt beside the model", &s.waves},
        {"wind", kYesNo, "gusts for rain, steam, sparks and plants", &s.wind},
        {"breeze", {0, 2}, "how hard it blows over land; 1: a fresh breeze", &s.breeze},
        {"grow", kYesNo, "plants around the camera, from the map beside the model", &s.grow},
        {"grow_fine", {5, 200}, "metres up to which they stand in squares of one metre", &s.reach.fine},
        {"grow_middle", {10, 400}, "and in squares of four; further out in those of eight", &s.reach.middle},
        {"grow_far", {20, 1000}, "and there they end", &s.reach.last},
        {"grow_drift", {-50, 50}, "a test: metres a second by which they travel on while the camera rests", &s.grow_drift},
        {"particles", kYesNo, "fire and sparks of particles.txt beside the model", &s.particles},
        {"flames", kYesNo, "the fire of them", &s.fire.flames},
        {"sparks", kYesNo, "and the sparks", &s.fire.sparks},
        {"glow", {0, 10, -1}, "holds whatever flickers at this strength; below 0: it flickers", &s.fire.glow},

        heading("Lamps that come and go"),
        {"torch", {0, 100000}, "light of the one in your hand, a metre ahead; L switches it to 300 and back to 0", &s.torch, {0, 1000}},
        {"lamps_apart", kYesNo, "light of all these on what one sees goes past the denoiser, with upscaler 3: it is there at once then, and a little coarser", &s.lamps_apart},
        {"file_lamps", kYesNo, "lamps of the file that have no triangles (KHR_lights_punctual)", &s.file_lamps},

        heading("What moves"),
        {"time", {0, 1e6f, -1}, "holds the clock at this second; below 0: it runs", &s.hold},
        {"animate", {0, 100}, "how fast things move; 0: they rest", &s.speed, {0, 4}},
        {"refits", {0, 100000}, "frames between two builds of the structures of what bends; 0: never anew", &s.refits},
        {"glances", kYesNo, "people look at the camera for a moment when it comes close", &s.glances},
        {"make_way", kYesNo, "people go round the camera when it stands in their way, or wait", &s.make_way},
        {"bend_unseen", kYesNo, "bend also whoever nobody can see, and trees that are far away as if they stood close by", &s.bend_unseen},
        {"moving_shadows", kYesNo, "keep the shadows of what moves apart, for renderer 2", &s.moving_shadows},
        {"moving_frames", from_1_to(kMaxShadowFrames), "in their mean", &s.shadows.most_frames},
        {"moving_passes", up_to(kMaxShadowPasses), "of their blur", &s.shadows.passes},
        {"moving_softness", kAny, "metres of blur per metre to the thing that casts the shadow", &s.shadows.softness},

        heading("How the scene is made (not while it is shown)"),
        {"animation", {0, 1e6f}, "which one of the file plays, counted from 0; else all of them", &s.animation},
        {"people", kYesNo, "whoever people.txt beside the model puts into the streets", &s.people},
        {"copies", {1, 1 << 20}, "the model so many times beside each other", &s.copies},
        {"share_triangles", {0, 4}, "in one piece for rays: 0 each object its own, 1 repeated ones once, 2 all once, 3 like 0, or like 1 if they are more than a million, or none if there is no room, 4 none", &s.share_triangles},
        {"stream", {0, 3}, "1: textures only as fine as one sees them from here; finer ones come from the disk while one walks. 2: without a window, too, no frame waits for them. 3: like 1 in a window, if all would take more than 300 MiB. Set from the start", &s.stream},
        {"texture_memory", {16, 8192}, "with stream=1: MiB that all textures together may take", &s.texture_memory},
        {"blades_bend", kYesNo, "the wind bends grass blade by blade; otherwise squares of a metre lean and tremble, for half a millisecond less", &s.blades_bend},
        {"round", kYesNo, "the sun sees round things of few triangles as if they were round", &s.round},
        {"compress_textures", kYesNo, "they take a quarter of the memory or less then", &s.compress_textures},
        {"impatient", kYesNo, "show new textures before they are compressed, and wait for no shader that is wanted later; if not said: in a window", &s.impatient},

        heading("Who fills the G-buffer"),
        {"view_rays", kYesNo, "one ray per pixel instead of drawing triangles; if not said: in large scenes", &s.view_rays},
        {"culling", kYesNo, "leave out what is not in view", &s.culling},
        {"depth_first", kYesNo, "draw depth alone first", &s.depth_first},

        heading("Paths, for renderers 1 and 2"),
        {"seed", {0, 1 << 20}, "of the random numbers", &s.seed},
        {"lights", kYesNo, "send rays to lamps on purpose, not only find them by chance", &s.choose_lights},
        {"light_regions", kYesNo, "close lamps first; if not said: with renderer 2", &s.light_regions},

        heading("The path tracer (renderer 1)"),
        {"samples", up_to(kMaxPathSamples), "per pixel, then it stops; 0: 64 in a screenshot, no end in a window", &s.samples, {0, 65536}},
        {"samples_per_frame", from_1_to(kMaxSamplesPerFrame), "so many of them at once", &s.samples_per_frame},
        {"bounces", from_1_to(kMaxBounces), "surfaces that a path touches at most", &s.bounces},
        {"clamp", {0, kNoLimit}, "most light a path may bring, which darkens the picture; 0: no limit", &s.most_light, {0, 100}},
        {"light_candidates", from_1_to(kMaxLightCandidates), "points on lamps looked at for each ray", &s.light_candidates},
        {"sun_by_chance", kYesNo, "find the sun behind glass by luck only: unbiased and very noisy", &s.sun_by_chance},

        heading("Light in real time (renderer 2)"),
        {"rt_bounces", from_1_to(kMaxRealtimeBounces), "surfaces that a path touches at most", &s.realtime.bounces},
        {"rt_metal_bounces", up_to(kMaxMoreForMetal), "so many more from metal to metal", &s.realtime.more_for_metal},
        {"rt_sky_ray", kYesNo, "a ray to the sky from the visible surface", &s.realtime.sky_ray},
        {"rt_later_sky", kYesNo, "and from later ones", &s.realtime.later_sky_rays},
        {"rt_mirrors", kYesNo, "look through smooth surfaces", &s.realtime.mirrors},
        {"rt_mirror_blur", {0, 64}, "looks aside per pixel for their softness", &s.realtime.mirror_blur},
        {"rt_light_candidates", up_to(kMaxLightCandidates), "points on lamps looked at from the visible surface", &s.realtime.light_candidates},
        {"rt_later_candidates", up_to(kMaxLightCandidates), "and from later ones", &s.realtime.later_candidates},
        {"rt_seldom_lamps", {0, 1e6f}, "ask seldom for lamps where they are nothing beside daylight; 0: always", &s.seldom_lamps},
        {"rt_lamps_by_chance", {0, 2}, "by day what lies under the open sky finds lamps by chance, with a quicker shader; 0: never, 2: always, for tests", &s.realtime.lamps_by_chance},
        {"rt_clamp", {0, kNoLimit}, "most light a path may bring; 0: no limit", &s.realtime.most_light},
        {"denoise", kYesNo, "our own filter", &s.denoise},
        {"denoise_steps", up_to(kAllDenoiseStages), "a sum of its parts, DenoiseStage in denoiser.h", &s.denoiser.stages},
        {"denoise_frames", from_1_to(kMaxDenoiserFrames), "in the mean", &s.denoiser.most_frames, {1, 128}},
        {"denoise_passes", up_to(kMaxFilterPasses), "each reaches twice as far", &s.denoiser.passes},
        {"denoise_difference", kAny, "how unlike a neighbour may be, in standard deviations", &s.denoiser.difference, {0, 8}},
        {"denoise_old_light", kAny, "how far old light may be off, in standard errors", &s.denoiser.old_light},

        heading("For tests and measurements"),
        {"break", {0, 1029}, "a deliberate mistake, which a test must notice", &s.mistake},
        {"rt_sum", kYesNo, "the mean of `samples` frames of renderer 2 without a filter", &s.add_up},
        {"furnace", kYesNo, "white surfaces in white light: nothing may be seen", &s.furnace},
        {"sweep", kYesNo, "another way to trace paths in every frame, each timed under its own name", &s.sweep},
    };
}

namespace {

// What is no number at all counts as less than anything.
float within(float given, const Limits& limits)
{
    if (limits.least == -kNoLimit) return given;
    return given >= limits.least ? std::min(given, limits.most) : limits.below.value_or(limits.least);
}

template <typename T>
constexpr bool kIsSwitch = std::is_same_v<T, bool> || std::is_same_v<T, std::optional<bool>>;

void put(const ModelSetting& setting, float given)
{
    std::visit([&]<typename Pointer>(Pointer value) {
        if constexpr (!std::is_same_v<Pointer, std::monostate>) {
            using T = std::remove_pointer_t<Pointer>;
            if constexpr (kIsSwitch<T>) *value = given != 0.0f;
            else *value = static_cast<T>(within(given, setting.limits));
        }
    }, setting.value);
}

std::string text(float number) { return std::format("{:.7g}", number); }
std::string text(const Limits& limits)
{
    if (limits.least == -kNoLimit) return "any";
    return text(limits.least) + (limits.most == kNoLimit ? " or more" : " to " + text(limits.most));
}

std::string what_it_is(const ModelSetting& setting)
{
    return std::visit([]<typename Pointer>(Pointer value) -> std::string {
        if constexpr (std::is_same_v<Pointer, std::monostate>) return "";
        else if constexpr (std::is_same_v<Pointer, bool*>) return *value ? "1" : "0";
        else if constexpr (std::is_same_v<Pointer, std::optional<bool>*>) return "";     // nobody has said
        else if constexpr (std::is_same_v<Pointer, ShareTriangles*>) return std::to_string(static_cast<int>(*value));
        else return text(static_cast<float>(*value));
    }, setting.value);
}

}   // namespace

bool model_setting_set(ModelSettings& s, std::string_view name, float value)
{
    if (name.empty()) return false;
    const std::vector<ModelSetting> settings = model_settings(s);
    const auto found = std::ranges::find(settings, name, &ModelSetting::name);
    if (found == settings.end()) return fast_set(s.fast, name, value);
    put(*found, value);

    // Four of them are not done with that.
    if (name == "time_of_day") {
        s.time_of_day = std::isfinite(value) && value >= 0.0f ? std::fmod(value, 24.0f) : -1.0f;
        s.day_hours = 0.0;       // the day begins there
    } else if (name == "day_speed" && !std::isfinite(value)) {
        s.day_speed = 0.0f;      // the hour is a sum of it, and would never be a number again
    } else if (name == "animation" && !(value >= 0.0f && value < found->limits.most)) {
        s.animation = kAllAnimations;
    } else if (name == "quality") {
        s.render_lines = 0;      // whoever names a mode wants its size
    }
    return true;
}

std::string model_settings_help()
{
    ModelSettings untouched;
    std::string help;
    const auto line = [&](std::string_view name, const std::string& limits, const std::string& usual, const std::string& words) {
        help += std::format("  {:<20} {:<13} {:<7} {}\n", name, limits, usual, words);
    };
    line("name", "may be", "is", "");
    for (const ModelSetting& setting : model_settings(untouched)) {
        if (setting.name.empty()) {
            help += std::format("\n  {}:\n", setting.words);
            continue;
        }
        const bool own_slider = setting.slider.least != -kNoLimit;
        line(setting.name, text(setting.limits), setting.name == "animation" ? "all" : what_it_is(setting),
             setting.words + (own_slider ? " (in the panel " + text(setting.slider) + ")" : std::string()));
    }
    help += "\n  Faster ways to trace paths:\n";
    line("fast", "0 to 1", "", "0 the reference, 1 all that pay on this card; if not said: 1 with renderer 2 and in a window");
    for (const FastSwitch& s : kFastSwitches) line(s.setting, "0 to 1", "", s.label);
    return help;
}
