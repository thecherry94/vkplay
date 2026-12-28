// What lights the scene from outside: a photograph, a computed day or night, or the sky of an hour that passes, with its clouds. And what
// follows from that hour: sun or moon, the air before far things, an exposure.
#pragma once

#include "base/clouds.h"
#include "base/day_sky.h"
#include "base/environment.h"
#include "base/night_sky.h"
#include "base/path_scene.h"
#include "base/scene.h"
#include "base/space_live.h"

#include <filesystem>
#include <optional>

struct ModelSettings;

struct Surroundings {
    std::filesystem::path photograph;       // --environment; empty: the sky is computed
    Environment environment;                // the light of it, or of the computed day or night
    std::optional<NightSky> made_night;     // what `environment` was made for; nothing: not a night,
    std::optional<SpaceSky> made_space;     //   and not space,
    GpuBuffer space_eyes;                   //     of which eyes see more than what lights things
    std::optional<SpaceBodies> bodies;      // in space: what stands there in this frame, if somebody says so anew in each (surroundings_say); else the planet of the settings
    std::vector<SkyBody> said_before;
    SpaceLive live;                         //     and the light of these
    bool patient = true;                    // frames wait for it: for pictures, not for windows
    SkyColours night_colours = {};
    float brightness = 0.0f;                // log2 of its mean light

    // With a time of day.
    DaySky day;                             // made when there first is one
    DayMoment moment;                       // of this frame, as is the next one
    CloudShade shade;
    double wind_seconds = 0.0;              // for how long the wind has carried the clouds
    uint64_t frames = 0;                    // in so many the hour was free to go on
};
// If there is a time of day from the start: its shaders.
bool surroundings_create(Gpu& gpu, Surroundings& sky, const ModelSettings& settings);
void surroundings_destroy(Gpu& gpu, Surroundings& sky);

// There is a time of day, and no photograph.
bool in_day(const Surroundings& sky, const ModelSettings& settings);
float daylight_now(const Surroundings& sky, const ModelSettings& settings);       // luminance on level ground under the open sky, without lamps
// The night that is to be; nothing if there shall be none.
std::optional<NightSky> night_wanted(const Surroundings& sky, const ModelSettings& settings);
std::optional<SpaceSky> space_wanted(const Surroundings& sky, const ModelSettings& settings);
// It never rains out of a blue sky.
DaySettings day_wanted(const Surroundings& sky, const ModelSettings& settings, bool rains);

// Whether surroundings_make has something to do. The GPU must be idle then. The old surroundings stay until the new ones are complete.
// made: if somebody has done the processor's part of a day already.
bool surroundings_changed(const Surroundings& sky, const ModelSettings& settings, bool rains);
bool surroundings_make(Gpu& gpu, Surroundings& sky, const ModelSettings& settings, bool rains, DayMade made = {});
// In space: these bodies stand there from the next frame on, in place of the one planet of the settings. Say them once a frame and always in the same order: how each has moved follows from that.
void surroundings_say(Surroundings& sky, const SpaceBodies& bodies);
// With a time of day, in every frame, before anybody reads the sky. Moves hour and clouds on. True: the light is not that of the frame before.
bool surroundings_draw(Gpu& gpu, Surroundings& sky, const SceneFrame& frame, ModelSettings& settings, bool rains);

// What they are in this frame.
const Environment& environment_now(const Surroundings& sky, const ModelSettings& settings);
SkyColours colours_now(const Surroundings& sky, const ModelSettings& settings);      // black by the older day
glm::vec3 to_light(const Surroundings& sky, const ModelSettings& settings);          // sun or moon
PathLight light_now(const Surroundings& sky, const ModelSettings& settings);
AirNearData air_now(const Surroundings& sky, const ModelSettings& settings);
CloudShade shade_now(const Surroundings& sky, const ModelSettings& settings);         // of its clouds, over the land
// On top of the exposure that somebody chose: what the hour asks for. Not for the debug views of surfaces.
float stops_of_the_hour(const Surroundings& sky, const ModelSettings& settings);
// How strongly areas come closer to each other (base/local_tone.h) in this light, unless somebody has said that it is always the same.
float local_tone_now(const Surroundings& sky, const ModelSettings& settings);
