#include "base/day_sky.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <numbers>
#include <utility>

namespace {

using glm::vec3;
using glm::vec4;

// Offsets as slangc lays DayFrame out behind an address.
static_assert(sizeof(AirData) == 128 && offsetof(DayFrame, view) == 128 && offsetof(DayFrame, to_sun) == 192 && offsetof(DayFrame, risen) == 272 && sizeof(DayFrame) == 368 && kFramesInFlight == 2);
static_assert(kDayPicture.x == 8 * kDayCells.x && kDayPicture.y == 8 * kDayCells.y && kDayCells.y % kDaySlices == 0);

constexpr float kJump = 0.002f;             // radians the sun may move in a frame before all rows are painted at once
constexpr float kJumpAside = 100.0f;         // metres in a frame: that is no walk
constexpr float kStill = 2e-5f;             // so far it has to move before anything is painted: a thousandth of a degree
constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

float luminance(vec3 c) { return glm::dot(c, vec3(0.2126f, 0.7152f, 0.0722f)); }

float smooth(float low, float high, float x)
{
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

}   // namespace

DaySettings day_settings_checked(DaySettings s)
{
    const auto within = [](float x, float least, float most, float otherwise) { return std::isfinite(x) ? std::clamp(x, least, most) : otherwise; };
    const auto around = [](float x, float all) { return std::isfinite(x) ? x - all * std::floor(x / all) : 0.0f; };
    s.hours = around(s.hours, 24.0f);
    s.latitude = within(s.latitude, -89.0f, 89.0f, 48.0f);
    s.day = within(s.day, 1.0f, 366.0f, 80.0f);
    s.north = around(s.north, 360.0f);
    s.haze = within(s.haze, 0.0f, 2.0f, kUsualHaze);
    s.night = night_sky_checked(s.night);
    s.moon = within(s.moon, 0.0f, 1000.0f, 0.0f);
    s.clouds = clouds_checked(s.clouds);
    s.wind_seconds = std::isfinite(s.wind_seconds) ? std::clamp(s.wind_seconds, 0.0, 1e7) : 0.0;
    return s;
}

// book-begin: stops
float day_stops(float light_on_ground)
{
    // As bright as our older day, whose sun of 3 and sky of 1 give a floor about 4.
    constexpr float kNoon = 8000.0f, kLikeThen = 4.0f, kStrength = 0.8f;
    const float exposure = kLikeThen / kNoon * std::pow(kNoon / std::max(light_on_ground, 1e-6f), kStrength);
    return std::log2(exposure / (1 + exposure));
}
// book-end: stops

// book-begin: moment
DayMoment day_moment(const AirTables& tables, const DaySettings& settings, const SkyColours& night, CloudCover cover)
{
    const DaySettings s = day_settings_checked(settings);
    const SunPlace place = sun_place(s.hours, s.latitude, s.day);
    const float elevation = glm::radians(static_cast<float>(place.elevation)), azimuth = glm::radians(s.north - static_cast<float>(place.compass));
    DayMoment m;
    m.to_sun = {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation)};
    const AirMoment air = air_moment(tables, m.to_sun.y);
    m.light = kSunStrength * air.sun;
    m.to_light = m.to_sun;
    // The moon takes over when the sun has set and nobody sees the change: both are dark in between.
    if (const float dark = smooth(4.0f, 9.0f, -static_cast<float>(place.elevation)); dark > 0) {
        m.light = dark * moon_light(s.moon);
        m.to_light = s.to_moon;
    }
    // Up where the clouds are the sun shines a little longer than down here.
    const float middle = s.clouds.height + 0.35f * kCloudDepth;
    m.cloud_sun = m.to_light == m.to_sun ? kSunStrength * vec3(air_rgb(air_sunlight(tables, middle, static_cast<double>(m.to_sun.y)))) : m.light;
    m.clear_light = m.light;
    m.light *= cover.sun;
    const vec3 sky = kSunStrength * air.floor, wall = kSunStrength * air.wall;
    // The land under broken clouds, roughly: where there is a gap the sun shines, elsewhere three
    // tenths of the light get through. It decides how the land looks, and the exposure.
    const float open = cover.open + 0.3f * (1 - cover.open);
    m.open = open;
    m.sky_floor = sky * open;
    m.floor = open * (sky + kSunStrength * air.sun * std::max(m.to_sun.y, 0.0f) / std::numbers::pi_v<float>);
    m.cloud_above = sky + night.zenith;
    m.cloud_below = 0.12f * m.floor + s.night.city * vec3(0.040f, 0.0253f, 0.0153f);     // streets light clouds as in night_sky.cpp
    // As sky_colours: the light on a floor, on a ceiling and on walls. Haze lies over the
    // ground below us, and makes it a little brighter.
    const vec3 ground = 0.16f * m.floor, horizon = glm::max(2.0f * (wall + 0.5f * ground) - ground, vec3(0));
    m.sky = {glm::max((sky - 0.3f * horizon) / 0.7f, vec3(0)) + night.zenith, horizon + night.horizon, ground + night.ground};
    // By night the air between here and the hills is as bright as the sky behind them.
    // The air before hills lies under the same clouds as that of the sky behind them (`shaded` in day_sky.slang): both get as much less light.
    const AirNear near_ground = air_near(tables, static_cast<double>(m.to_sun.y), static_cast<double>(open));
    const double strength = static_cast<double>(kSunStrength);
    m.air.lost = glm::vec4(glm::vec3(near_ground.lost / 1000.0), 1);
    m.air.clear = glm::vec4(glm::vec3(strength * near_ground.clear + glm::max(glm::inverse(air_rgb_matrix()) * glm::dvec3(night.horizon), 0.0)), 0);
    m.air.molecules = glm::vec4(glm::vec3(strength * near_ground.molecules), 0);
    m.air.haze = glm::vec4(glm::vec3(strength * near_ground.haze), 0);
    m.stops = day_stops(std::numbers::pi_v<float> * luminance(m.floor));
    m.steam = 1 - 0.7f * smooth(-8.0f, 4.0f, static_cast<float>(place.elevation));
    return m;
}
// book-end: moment

AirData air_data(const Air& air)
{
    const glm::dmat3 rows = glm::transpose(air_rgb_matrix()) * static_cast<double>(kSunStrength);
    const auto four = [](glm::dvec3 v) { return vec4(vec3(v), 0.0f); };
    return {.molecules = four(air.molecules), .haze_scattered = four(air.haze_scattered), .haze_lost = four(air.haze_lost), .ozone = four(air.ozone),
            .red = four(rows[0]), .green = four(rows[1]), .blue = four(rows[2])};
}

std::vector<vec4> day_night_image(NightSky night)
{
    night.land = true;
    const std::vector<vec3> light = night_sky_image(night, kDayPicture.x);
    const std::vector<float> land = land_image(kDayPicture.x);
    std::vector<vec4> image(light.size());
    for (size_t i = 0; i < image.size(); ++i) image[i] = vec4(light[i], land[i]);
    return image;
}

DayFrame day_frame(const Air& air, const DaySettings&, const DayMoment& moment, uint32_t mistake)
{
    return {
        .air = air_data(air),
        .to_sun = vec4(moment.to_sun, kLandEye),
        .floor_light = vec4(moment.floor, 1.0f),
        .size = {kDayPicture, kDayCells},
        .work = {0, kDayCells.y, mistake, 0},
    };
}

Environment day_environment_layout(VkDeviceSize& size)
{
    // Texels, the cells, a sum for each row of cells, the sum of all.
    const VkDeviceSize cells = VkDeviceSize{kDayCells.x} * kDayCells.y;
    const VkDeviceSize texels = (VkDeviceSize{kDayPicture.x} * kDayPicture.y + cells + kDayCells.y + 1) * sizeof(vec4);
    Environment e;
    e.columns_offset = texels;
    e.rows_offset = texels + cells * sizeof(glm::vec2);
    e.size = {kDayPicture, kDayCells};
    e.params = {0, 1, 1, 0};                // one sees the sun's disc
    size = e.rows_offset + (2 * kDayCells.y + 1) * sizeof(glm::vec2) + kFramesInFlight * sizeof(VkDeviceAddress);     // and where each frame's DayFrame lies, for eyes (environment_seen)
    return e;
}

std::vector<glm::vec2> day_row_edges()
{
    std::vector<glm::vec2> edges;
    for (uint32_t y = 0; y <= kDayCells.y; ++y) {
        const double half = 0.5 * std::numbers::pi * y / kDayCells.y, s = std::sin(half), c = y == kDayCells.y ? 0.0 : std::cos(half);
        edges.emplace_back(static_cast<float>(s * s), static_cast<float>(c * c));
    }
    return edges;
}

// book-begin: slice
DayWork day_work(DayProgress& p, vec3 to_sun, bool drift)
{
    const float moved = glm::length(to_sun - p.to_sun);
    if (p.fresh || !(moved <= kJump)) {
        p = {.to_sun = to_sun, .step = 0, .fresh = false};
        return {.first = 0, .count = kDayCells.y, .air = true, .tables = true};
    }
    if (p.step == 0) {
        if (!drift && moved <= kStill) return {};
        // A sun that creeps under drifting clouds adds up its way until it is worth a walk.
        p.new_air = moved > kStill;
        if (p.new_air) p.to_sun = to_sun;
    }
    constexpr uint32_t kRows = kDayCells.y / kDaySlices;
    const uint32_t step = p.step;
    p.step = (step + 1) % (kDaySlices + 1);
    if (step == kDaySlices) return {.tables = true};
    return {.first = step * kRows, .count = kRows, .air = step == 0 && p.new_air};
}
// book-end: slice

bool day_sky_create(Gpu& gpu, DaySky& out)
{
    if (!pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(VkDeviceAddress), out.layout)) return false;
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(DayFrame), kReadByAddress, true, frame)) return false;
    }
    const vec4 nothing_covered(1, 1, 0, 0);
    for (GpuBuffer& report : out.reports) {
        if (!buffer_create(gpu, sizeof(vec4), kReadByAddress, true, report) || !buffer_write(gpu, report, &nothing_covered, sizeof(vec4))) return false;
    }
    VkDeviceSize size = 0;
    Environment environment = day_environment_layout(size);
    std::vector<uint8_t> empty(size);       // light 0 and valid tables, whatever goes wrong later
    const std::vector<glm::vec2> edges = day_row_edges();
    std::memcpy(&empty[environment.rows_offset + kDayCells.y * sizeof(glm::vec2)], edges.data(), edges.size() * sizeof(glm::vec2));
    for (uint32_t i = 0; i < kFramesInFlight; ++i) std::memcpy(&empty[size - (kFramesInFlight - i) * sizeof(VkDeviceAddress)], &out.frames[i].address, sizeof(VkDeviceAddress));
    if (!buffer_create_with_data(gpu, kReadByAddress | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, empty.data(), size, environment.buffer)) return false;
    out.environment = environment;
    return buffer_create(gpu, VkDeviceSize{3} * kAirView.x * kAirView.y * sizeof(vec4), kReadByAddress, false, out.view) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_air", out.layout, out.air) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_paint", out.layout, out.paint) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_cells", out.layout, out.cells) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_columns", out.layout, out.columns) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_rows", out.layout, out.rows) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_chances", out.layout, out.chances) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_cover", out.layout, out.cover);
}

void day_sky_destroy(Gpu& gpu, DaySky& sky)
{
    for (VkPipeline pipeline : {sky.air, sky.paint, sky.cells, sky.columns, sky.rows, sky.chances, sky.cover}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (sky.layout) vkDestroyPipelineLayout(gpu.device, sky.layout, nullptr);
    for (GpuBuffer& frame : sky.frames) buffer_destroy(gpu, frame);
    for (GpuBuffer& report : sky.reports) buffer_destroy(gpu, report);
    if (sky.clouds.layout) clouds_destroy(gpu, sky.clouds);
    buffer_destroy(gpu, sky.tables);
    buffer_destroy(gpu, sky.view);
    buffer_destroy(gpu, sky.night);
    environment_destroy(gpu, sky.environment);
    sky = {};
}

bool day_sky_changes(const DaySky& sky, const DaySettings& settings)
{
    const DaySettings s = day_settings_checked(settings);
    return !sky.tables.buffer || !sky.night.buffer || s.haze != sky.made.haze || !(s.night == sky.made.night);
}

static void make_air(DayMade& made) { made.air = air_tables(air_with_haze(made.of.haze)); }

static void make_night(DayMade& made)
{
    EnvironmentData night;
    night.size = {kDayPicture, kDayPicture};
    night.texels = day_night_image(made.of.night);
    made.night_colours = sky_colours(night);
    made.night = std::move(night.texels);
}

DayMade day_make(const DaySettings& settings)
{
    DayMade made;
    made.of = day_settings_checked(settings);
    make_air(made);
    make_night(made);
    return made;
}

bool day_sky_prepare(Gpu& gpu, DaySky& sky, const DaySettings& settings, DayMade made)
{
    const DaySettings s = day_settings_checked(settings);
    const bool other_air = made.air.sunlight.empty() || made.of.haze != s.haze, other_night = made.night.empty() || !(made.of.night == s.night);
    made.of = s;
    if (!sky.tables.buffer || s.haze != sky.made.haze) {
        if (other_air) make_air(made);
        sky.air_tables = std::move(made.air);
        std::vector<vec4> both = sky.air_tables.sunlight;
        both.insert(both.end(), sky.air_tables.around.begin(), sky.air_tables.around.end());
        buffer_destroy(gpu, sky.tables);
        if (!buffer_create_with_data(gpu, kReadByAddress, both.data(), both.size() * sizeof(vec4), sky.tables)) return false;
    }
    if (!sky.night.buffer || !(s.night == sky.made.night)) {
        if (other_night) make_night(made);
        sky.night_colours = made.night_colours;
        buffer_destroy(gpu, sky.night);
        if (!buffer_create_with_data(gpu, kReadByAddress, made.night.data(), made.night.size() * sizeof(vec4), sky.night)) return false;
    }
    sky.made = s;
    sky.progress.fresh = true;
    return true;
}

CloudField clouds_from_here(const DaySettings& s, bool for_a_map) { return cloud_field(s.clouds, s.wind_seconds, s.north, for_a_map ? cloud_map_eye(s.eye) : s.eye); }

void day_clouds(DayFrame& frame, const CloudTurns& turns, const CloudField& now, const DayMoment& moment, uint32_t mistake)
{
    const vec4 older = now.offset - turns.fields[turns.older].offset, newer = now.offset - turns.fields[turns.newer].offset;
    frame.moved = {older.x, older.y, newer.x, newer.y};
    frame.risen = {older.z, newer.z, now.layer.x, now.layer.y};
    frame.cloud_sun = vec4(moment.cloud_sun, cloud_blend(turns, mistake));
    frame.cloud_above = vec4(moment.cloud_above, now.layer.x + kCloudSeen * now.layer.y);
    frame.cloud_below = vec4(moment.cloud_below, moment.open);
    frame.to_light = vec4(moment.to_light, 0.0087f);        // half a degree: with the rim of haze around the sun its cover fades in and out softly
    frame.map = {kCloudMap.x, 0, 0, 0};
}

// Where the shader finds what stays the same from frame to frame.
static void fill_places(const DaySky& sky, DayFrame& frame)
{
    frame.view = sky.view.address;
    frame.picture = sky.environment.buffer.address;
    frame.columns = frame.picture + sky.environment.columns_offset;
    frame.rows = frame.picture + sky.environment.rows_offset;
    frame.night = sky.night.address;
    frame.air.sunlight = sky.tables.address;
    frame.air.around = frame.air.sunlight + sky.air_tables.sunlight.size() * sizeof(vec4);
}

static void fill_clouds(const DaySky& sky, uint32_t slot, DayFrame& frame, const DaySettings& s, const DayMoment& moment, uint32_t mistake)
{
    const CloudTurns& turns = sky.clouds.turns;
    day_clouds(frame, turns, clouds_from_here(s, false), moment, mistake);
    frame.older = sky.clouds.maps[turns.older].address;
    frame.newer = sky.clouds.maps[turns.newer].address;
    frame.report = sky.reports[slot].address;
}

// book-begin: cover
bool day_sky_clouds(Gpu& gpu, DaySky& sky, uint32_t slot, const DaySettings& settings, vec3 to_light)
{
    const DaySettings s = day_settings_checked(settings);
    const auto read = [&](uint32_t from) {
        vmaInvalidateAllocation(gpu.allocator, sky.reports[from].allocation, 0, VK_WHOLE_SIZE);
        vec4 found;
        std::memcpy(&found, sky.reports[from].mapped, sizeof(found));
        sky.seen = {found.x, found.y};
    };
    if (s.clouds.amount <= 0) {
        if (!sky.clouds.turns.fresh) sky.progress.fresh = true;     // paint the sky without them, at once
        sky.clouds.turns.fresh = true;
        sky.clouds.work = {};
        sky.seen = {};
        return false;
    }
    if (!sky.clouds.layout && !clouds_create(gpu, sky.clouds)) {
        clouds_destroy(gpu, sky.clouds);    // all of it anew in the next frame
        return false;
    }
    if (!clouds_noise(gpu, sky.clouds)) return false;
    if (sky.clouds.work.count > 0) log_error("the clouds' tiles of the last frame were never recorded: clouds_draw is missing");
    // Whoever is suddenly somewhere else sees other clouds, and not those of here pushed aside.
    if (glm::length(s.eye - sky.seen_from) > kJumpAside) sky.clouds.turns.fresh = true;
    sky.seen_from = s.eye;
    const float moved = glm::length(to_light - sky.lit_from);
    sky.lit_from = to_light;
    const CloudField now = clouds_from_here(s, true);
    sky.clouds.work = cloud_turn(sky.clouds.turns, now, to_light, moved);
    if (!sky.clouds.work.all) {
        // Of the frame last recorded in this slot, which has finished. At rest nobody writes any more, and the two
        // slots may differ by a little: then what is known stays, or the sun would flicker between them.
        if (!clouds_rest(sky.clouds.turns, now, to_light)) read(slot);
        return true;
    }
    // The first clouds: nothing may be shown before they are there, and before it is known what they cover.
    vkDeviceWaitIdle(gpu.device);
    sky.progress.fresh = true;
    if (!clouds_begin(gpu, sky.clouds, kLandEye)) return false;
    DayMoment moment;
    moment.to_light = to_light;
    DayFrame frame = day_frame(sky.air_tables.air, s, moment, 0);
    fill_places(sky, frame);
    fill_clouds(sky, slot, frame, s, moment, 0);
    buffer_write(gpu, sky.frames[slot], &frame, sizeof(frame));
    const VkDeviceAddress address = sky.frames[slot].address;
    gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        vkCmdPushConstants(cmd, sky.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(address), &address);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, sky.cover);
        vkCmdDispatch(cmd, 1, 1, 1);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    });
    read(slot);
    const vec4 found(sky.seen.sun, sky.seen.open, 0, 0);
    for (GpuBuffer& report : sky.reports) buffer_write(gpu, report, &found, sizeof(found));
    return true;
}
// book-end: cover

// book-begin: draw
bool day_sky_draw(Gpu& gpu, DaySky& sky, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const DaySettings& settings, const DayMoment& moment,
                  uint32_t mistake)
{
    const bool clouds = !sky.clouds.turns.fresh;
    const DaySettings s = day_settings_checked(settings);
    const bool drift = clouds && !clouds_rest(sky.clouds.turns, clouds_from_here(s, true), moment.to_light);
    const DayWork work = day_work(sky.progress, moment.to_sun, drift);
    sky.environment.params.y = 1 / std::max(sky.seen.sun, 0.02f);
    sky.environment.params.x = std::numbers::pi_v<float> * luminance(moment.sky_floor);
    // Eyes read the maps of the clouds themselves, in every frame.
    sky.environment.params.w = clouds ? static_cast<float>(slot + 1) : 0.0f;
    if (!work.any() && !clouds) return false;
    if (work.count > 0 && work.first == 0) sky.painted = moment;
    DayFrame frame = day_frame(sky.air_tables.air, settings, sky.painted, mistake);
    frame.work.x = work.first;
    frame.work.y = work.count;
    fill_places(sky, frame);
    if (clouds) fill_clouds(sky, slot, frame, s, sky.painted, mistake);
    buffer_write(gpu, sky.frames[slot], &frame, sizeof(frame));
    if (!work.any()) return false;

    const uint32_t timer = gpu_timer_begin(timers, cmd, "sky");
    const VkDeviceAddress address = sky.frames[slot].address;
    vkCmdPushConstants(cmd, sky.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(address), &address);
    const auto pass = [&](VkPipeline pipeline, uint32_t x, uint32_t y) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatch(cmd, x, y, 1);
        if (pipeline != sky.air || mistake != kBreakSkyWaitsNot) compute_barrier(cmd);
    };
    compute_barrier(cmd);                   // the frame before may still read the picture
    if (work.air) pass(sky.air, kAirView.x / 8, kAirView.y / 8);
    if (work.count > 0) {
        pass(sky.paint, kDayPicture.x / 8, work.count);
        pass(sky.cells, kDayCells.x / 8, (work.count + 7) / 8);
    }
    if (work.tables) {
        pass(sky.columns, 1, kDayCells.y);
        pass(sky.rows, 1, 1);
        pass(sky.chances, kDayCells.x / 8, kDayCells.y / 8);
    }
    if (clouds) {
        pass(sky.cover, 1, 1);
        memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    }
    gpu_timer_end(timers, cmd, timer);
    return true;
}
// book-end: draw
