// The sky at a time of day: where the sun stands, what the air makes of its
// light (base/air.h), the night that shows when it is gone (night_sky.h). It
// lights the scene through the same tables as a photograph (environment.h),
// but here the GPU makes picture and tables, again and again while the clock
// runs: a slice of the picture per frame, so that no frame has to wait.
// shaders/day_sky.slang.
//
// Real light. A clear noon is ten million times as bright as a clear night, and
// a street under lamps lies between them. So the numbers here are true to each
// other, and the picture has to be exposed for its hour, as with a camera:
// DayMoment::stops. Our night sky is an exception: it is as bright as in films.
#pragma once

#include "base/air.h"
#include "base/clouds.h"
#include "base/environment.h"
#include "base/gpu_timers.h"
#include "base/night_sky.h"

#include <vector>

struct DaySettings {
    float hours = 12.0f;        // sun time, 0 to 24: at 12 the sun is highest
    float latitude = 48.0f;     // degrees north
    float day = 80.0f;          // of the year. 80: the sun rises at 6 and sets at 18, everywhere
    float north = 180.0f;       // where north is in the scene, as an azimuth like the sun's: 0 is +Z, 90 is +X
    float haze = kUsualHaze;
    NightSky night;
    float moon = 0.0f;          // its strength; it stands still
    glm::vec3 to_moon = {0, 1, 0};
    CloudSettings clouds;
    double wind_seconds = 0.0;  // how long the wind has blown
    glm::vec2 eye = {};         // where one stands under the clouds, x and z in metres
    bool operator==(const DaySettings&) const = default;
};
DaySettings day_settings_checked(DaySettings settings);

// One unit of light on a surface is about 13 lux, what a lamp gives a street;
// the sun outside the air gives 128 000.
constexpr float kSunStrength = 10000.0f;

// Must match AirNear in shaders/air_near.slang: that of air.h per metre, as bright as the scene's sun. All 0: no such air.
struct AirNearData {
    glm::vec4 lost = {}, clear = {}, molecules = {}, haze = {};
};
// What the processor knows about a moment.
struct DayMoment {
    glm::vec3 to_sun = {0, 1, 0};     // also when it is below the horizon
    glm::vec3 to_light = {0, 1, 0};   // the one strong light far away: the sun, or by night the moon
    glm::vec3 light = {};             // what arrives from it, for a surface that faces it
    glm::vec3 clear_light = {};       // and what does where no cloud stands before it
    SkyColours sky = {};              // the light of the sky for a renderer that does not follow paths
    glm::vec3 floor = {};             // what a white level ground sends back,
    glm::vec3 sky_floor = {};         //   and what of it comes from the sky
    glm::vec3 cloud_sun = {}, cloud_above = {}, cloud_below = {};   // what lights the clouds: the strong light as it is up there, the mean of the sky above, and of what lies below
    float open = 1.0f;                // share of the light that clouds let through, on the whole
    AirNearData air;                  // before the hills
    float stops = 0.0f;               // how to expose a picture at this hour: 0 by night, -11 at noon
    float steam = 1.0f;               // share of steam that one sees: warm dry air by day takes it up before it has gone far
};
// What clouds leave of it, as the GPU has seen in the picture itself.
struct CloudCover {
    float sun = 1.0f;                 // share of the strong light that comes through
    float open = 1.0f;                // share of the sky without clouds, as level ground sees it
};
// night_colours: sky_colours of the night's picture.
DayMoment day_moment(const AirTables& tables, const DaySettings& settings, const SkyColours& night_colours, CloudCover cover = {});
// Stops for so much light on the ground. A photographer would make noon and dusk alike; here
// a little of the difference stays, and where lamps take over nothing is changed any more.
float day_stops(float light_on_ground);

constexpr glm::uvec2 kDayPicture = {2048, 1024}, kDayCells = {256, 128};
constexpr uint32_t kDaySlices = 8;          // frames until the whole picture is new
constexpr glm::uvec2 kAirView = {128, 160}; // VIEW in day_sky.slang

// Must match AirData in shaders/air.slang.
struct AirData {
    glm::vec4 molecules, haze_scattered, haze_lost, ozone;
    glm::vec4 red, green, blue;
    VkDeviceAddress sunlight = 0, around = 0;
};
// Must match DayFrame in shaders/day_sky.slang.
struct DayFrame {
    AirData air;
    VkDeviceAddress view = 0, picture = 0, columns = 0, rows = 0, night = 0, older = 0, newer = 0, report = 0;
    glm::vec4 to_sun = {}, floor_light = {};
    glm::uvec4 size = {}, work = {};
    glm::vec4 moved = {}, risen = {}, cloud_sun = {}, cloud_above = {}, cloud_below = {}, to_light = {};
    glm::uvec4 map = {};
};
AirData air_data(const Air& air);
// The sky without a sun, over land; alpha: land_image.
std::vector<glm::vec4> day_night_image(NightSky night);
DayFrame day_frame(const Air& air, const DaySettings& settings, const DayMoment& moment, uint32_t mistake);
// Where things lie in the buffer of an Environment that is made on the GPU.
Environment day_environment_layout(VkDeviceSize& size);
// The part of `rows` that never changes, after `kDayCells.y` entries: the edges of the rows.
std::vector<glm::vec2> day_row_edges();

// What is done in a frame. A round of nine frames: eight paint a slice each, all for the moment at which the
// round began, and the ninth makes the tables for choosing directions, which takes as long as painting.
struct DayWork {
    uint32_t first = 0, count = 0;   // rows of cells to paint
    bool air = false;                // first walk through the air
    bool tables = false;             // afterwards make the tables
    bool any() const { return count > 0 || tables; }
};
struct DayProgress {
    glm::vec3 to_sun = {};      // for which the air was walked through last
    bool new_air = false;       // in this round
    uint32_t step = 0;          // of the round; 0: none is on its way
    bool fresh = true;          // nothing is painted
};
// Everything at once at first and after a jump, a round while something changes, then nothing. drift: clouds are
// on their way, which begins the next round as soon as one is done.
DayWork day_work(DayProgress& progress, glm::vec3 to_sun, bool drift = false);
// The clouds as one sees them: from exactly where one stands, or from the place for which a map is made now.
CloudField clouds_from_here(const DaySettings& settings, bool for_a_map);
// What the shader has to know about the two maps of clouds in this frame. now: from exactly where one stands.
void day_clouds(DayFrame& frame, const CloudTurns& turns, const CloudField& now, const DayMoment& moment, uint32_t mistake);

// Deliberate mistakes: the pass that paints does not wait for the one that has walked through the air; the air before
// hills knows nothing of the clouds above it.
constexpr uint32_t kBreakSkyWaitsNot = 406, kBreakAirInTheSun = 683;

struct DaySky {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline air = VK_NULL_HANDLE, paint = VK_NULL_HANDLE, cells = VK_NULL_HANDLE, columns = VK_NULL_HANDLE, rows = VK_NULL_HANDLE, chances = VK_NULL_HANDLE, cover = VK_NULL_HANDLE;
    GpuBuffer reports[kFramesInFlight];     // vec4, of cs_cover
    GpuBuffer frames[kFramesInFlight];      // DayFrame
    GpuBuffer tables, view, night;
    Environment environment;                // the picture and its tables
    AirTables air_tables;
    SkyColours night_colours;
    DaySettings made;                       // haze and night: what the buffers were made for
    DayProgress progress;
    DayMoment painted;                      // the moment of this round
    Clouds clouds;                          // made when there first are any
    CloudCover seen;                        // of the newest frame that has finished
    glm::vec3 lit_from = {};                // the strong light of the frame before,
    glm::vec2 seen_from = {};               //   and where one stood
};
bool day_sky_create(Gpu& gpu, DaySky& out);
void day_sky_destroy(Gpu& gpu, DaySky& sky);
// What takes the processor a while. It needs no GPU, so another thread can make it when a program starts.
struct DayMade {
    DaySettings of;
    AirTables air;
    std::vector<glm::vec4> night;
    SkyColours night_colours;
};
DayMade day_make(const DaySettings& settings);
// Makes what depends on the haze and on the night anew if they have changed; then the GPU has to be idle:
// day_sky_changes says so beforehand. made: if somebody has done the work already.
bool day_sky_changes(const DaySky& sky, const DaySettings& settings);
bool day_sky_prepare(Gpu& gpu, DaySky& sky, const DaySettings& settings, DayMade made = {});
// Before day_moment: how the clouds of this frame lie, and what is known about their cover. True: clouds are there.
bool day_sky_clouds(Gpu& gpu, DaySky& sky, uint32_t slot, const DaySettings& settings, glm::vec3 to_light);
// Records the passes that are due. Whoever reads `environment` in this frame comes after it.
// False: nothing was to be done.
bool day_sky_draw(Gpu& gpu, DaySky& sky, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const DaySettings& settings, const DayMoment& moment,
                  uint32_t mistake);
