#include "scenes/model/surroundings.h"

#include "scenes/model/model_settings.h"

#include "base/log.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace {

constexpr float kSpacePixel = 0.0012f;      // the angle that a pixel covers, for the details of planets

// Deliberate mistakes, for tests: the sun shines at night; sums of many frames go on although the hour has changed.
constexpr int kBreakSunThroughPlanet = 1014;
constexpr int kBreakSunAtNight = 118, kBreakSumsGoOn = 404;
// Areas come closer by day as they do at dusk; a photograph of a night counts as a day.
constexpr int kBreakAlwaysDusk = 672, kBreakNoDarkPhotograph = 673;

constexpr float kRealSunSize = 0.53f;   // degrees

glm::vec3 direction_at(float azimuth, float elevation)
{
    const float a = glm::radians(azimuth), e = glm::radians(elevation);
    return {std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
}

}   // namespace

bool surroundings_create(Gpu& gpu, Surroundings& sky, const ModelSettings& settings)
{
    if (!in_day(sky, settings)) return true;
    return day_sky_create(gpu, sky.day) && ((settings.night_sky.clouds <= 0.0f && settings.rain <= 0.0f) || clouds_create(gpu, sky.day.clouds));
}

void surroundings_destroy(Gpu& gpu, Surroundings& sky)
{
    environment_destroy(gpu, sky.environment);
    buffer_destroy(gpu, sky.space_eyes);
    space_live_destroy(gpu, sky.live);
    if (sky.day.layout) day_sky_destroy(gpu, sky.day);
}

bool in_day(const Surroundings& sky, const ModelSettings& settings) { return settings.time_of_day >= 0.0f && !settings.space && sky.photograph.empty(); }

// book-begin: surroundings
std::optional<NightSky> night_wanted(const Surroundings& sky, const ModelSettings& settings)
{
    return settings.night && !settings.space && sky.photograph.empty() ? std::optional(night_sky_checked(settings.night_sky)) : std::nullopt;
}

std::optional<SpaceSky> space_wanted(const Surroundings& sky, const ModelSettings& settings)
{
    if (!settings.space || !sky.photograph.empty()) return std::nullopt;
    return space_sky_checked({.to_sun = direction_at(settings.sun_azimuth, settings.sun_elevation), .sun = settings.sun_strength,
                              .to_planet = direction_at(settings.planet_azimuth, settings.planet_elevation), .planet_degrees = settings.planet_degrees, .stars = settings.star_light, .ring = settings.planet_ring, .nebulae = settings.nebulae});
}

DaySettings day_wanted(const Surroundings& sky, const ModelSettings& settings, bool rains)
{
    DaySettings day = settings.day;
    day.hours = settings.hour();
    day.night = settings.night_sky;
    day.night.clouds = 0;           // the night has its own only without a time of day
    day.clouds = settings.clouds;
    day.clouds.amount = std::max(settings.night_sky.clouds, rains ? 0.8f + 0.2f * settings.rain : 0.0f);
    day.wind_seconds = sky.wind_seconds;
    day.moon = settings.moon;
    day.to_moon = direction_at(settings.sun_azimuth, settings.sun_elevation);
    return day;
}

bool surroundings_changed(const Surroundings& sky, const ModelSettings& settings, bool rains)
{
    if (in_day(sky, settings)) return day_sky_changes(sky.day, day_wanted(sky, settings, rains));
    return !sky.environment.buffer.buffer || night_wanted(sky, settings) != sky.made_night || space_wanted(sky, settings) != sky.made_space;
}

bool surroundings_make(Gpu& gpu, Surroundings& sky, const ModelSettings& settings, bool rains, DayMade made_day)
{
    if (in_day(sky, settings)) {
        if (!sky.day.layout && !day_sky_create(gpu, sky.day)) {
            day_sky_destroy(gpu, sky.day);     // or the next frame would take half a sky for a whole one
            return false;
        }
        return day_sky_prepare(gpu, sky.day, day_wanted(sky, settings, rains), std::move(made_day));
    }
    const std::optional<NightSky> night = night_wanted(sky, settings);
    const std::optional<SpaceSky> space = space_wanted(sky, settings);
    EnvironmentData data;
    Environment made;
    const bool ok = !sky.photograph.empty() ? environment_read(sky.photograph, data)
                    : space                 ? environment_build_space(*space, data)
                    : night                 ? environment_build_night(*night, data)
                                            : environment_build_sky(data);
    GpuBuffer eyes;
    if (!ok || (space && !space_eyes_upload(gpu, *space, kSpacePixel, data, eyes)) || !environment_upload(gpu, data, made)) return false;
    environment_destroy(gpu, sky.environment);
    buffer_destroy(gpu, sky.space_eyes);
    sky.space_eyes = eyes;
    sky.environment = made;
    sky.made_night = night;
    sky.made_space = space;
    sky.night_colours = night || space ? sky_colours(data) : SkyColours{};
    sky.brightness = std::log2(std::max(made.params.x / (4.0f * glm::pi<float>()), 1e-10f));
    return true;
}
// book-end: surroundings

void surroundings_say(Surroundings& sky, const SpaceBodies& bodies)
{
    SpaceBodies said = bodies;
    for (size_t i = 0; i < said.all.size(); ++i) {
        const bool known = sky.said_before.size() == said.all.size();
        said.all[i].was = known ? sky.said_before[i].to : glm::vec3(0), said.all[i].half_was = known ? sky.said_before[i].half : 0.0f;
    }
    sky.said_before = bodies.all;
    sky.bodies = bodies_checked(said);
}

bool surroundings_draw(Gpu& gpu, Surroundings& sky, const SceneFrame& frame, ModelSettings& settings, bool rains)
{
    if (sky.bodies && sky.made_space) {
        space_eyes_say(frame.cmd, sky.space_eyes, *sky.bodies);
        return space_live_step(gpu, sky.live, frame.cmd, *sky.made_space, *sky.bodies, sky.space_eyes.address, kSpacePixel, sky.patient);
    }
    if (!in_day(sky, settings)) return false;
    const auto mistake = static_cast<uint32_t>(settings.mistake);
    // Added up from frame to frame: another speed counts from now on, not for the time that has passed. In a time lapse
    // clouds race, too, though not as fast as the sun: they would only flicker.
    const double speed = settings.day_speed, wind = std::clamp(settings.day_speed / 10.0f, 1.0f, 60.0f);
    if (settings.hold >= 0.0f) settings.day_hours = speed * settings.hold / 3600.0, sky.wind_seconds = wind * settings.hold;
    else if (sky.frames++ > 0) settings.day_hours += speed * frame.dt / 3600.0, sky.wind_seconds += wind * frame.dt;

    DaySettings wanted = day_wanted(sky, settings, rains);
    if (mistake != kBreakSkyStaysBehind) wanted.eye = {frame.camera_position.x, frame.camera_position.z};
    DaySky& day = sky.day;
    sky.moment = day_moment(day.air_tables, wanted, day.night_colours);
    sky.shade = {};
    if (day_sky_clouds(gpu, day, frame.slot, wanted, sky.moment.to_light)) {
        if (mistake == kBreakSunThroughClouds) day.seen.sun = 1.0f;
        const AirNearData without_clouds = sky.moment.air;
        sky.moment = day_moment(day.air_tables, wanted, day.night_colours, day.seen);
        if (mistake == kBreakAirInTheSun) sky.moment.air = without_clouds;
        const DaySettings s = day_settings_checked(wanted);
        const CloudField over_the_land = cloud_field(s.clouds, s.wind_seconds, s.north);
        if (settings.cloud_shadows && !clouds_shade(gpu, day.clouds, frame.cmd, frame.slot, frame.timers, mistake == kBreakShadowsFirst ? over_the_land : clouds_shown(day.clouds.turns, over_the_land), sky.moment.to_light,
                                                    sky.moment.clear_light, frame.camera_position, mistake, sky.shade)) {
            log_warn("no memory for the shadows of clouds, doing without");
            settings.cloud_shadows = false;
        }
    }
    return day_sky_draw(gpu, day, frame.cmd, frame.slot, frame.timers, wanted, sky.moment, mistake) && settings.mistake != kBreakSumsGoOn;
}

const Environment& environment_now(const Surroundings& sky, const ModelSettings& settings) { return in_day(sky, settings) ? sky.day.environment : sky.bodies && sky.live.shown >= 0 ? sky.live.rooms[sky.live.shown] : sky.environment; }

SkyColours colours_now(const Surroundings& sky, const ModelSettings& settings) { return in_day(sky, settings) ? sky.moment.sky : sky.night_colours; }

glm::vec3 to_light(const Surroundings& sky, const ModelSettings& settings)
{
    return in_day(sky, settings) ? sky.moment.to_light : sky.bodies && sky.made_space ? sky.bodies->to_sun : direction_at(settings.sun_azimuth, settings.sun_elevation);
}

PathLight light_now(const Surroundings& sky, const ModelSettings& settings)
{
    const bool day = in_day(sky, settings);
    // At night the moon stands where the sun would.
    const bool night = night_wanted(sky, settings) && settings.mistake != kBreakSunAtNight;
    const float radius = glm::radians(day ? std::max(settings.sun_size, kRealSunSize) : settings.sun_size) * 0.5f;
    const glm::vec3 strong = day ? sky.moment.light : night ? moon_light(settings.moon) : sky.bodies && sky.made_space ? sky.bodies->sun * sun_through(*sky.bodies, std::sin(radius)) : sky.made_space ? glm::vec3(space_sun_hidden(*sky.made_space) && settings.mistake != kBreakSunThroughPlanet ? 0.0f : settings.sun_strength) : glm::vec3(1.0f, 0.96f, 0.90f) * settings.sun_strength;
    return {.to_sun = glm::vec4(to_light(sky, settings), std::tan(radius)), .sun_light = glm::vec4(strong, settings.sky)};
}

float daylight_now(const Surroundings& sky, const ModelSettings& settings)
{
    const PathLight light = light_now(sky, settings);
    // Of a photograph or a formula: what comes from all around. A quarter of it falls on level ground.
    const float around = environment_now(sky, settings).params.x * light.sun_light.w, floor = in_day(sky, settings) ? around : around / 4;
    return glm::dot(glm::vec3(light.sun_light), glm::vec3(0.2126f, 0.7152f, 0.0722f)) * std::max(light.to_sun.y, 0.0f) + floor;
}

AirNearData air_now(const Surroundings& sky, const ModelSettings& settings) { return in_day(sky, settings) && settings.air ? sky.moment.air : AirNearData{}; }

CloudShade shade_now(const Surroundings& sky, const ModelSettings& settings) { return in_day(sky, settings) ? sky.shade : CloudShade{}; }

float stops_of_the_hour(const Surroundings& sky, const ModelSettings& settings)
{
    return in_day(sky, settings) && (settings.view == 0 || settings.view > kLastSurfaceView) ? sky.moment.stops : 0.0f;
}

// book-begin: by-the-light
// By the height of the sun, which is always known, and not by what the picture shows: turning round moves no sun.
float local_tone_now(const Surroundings& sky, const ModelSettings& settings)
{
    const float strength = local_tone_checked(settings.local_tone.strength);
    if (!settings.tone_by_sun || settings.mistake == kBreakAlwaysDusk) return strength;
    float height = settings.sun_elevation;
    if (in_day(sky, settings)) height = glm::degrees(std::asin(std::clamp(sky.moment.to_sun.y, -1.0f, 1.0f)));
    else if (!sky.photograph.empty()) height = settings.mistake == kBreakNoDarkPhotograph ? 90.0f : sun_height_for(sky.brightness);
    else if (settings.night) height = -90.0f;
    return strength * local_tone_share(height);
}
// book-end: by-the-light
