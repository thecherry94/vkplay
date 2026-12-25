// What every name for --set does with a value, also with one that makes no sense: compared with a list
// that was written down before (settings_recorded.txt). Plain executable: returns the failure count.
//   test_model_settings <settings_recorded.txt>
//   test_model_settings record              prints such a list
#include "scenes/model/model_settings.h"

#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

using Value = std::variant<bool*, std::optional<bool>*, int*, uint32_t*, float*, ShareTriangles*>;
struct Setting {
    const char* name;
    Value value;
};

static std::vector<Setting> settings_of(ModelSettings& s)
{
    return {
        {"exposure", &s.exposure},
        {"auto_exposure", &s.auto_exposure},
        {"exposure_strength", &s.metering.strength},
        {"bloom", &s.bloom.share},
        {"bloom_width", &s.bloom.width},
        {"fog", &s.fog.density},
        {"rain", &s.rain},
        {"rings", &s.rings},
        {"wet", &s.wet},
        {"streaks", &s.streaks},
        {"splashes", &s.splashes},
        {"drips", &s.drips},
        {"pane_drops", &s.pane_drops},
        {"waves", &s.waves},
        {"sun_by_chance", &s.sun_by_chance},
        {"steam", &s.steam.amount},
        {"particles", &s.particles},
        {"breeze", &s.breeze},
        {"wind", &s.wind},
        {"flames", &s.fire.flames},
        {"glow", &s.fire.glow},
        {"sparks", &s.fire.sparks},
        {"fog_height", &s.fog.height},
        {"fog_forward", &s.fog.forward},
        {"fog_lamps", &s.fog.lamps},
        {"fog_frames", &s.fog.frames},
        {"fog_passes", &s.fog.passes},
        {"tonemapper", &s.tonemapper},
        {"view", &s.view},
        {"culling", &s.culling},
        {"depth_first", &s.depth_first},
        {"view_rays", &s.view_rays},
        {"animate", &s.speed},
        {"time", &s.hold},
        {"bend_unseen", &s.bend_unseen},
        {"refits", &s.refits},
        {"animation", &s.animation},
        {"people", &s.people},
        {"copies", &s.copies},
        {"share_triangles", &s.share_triangles},
        {"compress_textures", &s.compress_textures},
        {"impatient", &s.impatient},
        {"sun_azimuth", &s.sun_azimuth},
        {"sun_elevation", &s.sun_elevation},
        {"sun_strength", &s.sun_strength},
        {"sun_size", &s.sun_size},
        {"shadow_rays", &s.shadow_rays},
        {"sky", &s.sky},
        {"night", &s.night},
        {"clouds", &s.night_sky.clouds},
        {"city", &s.night_sky.city},
        {"city_azimuth", &s.night_sky.city_azimuth},
        {"stars", &s.night_sky.stars},
        {"land", &s.night_sky.land},
        {"moon", &s.moon},
        {"time_of_day", &s.time_of_day},
        {"day_speed", &s.day_speed},
        {"latitude", &s.day.latitude},
        {"day_of_year", &s.day.day},
        {"north", &s.day.north},
        {"haze", &s.day.haze},
        {"air", &s.air},
        {"cloud_shadows", &s.cloud_shadows},
        {"cloud_wind", &s.clouds.wind},
        {"cloud_wind_from", &s.clouds.wind_from},
        {"cloud_height", &s.clouds.height},
        {"break", &s.mistake},
        {"renderer", &s.renderer},
        {"bounces", &s.bounces},
        {"samples", &s.samples},
        {"samples_per_frame", &s.samples_per_frame},
        {"seed", &s.seed},
        {"clamp", &s.most_light},
        {"lights", &s.choose_lights},
        {"light_regions", &s.light_regions},
        {"light_candidates", &s.light_candidates},
        {"sweep", &s.sweep},
        {"furnace", &s.furnace},
        {"upscaler", &s.upscaler},
        {"reflections", &s.reflections},
        {"quality", &s.quality},
        {"scale", &s.scale},
        {"mip_bias", &s.mip_bias},
        {"rt_bounces", &s.realtime.bounces},
        {"rt_metal_bounces", &s.realtime.more_for_metal},
        {"rt_sky_ray", &s.realtime.sky_ray},
        {"rt_mirrors", &s.realtime.mirrors},
        {"rt_mirror_blur", &s.realtime.mirror_blur},
        {"rt_later_sky", &s.realtime.later_sky_rays},
        {"rt_light_candidates", &s.realtime.light_candidates},
        {"rt_later_candidates", &s.realtime.later_candidates},
        {"rt_clamp", &s.realtime.most_light},
        {"rt_sum", &s.add_up},
        {"moving_shadows", &s.moving_shadows},
        {"moving_frames", &s.shadows.most_frames},
        {"moving_passes", &s.shadows.passes},
        {"moving_softness", &s.shadows.softness},
        {"denoise", &s.denoise},
        {"denoise_steps", &s.denoiser.stages},
        {"denoise_frames", &s.denoiser.most_frames},
        {"denoise_passes", &s.denoiser.passes},
        {"denoise_difference", &s.denoiser.difference},
        {"denoise_old_light", &s.denoiser.old_light},
    };
}

static std::string text(const Value& value)
{
    return std::visit([]<typename T>(T* v) -> std::string {
        if constexpr (std::is_same_v<T, std::optional<bool>>) return !*v ? "-" : **v ? "yes" : "no";
        else if constexpr (std::is_same_v<T, bool>) return *v ? "yes" : "no";
        else if constexpr (std::is_same_v<T, ShareTriangles>) return std::to_string(static_cast<int>(*v));
        else return std::format("{}", *v);
    }, value);
}

constexpr float kInfinite = std::numeric_limits<float>::infinity(), kNoNumber = std::numeric_limits<float>::quiet_NaN();
constexpr float kGiven[] = {kNoNumber, -kInfinite, -1e10f, -2.5f, -0.5f, 0.0f, 0.3f, 1.0f, 1.7f, 2.5f, 7.0f, 30.0f, 300.0f, 2000.0f, 1e6f, 1e10f, kInfinite};

// One line of the list: what the setting is after each of kGiven.
static std::string line_of(const Setting& setting, size_t number)
{
    std::string line = std::format("{:<20}", setting.name);
    for (const float given : kGiven) {
        ModelSettings s;
        const std::vector<Setting> all = settings_of(s);
        std::vector<std::string> before;
        for (const Setting& other : all) before.push_back(text(other.value));
        if (!model_setting_set(s, setting.name, given)) {
            std::printf("FAIL there is no %s\n", setting.name);
            ++g_failures;
        }
        line += std::format(" {:>8}", text(all[number].value));
        for (size_t i = 0; i < all.size(); ++i) {
            if (i == number || text(all[i].value) == before[i]) continue;
            std::printf("FAIL %s=%g changes %s as well\n", setting.name, static_cast<double>(given), all[i].name);
            ++g_failures;
        }
    }
    return line;
}

static void record()
{
    std::printf("%-20s", "# given");
    for (const float given : kGiven) std::printf(" %8s", std::format("{}", given).c_str());
    std::printf("\n");
    ModelSettings s;
    const std::vector<Setting> all = settings_of(s);
    for (size_t i = 0; i < all.size(); ++i) std::printf("%s\n", line_of(all[i], i).c_str());
}

// Everything in the list still does the same. Names that are not in it are new.
static void does_what_it_did(const char* path)
{
    std::map<std::string, std::string> recorded;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        if (!line.empty() && line[0] != '#') recorded[line.substr(0, line.find(' '))] = line;
    }
    CHECK(recorded.size() > 100);
    ModelSettings s;
    const std::vector<Setting> all = settings_of(s);
    for (size_t i = 0; i < all.size(); ++i) {
        const auto found = recorded.find(all[i].name);
        if (found == recorded.end()) continue;
        if (const std::string now = line_of(all[i], i); now != found->second) {
            std::printf("FAIL not as it was:\n  was %s\n  now %s\n", found->second.c_str(), now.c_str());
            ++g_failures;
        }
        recorded.erase(found);
    }
    for (const auto& [name, line] : recorded) {
        std::printf("FAIL there is no %s any more\n", name.c_str());
        ++g_failures;
    }
}

static void odd_ones()
{
    ModelSettings s;
    CHECK(!model_setting_set(s, "no-such-setting", 1.0f));
    CHECK(!model_setting_set(s, "", 1.0f));
    // The parts of `fast` stand in a table of their own.
    CHECK(model_setting_set(s, "fast", 1.0f) && s.fast.all == true);
    CHECK(model_setting_set(s, "fast_cones", 0.0f) && s.fast.off == kTextureCones && s.fast.on == 0);
    CHECK(model_setting_set(s, "fast_cones", 1.0f) && s.fast.on == kTextureCones && s.fast.off == 0);
    // The hour wraps around, and a day that has run begins again.
    s.day_hours = 3.0;
    CHECK(model_setting_set(s, "day_speed", 60.0f) && s.day_hours == 3.0);
    CHECK(model_setting_set(s, "time_of_day", 25.5f) && s.time_of_day == 1.5f && s.day_hours == 0.0);
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_model_settings <settings_recorded.txt>|record\n");
        return 2;
    }
    if (std::strcmp(argv[1], "record") == 0) {
        record();
        return g_failures;
    }
    does_what_it_did(argv[1]);
    odd_ones();
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures;
}
