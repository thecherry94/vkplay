// Clouds, painted into the sky: seen from the ground, not to be flown through.
// They are looked through once for every direction of the upper half of the
// sky, a few tiles per frame, and kept as a square map that says how much of each light comes
// from there (shaders/clouds.slang; what lies where on it: shaders/cloud_map.slang). The sky of the day (day_sky.h) lights that map
// anew in every frame and moves it with the wind, so clouds light the scene, stand in
// puddles, and cover the sun. The way Gran Turismo 7 does it (Yasutomi and Suzuki 2023).
//
// Three maps: two that are shown, blended from the older to the newer one, while the
// third is being made. When it is done it becomes the newer one, and as the blend
// has just arrived there, nothing jumps.
#pragma once

#include "base/buffer.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"

#include <glm/glm.hpp>

struct CloudSettings {
    float amount = 0.0f;        // share of the sky that is covered; 0: none, and nothing is done
    float wind = 10.0f;         // metres per second, up there
    float wind_from = 270.0f;   // compass: from the west
    float height = 1.3f;        // of the lower side, kilometres
    bool operator==(const CloudSettings&) const = default;
};
CloudSettings clouds_checked(CloudSettings settings);

constexpr float kCloudDepth = 2.2f;         // kilometres from the lowest to the highest a cloud can reach
constexpr float kCloudLost = 45.0f;         // light lost per kilometre inside: 0.7 times that at the lower side, 2.7 times a kilometre further up
constexpr glm::uvec2 kCloudMap = {1536, 1536};   // a texel is as wide as a pixel of a 1920 x 1080 picture at the horizon, and twice as wide overhead
constexpr uint32_t kCloudFrames = 256;      // until a map is new
// The height at which one looks for a cloud first, before the map has said how high it is: that of the undersides. A share of kCloudDepth.
constexpr float kCloudSeen = 0.12f;

// Must match CloudField in shaders/cloud_shape.slang.
struct CloudField {
    glm::vec4 layer = {}, offset = {};
};
// Must match CloudFrame in shaders/clouds.slang.
struct CloudFrame {
    CloudField field;
    VkDeviceAddress map = 0, unused = 0;
    glm::vec4 to_light = {};
    glm::uvec4 size = {}, work = {};
    glm::vec4 land = {};
};
// seconds: how long the wind has blown. north: as DaySettings::north. eye: where one stands, x and z in metres; a map shows the sky from there.
// Without it: clouds as they lie over the world.
CloudField cloud_field(const CloudSettings& checked, double seconds, float north, glm::vec2 eye = {});
// Maps are made for a place on a grid this wide. Otherwise every step of somebody who walks while the clock is held would mean new maps.
constexpr float kMapPlaces = 16.0f;
glm::vec2 cloud_map_eye(glm::vec2 eye);
// cloud_map.slang, line by line: from a direction above the horizon to a place on the map, 0 to 1 each, and back.
glm::vec2 cloud_map_place(glm::vec3 direction);
glm::vec3 cloud_map_direction(glm::vec2 place);

// Which map is what, and how far the work is. All of it follows from the clock, not from how fast the card is.
struct CloudTurns {
    uint32_t older = 0, newer = 1, making = 2;
    uint32_t done = 0, frames = kCloudFrames;   // of the map that is being made: pieces that are finished, and frames it takes
    uint32_t before = 0;                        // the pieces that were finished before this frame: as far has the blend come
    CloudField fields[3];                       // what each map was made for,
    glm::vec3 lights[3] = {};                   //   and lit from where
    glm::vec2 last = {};                        // where the clouds were in the last frame, as CloudField::offset
    bool fresh = true;                          // there is no map yet
};
struct CloudWork {
    uint32_t first = 0, count = 0;              // pieces: each every fourth tile of a row
    bool all = false;                           // of two maps at once, and somebody has to wait for them
};
// moved: by how much the light has turned since the last frame, radians. A map is not to be lit from a
// place more than about two degrees away, nor to be pushed aside by more than a few hundred metres, so a clock that races and a storm make maps faster.
CloudWork cloud_turn(CloudTurns& turns, const CloudField& now, glm::vec3 to_light, float moved);
// Both maps that are shown are what one would make now: the clock is held and the light stands still. Then
// there is nothing to do, and pictures that are added up for a reference stay the same.
bool clouds_rest(const CloudTurns& turns, const CloudField& now, glm::vec3 to_light);
// 0: the older map alone, 1: the newer one.
float cloud_blend(const CloudTurns& turns, uint32_t mistake = 0);
// Somebody wants other clouds, and the sky fades into them within three seconds. As they are on the way there, for their shadows on the land: `now`, but only as many clouds as one sees.
CloudField clouds_shown(const CloudTurns& turns, const CloudField& now);

// Deliberate mistakes: a finished map is shown at once; the wind is forgotten when a map is
// read; the sun shines through clouds; the clouds in the sky are always those over the middle of the world, wherever one goes;
// the shadows of other clouds are on the land before one sees them.
constexpr uint32_t kBreakCloudsJump = 407, kBreakNoWind = 408, kBreakSunThroughClouds = 409, kBreakSkyStaysBehind = 761, kBreakShadowsFirst = 763;

// Shadows of clouds on the land: a map from above, one for each frame, 16 km wide. Must match CloudShade in shaders/cloud_shade.slang; all 0: none.
struct CloudShade {
    glm::vec4 light = {}, place = {};
    VkDeviceAddress map = 0, unused = 0;
};
constexpr uint32_t kShadeSide = 256;        // texels
constexpr float kShadeTexel = 64.0f;        // metres

struct Clouds {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline march = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    GpuImage lumps, wisps;                      // noise with three dimensions,
    VkPipeline make_lumps = VK_NULL_HANDLE, make_wisps = VK_NULL_HANDLE;   //   and what makes it, until it is made
    GpuBuffer maps[3];                          // kCloudMap, 8 bytes each
    GpuBuffer frames[kFramesInFlight];          // CloudFrame
    VkPipeline shade = VK_NULL_HANDLE;          // made when shadows are first wanted,
    GpuBuffer shades[kFramesInFlight], shade_frames[kFramesInFlight];      //   and so are these
    CloudTurns turns;
    CloudWork work;                             // of this frame
};
bool clouds_create(Gpu& gpu, Clouds& out);
bool clouds_noise(Gpu& gpu, Clouds& clouds);    // once, before the first clouds; blocks until it is done
void clouds_destroy(Gpu& gpu, Clouds& clouds);
// The two maps that are shown, complete, before anything is shown. Blocks. eye: height, kilometres.
bool clouds_begin(Gpu& gpu, Clouds& clouds, float eye);
// Records this frame's tiles. Nobody reads them before a later frame, and they read only what never
// changes: so this may run beside whatever else the card has to do.
void clouds_draw(Gpu& gpu, Clouds& clouds, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, float eye);
// Records this frame's map of shadows, around `centre`, for clouds as they are `now`. light: the sun's where it shines. Compute shaders may read it afterwards.
bool clouds_shade(Gpu& gpu, Clouds& clouds, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const CloudField& now, glm::vec3 to_light, glm::vec3 light, glm::vec3 centre, uint32_t mistake,
                  CloudShade& out);
