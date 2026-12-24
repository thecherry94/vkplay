#include "base/day_sky.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <numbers>

namespace {

using glm::vec3;
using glm::vec4;

// Offsets as slangc lays DayFrame out behind an address.
static_assert(sizeof(AirData) == 128 && offsetof(DayFrame, view) == 128 && offsetof(DayFrame, to_sun) == 176 && sizeof(DayFrame) == 240);
static_assert(kDayPicture.x == 8 * kDayCells.x && kDayPicture.y == 8 * kDayCells.y && kDayCells.y % kDaySlices == 0);

constexpr float kJump = 0.002f;             // radians the sun may move in a frame before all rows are painted at once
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
DayMoment day_moment(const AirTables& tables, const DaySettings& settings, const SkyColours& night)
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
    const vec3 sky = kSunStrength * air.floor, wall = kSunStrength * air.wall;
    m.floor = sky + kSunStrength * air.sun * std::max(m.to_sun.y, 0.0f) / std::numbers::pi_v<float>;
    // As sky_colours: the light on a floor, on a ceiling and on walls. Haze lies over the
    // ground below us, and makes it a little brighter.
    const vec3 ground = 0.16f * m.floor, horizon = glm::max(2.0f * (wall + 0.5f * ground) - ground, vec3(0));
    m.sky = {glm::max((sky - 0.3f * horizon) / 0.7f, vec3(0)) + night.zenith, horizon + night.horizon, ground + night.ground};
    m.stops = day_stops(std::numbers::pi_v<float> * luminance(m.floor));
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
    e.params = {0, 0, 1, 0};                // one sees the sun's disc
    size = e.rows_offset + (2 * kDayCells.y + 1) * sizeof(glm::vec2);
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
DaySlice day_slice(DayProgress& p, vec3 to_sun, bool& new_air)
{
    const float moved = glm::length(to_sun - p.to_sun);
    const bool all = p.fresh || !(moved <= kJump);
    new_air = p.fresh || !(moved <= kStill);
    if (new_air) {
        p.left = kDaySlices;                // every slice is out of date
        p.to_sun = to_sun;
    }
    p.fresh = false;
    if (all) {
        p.left = p.next = 0;
        return {0, kDayCells.y};
    }
    if (p.left == 0) return {};
    constexpr uint32_t kRows = kDayCells.y / kDaySlices;
    const DaySlice slice = {p.next * kRows, kRows};
    p.next = (p.next + 1) % kDaySlices;
    --p.left;
    return slice;
}
// book-end: slice

bool day_sky_create(Gpu& gpu, DaySky& out)
{
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(VkDeviceAddress)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &out.layout) != VK_SUCCESS) {
        log_error("cannot create the pipeline layout of the sky");
        return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(DayFrame), kReadByAddress, true, frame)) return false;
    }
    VkDeviceSize size = 0;
    Environment environment = day_environment_layout(size);
    std::vector<uint8_t> empty(size);       // light 0 and valid tables, whatever goes wrong later
    const std::vector<glm::vec2> edges = day_row_edges();
    std::memcpy(&empty[environment.rows_offset + kDayCells.y * sizeof(glm::vec2)], edges.data(), edges.size() * sizeof(glm::vec2));
    if (!buffer_create_with_data(gpu, kReadByAddress | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, empty.data(), size, environment.buffer)) return false;
    out.environment = environment;
    return buffer_create(gpu, VkDeviceSize{3} * kAirView.x * kAirView.y * sizeof(vec4), kReadByAddress, false, out.view) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_air", out.layout, out.air) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_paint", out.layout, out.paint) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_cells", out.layout, out.cells) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_columns", out.layout, out.columns) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_rows", out.layout, out.rows) &&
           compute_pipeline_create(gpu, "day_sky.spv", "cs_chances", out.layout, out.chances);
}

void day_sky_destroy(Gpu& gpu, DaySky& sky)
{
    for (VkPipeline pipeline : {sky.air, sky.paint, sky.cells, sky.columns, sky.rows, sky.chances}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (sky.layout) vkDestroyPipelineLayout(gpu.device, sky.layout, nullptr);
    for (GpuBuffer& frame : sky.frames) buffer_destroy(gpu, frame);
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

bool day_sky_prepare(Gpu& gpu, DaySky& sky, const DaySettings& settings)
{
    const DaySettings s = day_settings_checked(settings);
    if (!sky.tables.buffer || s.haze != sky.made.haze) {
        sky.air_tables = air_tables(air_with_haze(s.haze));
        std::vector<vec4> both = sky.air_tables.sunlight;
        both.insert(both.end(), sky.air_tables.around.begin(), sky.air_tables.around.end());
        buffer_destroy(gpu, sky.tables);
        if (!buffer_create_with_data(gpu, kReadByAddress, both.data(), both.size() * sizeof(vec4), sky.tables)) return false;
    }
    if (!sky.night.buffer || !(s.night == sky.made.night)) {
        EnvironmentData night;
        night.size = {kDayPicture, kDayPicture};
        night.texels = day_night_image(s.night);
        sky.night_colours = sky_colours(night);
        buffer_destroy(gpu, sky.night);
        if (!buffer_create_with_data(gpu, kReadByAddress, night.texels.data(), night.texels.size() * sizeof(vec4), sky.night)) return false;
    }
    sky.made = s;
    sky.progress.fresh = true;
    return true;
}

// book-begin: draw
bool day_sky_draw(Gpu& gpu, DaySky& sky, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const DaySettings& settings, const DayMoment& moment,
                  uint32_t mistake)
{
    bool new_air = false;
    const DaySlice slice = day_slice(sky.progress, moment.to_sun, new_air);
    if (slice.count == 0) return false;
    DayFrame frame = day_frame(sky.air_tables.air, settings, moment, mistake);
    frame.work.x = slice.first;
    frame.work.y = slice.count;
    frame.air.sunlight = buffer_address(gpu, sky.tables);
    frame.air.around = frame.air.sunlight + sky.air_tables.sunlight.size() * sizeof(vec4);
    frame.view = buffer_address(gpu, sky.view);
    frame.night = buffer_address(gpu, sky.night);
    frame.picture = buffer_address(gpu, sky.environment.buffer);
    frame.columns = frame.picture + sky.environment.columns_offset;
    frame.rows = frame.picture + sky.environment.rows_offset;
    buffer_write(gpu, sky.frames[slot], &frame, sizeof(frame));

    const uint32_t timer = gpu_timer_begin(timers, cmd, "sky");
    const VkDeviceAddress address = buffer_address(gpu, sky.frames[slot]);
    vkCmdPushConstants(cmd, sky.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(address), &address);
    const auto pass = [&](VkPipeline pipeline, uint32_t x, uint32_t y) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdDispatch(cmd, x, y, 1);
        compute_barrier(cmd);
    };
    compute_barrier(cmd);                   // the frame before may still read the picture
    if (new_air) pass(sky.air, kAirView.x / 8, kAirView.y / 8);
    pass(sky.paint, kDayPicture.x / 8, slice.count);
    pass(sky.cells, kDayCells.x / 8, (slice.count + 7) / 8);
    pass(sky.columns, 1, slice.count);
    pass(sky.rows, 1, 1);
    pass(sky.chances, kDayCells.x / 8, kDayCells.y / 8);
    gpu_timer_end(timers, cmd, timer);
    return true;
}
// book-end: draw
