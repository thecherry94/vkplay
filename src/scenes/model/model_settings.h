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
#include "base/growth.h"
#include "base/guides.h"
#include "base/local_tone.h"
#include "base/model_data.h"
#include "base/moving_shadows.h"
#include "base/night_sky.h"
#include "base/space_sky.h"
#include "base/particles.h"
#include "base/realtime_paths.h"
#include "base/steam.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// The views: 0 the lit picture, 1 to 8 surfaces, 9 to 18 parts of the real-time paths.
constexpr int kLastSurfaceView = 8, kShadowView = 18, kLastView = kShadowView;
constexpr int kMaxShadowRays = 64;

constexpr int kStreamIfLarge = 3;
struct ModelSettings {
    int renderer = 0;           // 0: G-buffer, 1: path tracer, 2: G-buffer lit by real-time paths
    int view = 0;
    int mistake = 0;            // --set break: a deliberate one, see lighting.slang and pathtrace.slang
    // Views 1 to 8 show the G-buffer, whichever renderer is chosen; those from 9 on show parts of the real-time paths.
    bool path_tracing() const { return renderer == 1 && view == 0; }
    bool realtime_paths() const { return renderer == 2 && (view == 0 || view > kLastSurfaceView); }

    // Between the finished light and the screen.
    float exposure = 0.0f;      // stops; on top of the automatic ones, if they are on
    bool auto_exposure = false;
    ExposureSettings metering;  // for that
    BloomSettings bloom;
    LocalToneSettings local_tone;   // bright and dark areas closer to each other: at most so much,
    bool tone_by_sun = true;        // and how much of it depends on the light outside; else it is all of it
    int tonemapper = 0;

    int upscaler = 0;           // UpscalerKind
    int quality = 1;            // UpscalerQuality, for DLSS and Ray Reconstruction
    uint32_t render_lines = 0;  // so many instead, whatever the size of the output; 0: as `quality` says
    float scale = 1.0f;         // render size / output size, for our own upscaler
    float mip_bias = 0.0f;      // on top of what the scale asks for
    float shine_spread = 0.0f;  // a small round mirror looks as rough as its normal turns within so much of a pixel that is shown (spread.slang); with renderer 2
    int reflections = static_cast<int>(ReflectionGuide::ThroughMirrors);   // what Ray Reconstruction is told about mirrors

    // How the G-buffer is filled.
    bool culling = true;
    bool depth_first = true;
    std::optional<bool> view_rays;     // by rays; if nobody has said, where there is much to draw
    bool by_view_rays(bool much_to_draw) const { return view_rays.value_or(much_to_draw); }

    // Sun, sky and night.
    float sun_azimuth = 47.49f, sun_elevation = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength = 3.0f;
    float sun_size = 0.0f;      // apparent diameter in degrees; the real one is 0.53
    int shadow_rays = 1;        // per pixel; more only matter for a sun with a size
    float sky = 1.0f;           // strength of the light from the surroundings
    bool night = false;
    NightSky night_sky;
    float moon = 0.0f;          // its strength; it takes the sun's place at night
    bool space = false;         // no sky at all: black, stars, and a planet (base/space_sky.h)
    float planet_degrees = 60.0f, planet_azimuth = 200.0f, planet_elevation = -25.0f, star_light = 1.0f, nebulae = 1.0f;
    bool planet_ring = true;

    // A time of day.
    float time_of_day = -1.0f;  // hours; negative: the older sky, whose sun stands where one puts it
    double day_hours = 0.0;     // no setting: how far the day has come since time_of_day was set
    float hour() const { return static_cast<float>(std::fmod(time_of_day + day_hours, 24.0)); }
    float day_speed = 0.0f;     // how many times faster than a real day; 0: time stands still
    DaySettings day;            // latitude, day of the year, north, haze
    CloudSettings clouds;       // their amount is that of night_sky
    bool cloud_shadows = false; // they travel over the land; else the sun is everywhere as bright as for the camera
    bool air = true;            // before far things

    // Weather, water, fire.
    FogSettings fog;
    SteamSettings steam;
    float age = 1.0f;                  // how used things look that ask for it, 0 to 1 (base/ages.h)
    float rain = 0.0f, wet = -1.0f;    // wet below 0: as the rain is
    float wetness() const { return wet >= 0.0f ? wet : rain > 0.0f ? 1.0f : 0.0f; }     // things may be wet after the rain, too
    // Which of the two when it rains. 2: rings always as a matter of the surfaces, as the reference has them.
    int rings = 1;
    bool streaks = true, splashes = true, drips = true, pane_drops = true;
    bool waves = true;
    bool wind = false;          // gusts, whose strength is in particles.txt beside the model
    float breeze = 0.8f;        // how hard the wind blows over land: 1 is a fresh breeze
    bool particles = false;     // fire and sparks
    bool grow = true;           // plants around the camera, if there is a map of them beside the model
    GrowthReach reach;
    float grow_drift = 0;       // metres a second; for tools/measure/growing.py
    ParticleSettings fire;

    // What moves.
    float hold = -1.0f;         // --set time: the moment to show, in seconds; negative: time goes on
    float speed = 1.0f;         // --set animate: 0 = everything rests, 1 = as in the file
    float torch = 0;            // light of the one in the hand of whoever looks; 0: none, or it is off
    bool file_lamps = true;     // those of the file that have no triangles
    bool lamps_apart = false;   // their light goes past the denoiser (RealtimeSettings::free_apart)
    bool glances = false;       // people look at the camera for a moment when it comes close
    bool make_way = false;      // and go round it when it stands in their way
    bool bend_unseen = false;   // also those whom nobody can see (unwatched.h), and far trees like near ones (wind_pace in sway.h)
    uint32_t refits = kRefits;  // between two builds of what bends; 0: never anew

    // Only before the scene is created: how it is made.
    bool compress_textures = true;
    std::optional<bool> impatient;             // show new textures before they are compressed; if nobody has said, only in a window
    ShareTriangles share_triangles = ShareTriangles::IfFew;
    int stream = kStreamIfLarge;               // 1: textures only as fine as one sees them from here, and the rest from the disk while one walks (texture_stream.h). Without a
                                               // window each frame waits for them, so that pictures do not depend on a disk; 2: not even then, for measurements.
                                               // kStreamIfLarge: like 1 in a window, if all together would take more than kWorthStreaming
    int texture_memory = 512;                  // MiB that they may take then
    bool blades_bend = false;                  // the wind bends grass blade by blade, where the file says so; otherwise squares of it lean and tremble (sway.h)
    bool round = true;                         // the sun sees round things of few triangles as round (roundness.h)
    bool people = false;                       // whoever people.txt beside the model puts into the streets
    uint32_t copies = 1;                       // the model so many times beside each other
    uint32_t animation = kAllAnimations;       // which of the file's plays; decided when it is loaded

    // Paths, for renderers 1 and 2.
    FastChoice fast;            // --set fast and its parts
    // FastFeature. by_itself: whether to be fast if nobody has said. Real-time paths are, but for their exact mean.
    uint32_t fast_paths(bool by_itself, const FastBuilt& built) const { return fast_now(fast, by_itself || (renderer == 2 && !add_up), renderer == 2, built); }
    int seed = 0;
    bool choose_lights = true;  // choose lamps on purpose, not only find them by chance
    std::optional<bool> light_regions;         // from a table of the region one stands in
    bool by_region() const { return light_regions.value_or(renderer == 2); }   // the reference stays simple
    float seldom_lamps = 1;     // where lamps are nothing beside daylight, real-time paths seldom ask for one (light_noticed); 0: always, 1e6: seldom nearly everywhere, for tests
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

// book-begin: setting
constexpr float kNoLimit = std::numeric_limits<float>::infinity();
// Between what a setting stays: less becomes `least`, more becomes `most`.
struct Limits {
    float least = -kNoLimit, most = kNoLimit;
    std::optional<float> below;     // what less than `least` becomes instead, where that means "none" or "as it is by itself"
};
constexpr Limits kAny;              // it is not looked at here, but where it is used
constexpr Limits kYesNo = {0, 1};   // 0: no, everything else: yes

// A setting by its name: what --set takes, what --help says of it, and where it is kept.
struct ModelSetting {
    std::string_view name;          // empty: a heading of the list, which is in `words`
    Limits limits;
    const char* words;
    std::variant<std::monostate, bool*, std::optional<bool>*, int*, uint32_t*, float*, ShareTriangles*> value;
    Limits slider;                  // how far the panel goes, where that is not as far as --set
};
// All of them, but for `fast` and its parts, which are in kFastSwitches (fast_paths.h).
std::vector<ModelSetting> model_settings(ModelSettings& settings);
// book-end: setting
// Changes one of them by its name. False if there is no such name.
bool model_setting_set(ModelSettings& settings, std::string_view name, float value);
// The list for --help, with what they are if nobody says anything.
std::string model_settings_help();
