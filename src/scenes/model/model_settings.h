// Everything about the model scene that somebody can choose, by --set or in the panel. What the scene
// works out for itself is in model_scene.cpp.
#pragma once

#include "base/accel_plan.h"   // kRefits
#include "base/auto_exposure.h"
#include "base/bloom.h"
#include "base/clouds.h"
#include "base/compact_triangles.h"
#include "base/day_sky.h"
#include "base/denoiser.h"
#include "base/fast_paths.h"
#include "base/fog.h"
#include "base/guides.h"
#include "base/model_data.h"
#include "base/moving_shadows.h"
#include "base/night_sky.h"
#include "base/particles.h"
#include "base/realtime_paths.h"
#include "base/steam.h"

#include <cstdint>
#include <optional>
#include <string_view>

// The views: 0 the lit picture, 1 to 8 surfaces, 9 to 18 parts of the real-time paths.
constexpr int kLastSurfaceView = 8, kShadowView = 18, kLastView = kShadowView;
constexpr int kMaxShadowRays = 64;

struct ModelSettings {
    int renderer = 0;           // 0: G-buffer, 1: path tracer, 2: G-buffer lit by real-time paths
    int view = 0;
    int mistake = 0;            // --set break: a deliberate one, see lighting.slang and pathtrace.slang

    // Between the finished light and the screen.
    float exposure = 0.0f;      // stops; on top of the automatic ones, if they are on
    bool auto_exposure = false;
    ExposureSettings metering;  // for that
    BloomSettings bloom;
    int tonemapper = 0;

    int upscaler = 0;           // UpscalerKind
    int quality = 1;            // UpscalerQuality, for DLSS and Ray Reconstruction
    float scale = 1.0f;         // render size / output size, for our own upscaler
    float mip_bias = 0.0f;      // on top of what the scale asks for
    int reflections = static_cast<int>(ReflectionGuide::ThroughMirrors);   // what Ray Reconstruction is told about mirrors

    // How the G-buffer is filled.
    bool culling = true;
    bool depth_first = true;
    std::optional<bool> view_rays;     // by rays; if nobody has said, where there is much to draw

    // Sun, sky and night.
    float sun_azimuth = 47.49f, sun_elevation = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength = 3.0f;
    float sun_size = 0.0f;      // apparent diameter in degrees; the real one is 0.53
    int shadow_rays = 1;        // per pixel; more only matter for a sun with a size
    float sky = 1.0f;           // strength of the light from the surroundings
    bool night = false;
    NightSky night_sky;
    float moon = 0.0f;          // its strength; it takes the sun's place at night

    // A time of day.
    float time_of_day = -1.0f;  // hours; negative: the older sky, whose sun stands where one puts it
    double day_hours = 0.0;     // no setting: how far the day has come since time_of_day was set
    float day_speed = 0.0f;     // how many times faster than a real day; 0: time stands still
    DaySettings day;            // latitude, day of the year, north, haze
    CloudSettings clouds;       // their amount is that of night_sky
    bool cloud_shadows = false; // they travel over the land; else the sun is everywhere as bright as for the camera
    bool air = true;            // before far things

    // Weather, water, fire.
    FogSettings fog;
    SteamSettings steam;
    float rain = 0.0f, wet = -1.0f;    // wet below 0: as the rain is
    // Which of the two when it rains. 2: rings always as a matter of the surfaces, as the reference has them.
    int rings = 1;
    bool streaks = true, splashes = true, drips = true, pane_drops = true;
    bool waves = true;
    bool wind = false;          // gusts, whose strength is in particles.txt beside the model
    float breeze = 0.8f;        // how hard the wind blows over land: 1 is a fresh breeze
    bool particles = false;     // fire and sparks
    ParticleSettings fire;

    // What moves.
    float hold = -1.0f;         // --set time: the moment to show, in seconds; negative: time goes on
    float speed = 1.0f;         // --set animate: 0 = everything rests, 1 = as in the file
    bool bend_unseen = false;   // also those whom nobody can see (unwatched.h)
    uint32_t refits = kRefits;  // between two builds of what bends; 0: never anew

    // Only before the scene is created: how it is made.
    bool compress_textures = true;
    std::optional<bool> impatient;             // show new textures before they are compressed; if nobody has said, only in a window
    ShareTriangles share_triangles = ShareTriangles::IfMany;
    bool people = false;                       // whoever people.txt beside the model puts into the streets
    uint32_t copies = 1;                       // the model so many times beside each other
    uint32_t animation = kAllAnimations;       // which of the file's plays; decided when it is loaded

    // Paths, for renderers 1 and 2.
    FastChoice fast;            // --set fast and its parts
    int seed = 0;
    bool choose_lights = true;  // choose lamps on purpose, not only find them by chance
    std::optional<bool> light_regions;         // from a table of the region one stands in
    bool by_region() const { return light_regions.value_or(renderer == 2); }   // the reference stays simple
    // The reference.
    int bounces = 8, samples_per_frame = 1;
    int samples = 0;            // per pixel, then stop; 0: 64 in a screenshot, no end in a window
    int light_candidates = 8;   // points on lamps looked at for each that is chosen
    float most_light = 0.0f;    // of one path; 0: no limit
    bool sun_by_chance = false;
    bool furnace = false;
    bool sweep = false;         // see kSweep
    // Real-time paths.
    RealtimeSettings realtime;
    bool add_up = false;        // show the mean of all frames, without a filter: for tests
    bool denoise = true;
    DenoiserSettings denoiser;
    bool moving_shadows = false;
    MovingShadowSettings shadows;
};

// Changes one of them by its name. False if there is no such name.
bool model_setting_set(ModelSettings& settings, std::string_view name, float value);
