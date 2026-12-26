// Tests the sky of the day (base/day_sky.h): the picture against the slow walk
// of base/air.cpp in double precision, the tables for choosing directions
// against the picture, a picture painted in slices against one painted at
// once, and a whole day without a jump.
//   test_day_sky --cpu    the shader translated to C++
//   test_day_sky          on the GPU, against the CPU
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/tests/day_sky_on_cpu.h"
#include "base/tests/environment_mirror.h"
#include "base/vk_util.h"

#include <glm/packing.hpp>

#include <cstdio>
#include <random>
#include <string>

using glm::dvec3;
using glm::vec3;

extern "C" void ask_air(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

std::string text(const char* format, auto... values)
{
    char line[256];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

double lum(dvec3 c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

const AirTables& tables()
{
    static const AirTables made = air_tables(air_with_haze(kUsualHaze));
    return made;
}

dvec3 texel_direction(uint32_t x, uint32_t y)
{
    const double down = kPi * (y + 0.5) / kDayPicture.y, around = 2 * kPi * ((x + 0.5) / kDayPicture.x - 0.5);
    return {std::sin(down) * std::sin(around), std::cos(down), -std::sin(down) * std::cos(around)};
}

vec3 texel(const EnvironmentData& e, uint32_t x, uint32_t y) { return vec3(e.texels[size_t{y} * kDayPicture.x + x]); }

DaySettings at_hour(float hours) { return {.hours = hours, .night = {.city = 0}}; }

// ---- The picture ------------------------------------------------------------------

// Every 97th texel against the walk through the air for its direction. Near the sun the haze's
// glow is steep, so there it matters that it is not read from a table.
double off_from_the_walk(const EnvironmentData& picture, const DayMoment& moment, double town, double& worst)
{
    double sum = 0;
    int count = 0;
    worst = 0;
    const dvec3 to_sun = moment.to_sun;
    for (uint32_t y = 3; y < kDayPicture.y; y += 13) {
        for (uint32_t x = y % 97; x < kDayPicture.x; x += 97) {
            const dvec3 d = texel_direction(x, y);
            if (std::abs(d.y) < 0.008) continue;     // the horizon itself lies between two rows
            const AirAlong ray = air_along(tables(), 0.05, d, to_sun);
            const auto rgb = [](dvec3 light) { return static_cast<double>(kSunStrength) * (air_rgb_matrix() * light); };
            dvec3 truth = rgb(ray.clear) + rgb(ray.haze) * haze_phase(glm::dot(d, to_sun));
            if (ray.ground) truth += ray.through * dvec3(moment.floor) * (town < 0.5 ? dvec3(0.055, 0.075, 0.035) : dvec3(0.150, 0.105, 0.080));
            const double off = std::abs(lum(dvec3(texel(picture, x, y))) / lum(glm::max(truth, 0.0)) - 1);
            sum += off * off;
            worst = std::max(worst, off);
            ++count;
        }
    }
    return std::sqrt(sum / count);
}

void picture(uint32_t mistake = 0)
{
    std::printf("the picture against the walk through the air\n");
    for (const float hour : {12.0f, 17.0f, 17.9f, 18.3f}) {
        const float town = hour > 17 ? 0.5f : 0.0f;
        CpuDaySky sky(tables(), std::vector<glm::vec4>(size_t{kDayPicture.x} * kDayPicture.y, {0, 0, 0, town}));
        const DayMoment moment = day_moment(tables(), at_hour(hour), {});
        sky.draw(at_hour(hour), moment, mistake);
        double worst = 0;
        const double off = off_from_the_walk(sky.made, moment, static_cast<double>(town), worst);
        expect(off < 0.01 && worst < 0.06, text("%.1f o'clock: %.2f %% off on average, %.1f %% at most", static_cast<double>(hour), 100 * off, 100 * worst));
    }
}

// ---- Tables -----------------------------------------------------------------------

// What the tables say about each cell: how likely it is, found by going through all slots.
void tables_agree(uint32_t mistake = 0)
{
    std::printf("choosing directions\n");
    for (const float hour : {12.0f, 17.8f, 19.0f}) {
        CpuDaySky sky(tables(), day_night_image({.stars = 1}));
        sky.draw(at_hour(hour), day_moment(tables(), at_hour(hour), {}), mistake);
        const EnvironmentData& e = sky.made;
        const uint32_t width = kDayCells.x, height = kDayCells.y;
        const auto likely = [](const glm::vec2* table, uint32_t count) {
            std::vector<double> chance(count);
            for (uint32_t i = 0; i < count; ++i) {
                const double own = std::min(1.0, static_cast<double>(table[i].x));
                chance[i] += own / count;
                chance[std::min(static_cast<uint32_t>(table[i].y), count - 1)] += (1 - own) / count;
            }
            return chance;
        };
        const std::vector<double> rows = likely(e.rows.data(), height);
        double worst = 0, whole = 0;
        for (uint32_t y = 0; y < height; ++y) {
            const std::vector<double> columns = likely(&e.columns[size_t{y} * width], width);
            const double solid = 2 * kPi / width * (std::cos(kPi * y / height) - std::cos(kPi * (y + 1) / height));
            for (uint32_t x = 0; x < width; ++x) {
                const double said = static_cast<double>(e.texels[size_t{kDayPicture.x} * kDayPicture.y + size_t{y} * width + x].w) * solid, found = rows[y] * columns[x];
                whole += said;
                worst = std::max(worst, std::abs(said - found) / std::max(found, 1e-7));
            }
        }
        expect(worst < 0.02 && std::abs(whole - 1) < 1e-3, text("%.1f o'clock: chances add up to %.5f and are at most %.2f %% wrong", static_cast<double>(hour), whole, 100 * worst));

        // The light that sampling finds is the light of the picture.
        double truth = 0, sum = 0, square = 0;
        for (uint32_t y = 0; y < kDayPicture.y; ++y) {
            const double solid = 2 * kPi / kDayPicture.x * (std::cos(kPi * y / kDayPicture.y) - std::cos(kPi * (y + 1) / kDayPicture.y));
            for (uint32_t x = 0; x < kDayPicture.x; ++x) truth += solid * lum(dvec3(texel(e, x, y)));
        }
        std::mt19937 random(5);
        const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
        constexpr int kSamples = 200000;
        struct Half {
            double sum = 0, square = 0;
            int count = 0;
            double off() const { return std::sqrt(square / count - sum * sum / count / count) / (sum / count); }
        } sky_half, land_half;
        for (int i = 0; i < kSamples; ++i) {
            const float u = next();
            const mirror::EnvironmentSample s = mirror::environment_sample(e, {u, next()});
            const double light = lum(dvec3(s.light)) / static_cast<double>(s.pdf);
            sum += light / kSamples;
            square += light * light / kSamples;
            Half& half = s.direction.y > 0 ? sky_half : land_half;
            half.sum += light;
            half.square += light * light;
            ++half.count;
        }
        const double error = std::sqrt((square - sum * sum) / kSamples);
        expect(std::abs(sum / truth - 1) < 4 * error / truth + 0.002, text("sampled light %.5f of the picture's, give or take %.5f", sum / truth, error / truth));
        // Single lamps in the far land are much smaller than a cell, so by night a direction chosen there hits
        // one or misses it: 76 % off, without lamps 7 %. Only what faces down past the horizon sees that.
        expect(sky_half.off() < 0.35, text("one sample of the sky is %.0f %% off", 100 * sky_half.off()));
        expect(land_half.off() < 0.9, text("one sample of the land is %.0f %% off", 100 * land_half.off()));
    }
}

// ---- Time --------------------------------------------------------------------------

void slices()
{
    std::printf("in slices\n");
    // Six seconds pass from frame to frame, and then none.
    CpuDaySky slowly(tables(), {}), at_once(tables(), {});
    DaySettings s = at_hour(17.5f);
    uint32_t frames = 0;
    for (int i = 0; i < 40; ++i) {
        s.hours = 17.5f + static_cast<float>(std::min(i, 25)) / 600;
        frames += slowly.draw(s, day_moment(tables(), s, {}));
    }
    at_once.draw(s, day_moment(tables(), s, {}));
    expect(frames >= 26 && frames <= 26 + 2 * (kDaySlices + 1), text("work in %u frames, then none", frames));
    double worst = 0;
    for (size_t i = 0; i < size_t{kDayPicture.x} * kDayPicture.y; i += 7) {
        const double a = lum(dvec3(slowly.made.texels[i])), b = lum(dvec3(at_once.made.texels[i]));
        worst = std::max(worst, std::abs(a - b) / b);
    }
    expect(worst < 2e-3, text("when it stops the picture is that of the moment: %.2g off", worst));
    DayProgress p;
    const DayWork first = day_work(p, {0, 1, 0}), still = day_work(p, {0, 1, 0});
    const DayWork jump = day_work(p, {1, 0, 0}), odd = day_work(p, {NAN, 0, 0});
    expect(first.count == kDayCells.y && first.air && first.tables && !still.any() && jump.count == kDayCells.y && odd.count == kDayCells.y, "everything at first and after a jump, nothing while nothing changes");
    // A round paints each row once and then makes the tables. The sun creeps, less in a round than counts.
    p = {};
    day_work(p, {0, 1, 0}, true);
    uint32_t rows = 0, tables_made = 0, walks = 0, most = 0;
    for (int i = 0; i < 900; ++i) {
        const float angle = 1e-6f * static_cast<float>(i);
        const DayWork work = day_work(p, {std::sin(angle), std::cos(angle), 0}, true);
        rows += work.count, tables_made += work.tables, walks += work.air;
        most = std::max(most, work.count);
        if (work.count > 0 && work.tables) most = 1000;
    }
    expect(rows == 100 * kDayCells.y && tables_made == 100 && most == kDayCells.y / kDaySlices, text("under drifting clouds: %u rows and %u tables in 100 rounds, never both in a frame", rows, tables_made));
    expect(walks > 25 && walks < 50, text("a sun that creeps 0.0009 radians is not forgotten: %u walks through the air", walks));
}

// Light and exposure through a day and a night, in steps of six seconds.
void a_whole_day()
{
    std::printf("a day and a night\n");
    const SkyColours night = {vec3(0.004f), vec3(0.05f), vec3(0.01f)};
    DaySettings s = {.moon = 1, .to_moon = glm::normalize(vec3(1, 1, 1))};
    double light = 0, stops = 0, turned = 0, shown = 0, steam = 0;
    DayMoment before = day_moment(tables(), {.hours = 23.999f, .moon = 1, .to_moon = s.to_moon}, night);
    for (int i = 0; i < 14400; ++i) {
        s.hours = static_cast<float>(i) / 600;
        const DayMoment now = day_moment(tables(), s, night);
        // As seen in the exposed picture, where 1 is white.
        const auto seen = [](const DayMoment& m, vec3 c) { return lum(dvec3(c)) * std::exp2(static_cast<double>(m.stops)); };
        light = std::max({light, std::abs(seen(now, now.light) - seen(before, before.light)), std::abs(seen(now, now.sky.zenith) - seen(before, before.sky.zenith))});
        stops = std::max(stops, std::abs(static_cast<double>(now.stops - before.stops)));
        // The strong light may only be carried elsewhere while it is dark.
        if (glm::dot(now.to_light, before.to_light) < 0.99f) turned = std::max({turned, seen(now, now.light), seen(before, before.light)});
        shown = std::max(shown, seen(now, now.floor));
        steam = std::max(steam, std::abs(static_cast<double>(now.steam - before.steam)));
        before = now;
    }
    expect(light < 0.03 && stops < 0.05, text("from step to step the light on things changes by %.4f, the exposure by %.3f stops at most", light, stops));
    expect(turned < 1e-3, text("sun and moon change places while they give %.2g", turned));
    expect(shown < 2 && shown > 0.8, text("a white floor is never shown brighter than %.2f", shown));
    const DayMoment noon = day_moment(tables(), at_hour(12), {}), midnight = day_moment(tables(), {.hours = 0, .moon = 1}, night);
    expect(noon.stops < -10 && midnight.stops > -0.01f && glm::length(midnight.light - moon_light(1)) < 1e-6f, text("exposure %.1f stops at noon, %.3f at midnight", static_cast<double>(noon.stops), static_cast<double>(midnight.stops)));
    expect(glm::length(midnight.sky.horizon - night.horizon) < 1e-3f, "at midnight the sky is that of the night");
    expect(midnight.steam == 1 && std::abs(noon.steam - 0.3f) < 1e-6f && steam < 3e-3, text("steam is thinner by day, and nobody sees it change: by %.5f from step to step", steam));
    const DaySettings odd = day_settings_checked({.hours = NAN, .latitude = 500, .day = -3, .north = INFINITY, .haze = NAN, .moon = -1});
    expect(odd.hours == 0 && odd.latitude == 89 && odd.day == 1 && odd.north == 0 && odd.haze == kUsualHaze && odd.moon == 0, "impossible settings are brought within their limits");
}

// ---- The GPU -------------------------------------------------------------------------

void on_the_gpu(Gpu& gpu)
{
    std::printf("on the GPU\n");
    DaySky sky;
    DaySettings s = at_hour(17.0f);
    s.night = {.stars = 1};
    if (!day_sky_create(gpu, sky) || !day_sky_prepare(gpu, sky, s)) return expect(false, "the sky can be made");
    CpuDaySky cpu(tables(), day_night_image(s.night));
    for (int i = 0; i < 20; ++i) {
        s.hours = 17.0f + static_cast<float>(std::min(i, 5)) / 600;
        const DayMoment moment = day_moment(sky.air_tables, s, sky.night_colours);
        gpu_run_commands(gpu, [&](VkCommandBuffer cmd) { day_sky_draw(gpu, sky, cmd, static_cast<uint32_t>(i) % kFramesInFlight, nullptr, s, moment, 0); });
        cpu.draw(s, moment);
    }
    std::vector<uint8_t> bytes(sky.environment.buffer.size);
    if (!buffer_read(gpu, sky.environment.buffer, bytes.data(), bytes.size())) return expect(false, "it can be read back");
    const auto* texels = reinterpret_cast<const glm::vec4*>(bytes.data());
    double worst = 0, chances = 0;
    const size_t picture = size_t{kDayPicture.x} * kDayPicture.y;
    for (size_t i = 0; i < picture; ++i) worst = std::max(worst, std::abs(lum(dvec3(texels[i])) / lum(dvec3(cpu.made.texels[i])) - 1));
    for (size_t i = picture; i < picture + size_t{kDayCells.x} * kDayCells.y; ++i) chances = std::max(chances, std::abs(static_cast<double>(texels[i].w / cpu.made.texels[i].w) - 1));
    expect(worst < 0.01 && chances < 0.01, text("picture at most %.3f %% off, chances %.3f %%", 100 * worst, 100 * chances));

    // Clouds, and what the card tells about them: whether the sun shows, and how much of the sky.
    s = at_hour(12);
    CloudCover before;
    for (const float amount : {0.0f, 0.5f, 1.0f}) {
        s.clouds = {.amount = amount};
        const vec3 to_sun = day_moment(sky.air_tables, s, sky.night_colours).to_light;
        sky.clouds.turns.fresh = true;      // at once; while the program runs, other clouds fade in
        const bool there = day_sky_clouds(gpu, sky, 0, s, to_sun);
        const CloudCover seen = sky.seen;
        expect(there == (amount > 0) && seen.open <= before.open && seen.sun >= 0 && seen.sun <= 1, text("clouds %.1f: %.0f %% of the sky open, %.0f %% of the sun shows", static_cast<double>(amount), 100 * static_cast<double>(seen.open), 100 * static_cast<double>(seen.sun)));
        const DayMoment clear = day_moment(sky.air_tables, s, sky.night_colours), moment = day_moment(sky.air_tables, s, sky.night_colours, seen);
        expect(std::abs(moment.light.g - seen.sun * clear.light.g) < 1e-3f * clear.light.g, "the sun is dimmed by just that");
        if (amount == 1.0f) expect(seen.sun < 0.05f && seen.open < 0.05f, "a closed cover hides the sun");
        before = seen;
    }
    // Two frames are on their way and each has a report of its own. At rest nobody writes them any more, and what
    // they say may differ by a little: nothing is read then, or the sun would flicker. When the wind blows it is.
    const glm::vec4 other(0.5f, 0.5f, 0, 0);
    buffer_write(gpu, sky.reports[1], &other, sizeof(other));
    const vec3 to_sun = day_moment(sky.air_tables, s, sky.night_colours).to_light;
    day_sky_clouds(gpu, sky, 1, s, to_sun);
    expect(sky.seen.sun == before.sun && sky.seen.open == before.open, "at rest the sun does not flicker between two reports");
    s.wind_seconds += 1;
    day_sky_clouds(gpu, sky, 1, s, to_sun);
    expect(sky.seen.sun == 0.5f && sky.seen.open == 0.5f, "while clouds drift the report counts");
    day_sky_destroy(gpu, sky);
}

int caught(const char* name, void (*test)(uint32_t), uint32_t mistake)
{
    std::printf("-- mistake %u, %s: failures wanted\n", mistake, name);
    const int before = g_failures;
    test(mistake);
    const bool found = g_failures > before;
    g_failures = before;
    if (!found) std::printf("FAIL mistake %u is not noticed\n", mistake);
    return found ? 0 : 1;
}

// ---- The air before hills -----------------------------------------------------------

struct AirQuery { glm::vec4 light_metres, direction, answer; };
struct AirProbePush {
    VkDeviceAddress air = 0, queries = 0;
    glm::vec4 to_sun = {};
    uint32_t count = 0, mistake = 0;
};

// The shader against air.cpp in double precision, for the numbers that a frame gets. Black hills show what the air adds, white ones what it leaves.
void before_hills(uint32_t mistake)
{
    double worst = 0, most = 0;
    for (const float hours : {8.0f, 12.0f, 17.8f}) {
        const DayMoment moment = day_moment(tables(), at_hour(hours), {});
        const AirNear near_ground = air_near(tables(), static_cast<double>(moment.to_sun.y));
        std::vector<AirQuery> queries;
        for (const float metres : {3.0f, 300.0f, 2500.0f, 9000.0f}) for (int i = 0; i < 12; ++i) {
            const float around = 0.5236f * static_cast<float>(i);
            queries.push_back({glm::vec4(vec3(i % 2 ? 0.0f : 800.0f), metres), glm::vec4(std::sin(around), 0, std::cos(around), 0), {}});
        }
        const AirProbePush push = {reinterpret_cast<VkDeviceAddress>(&moment.air), reinterpret_cast<VkDeviceAddress>(queries.data()), glm::vec4(moment.to_sun, 0), static_cast<uint32_t>(queries.size()), mistake};
        const AirProbePush* globals = &push;
        CpuGroups groups = {{0, 0, 0}, {push.count, 1, 1}};
        ask_air(&groups, nullptr, &globals);
        for (const AirQuery& q : queries) {
            const double way = static_cast<double>(q.light_metres.w) / 1000;
            const AirBetween truth = air_between(near_ground, way, static_cast<double>(glm::dot(vec3(q.direction), moment.to_sun)), air_in_sun(way));
            const dvec3 light = dvec3(q.light_metres) * truth.through + static_cast<double>(kSunStrength) * truth.light;
            most = std::max(most, lum(static_cast<double>(kSunStrength) * truth.light));
            worst = std::max(worst, std::abs(lum(dvec3(q.answer)) / std::max(lum(light), 1e-3) - 1));
        }
    }
    expect(worst < 2e-3 && most > 100, text("light behind air is right within %.4f %%", 100 * worst));
    // A low sun behind a house: the ten metres of air before its wall are no lamp.
    const DayMoment low = day_moment(tables(), at_hour(17.5f), {});
    AirQuery wall = {glm::vec4(0, 0, 0, 10), glm::vec4(low.to_sun, 0), {}};
    const AirProbePush push = {reinterpret_cast<VkDeviceAddress>(&low.air), reinterpret_cast<VkDeviceAddress>(&wall), glm::vec4(low.to_sun, 0), 1, mistake};
    const AirProbePush* globals = &push;
    CpuGroups groups = {{0, 0, 0}, {1, 1, 1}};
    ask_air(&groups, nullptr, &globals);
    const double glows = lum(dvec3(wall.answer)) / lum(dvec3(low.floor));
    expect(glows < 0.01, text("before a wall that hides the sun air glows by %.4f of what a white floor sends back", glows));
}

// Under clouds. A hill without end has the colour of the air before it, and that lies under the same clouds as the air of the sky
// just above the land. So they meet, whatever the cover: in nature no hill is whiter than the sky behind it.
void hills_meet_the_sky(uint32_t mistake)
{
    for (const float open : {1.0f, 0.6f, 0.2f, 0.03f}) {
        const DaySettings s = {.hours = 15.5f, .night = {.city = 0}, .clouds = {.amount = 1 - open}};
        DayMoment moment = day_moment(tables(), s, {}, {.sun = open, .open = open});
        if (mistake == kBreakAirInTheSun) moment.air = day_moment(tables(), s, {}).air;
        CpuDaySky sky(tables(), std::vector<glm::vec4>(size_t{kDayPicture.x} * kDayPicture.y));
        const float hidden = 1 - open;
        if (open < 1) sky.clouds.assign(size_t{kCloudMap.x} * kCloudMap.y, glm::uvec2(glm::packHalf2x16({0.06f * hidden, 0.4f * hidden}), glm::packHalf2x16({0.4f * hidden, open})));
        sky.draw(s, moment);
        std::vector<AirQuery> hills;
        std::vector<double> above;
        for (uint32_t x = 64; x < kDayPicture.x; x += 128) {
            const uint32_t y = static_cast<uint32_t>((90.0 - 1.0) / 180 * kDayPicture.y);      // one degree above the land
            const dvec3 d = texel_direction(x, y);
            hills.push_back({glm::vec4(0, 0, 0, 1e6f), glm::vec4(vec3(d), 0), {}});
            above.push_back(lum(dvec3(texel(sky.made, x, y))));
        }
        const AirProbePush push = {reinterpret_cast<VkDeviceAddress>(&moment.air), reinterpret_cast<VkDeviceAddress>(hills.data()), glm::vec4(moment.to_sun, 0), static_cast<uint32_t>(hills.size()), 0};
        const AirProbePush* globals = &push;
        CpuGroups groups = {{0, 0, 0}, {push.count, 1, 1}};
        ask_air(&groups, nullptr, &globals);
        double least = 1e9, most = 0;
        for (size_t i = 0; i < hills.size(); ++i) {
            const double share = lum(dvec3(hills[i].answer)) / above[i];
            least = std::min(least, share), most = std::max(most, share);
        }
        expect(least > 0.8 && most < 1.15, text("%.0f %% of the sky open: far hills have %.2f to %.2f of the light of the sky above them", static_cast<double>(100 * open), least, most));
    }
}

// ---- Gaps between clouds -------------------------------------------------------------

// A closed bank of clouds with a gap of 11 degrees in it. Near the horizon much of the light in the gap comes from air on this side of the clouds, which lies
// in their shade. Higher up the gap is blue sky, as if there were no clouds.
void gaps(uint32_t mistake)
{
    const DaySettings s = {.hours = 15.5f, .night = {.city = 0}, .clouds = {.amount = 0.4f}};
    const DayMoment moment = day_moment(tables(), s, {}, {.sun = 1, .open = 0.6f});
    CpuDaySky sky(tables(), std::vector<glm::vec4>(size_t{kDayPicture.x} * kDayPicture.y));
    const auto pack = [](glm::vec4 v) { return glm::uvec2(glm::packHalf2x16({v.x, v.y}), glm::packHalf2x16({v.z, v.w})); };
    sky.clouds.assign(size_t{kCloudMap.x} * kCloudMap.y, pack({0.06f, 0.4f, 0.1f, 0}));
    for (uint32_t i = 0; i < sky.clouds.size(); ++i) {
        const glm::vec3 d = cloud_map_direction((glm::vec2(i % kCloudMap.x, i / kCloudMap.x) + 0.5f) / glm::vec2(kCloudMap));
        if (d.x < 0 && std::abs(d.z) < std::tan(glm::radians(5.6f)) * -d.x) sky.clouds[i] = pack({0, 0, 0.1f, 1});
    }
    sky.draw(s, moment, mistake);
    CpuDaySky clear(tables(), sky.dark);
    clear.draw(s, moment);
    const auto left = [&](double degrees) {
        const uint32_t x = kDayPicture.x / 4, y = static_cast<uint32_t>((90 - degrees) / 180 * kDayPicture.y);
        return lum(dvec3(texel(sky.made, x, y))) / lum(dvec3(texel(clear.made, x, y)));
    };
    const double low = left(2.5), high = left(40);
    expect(low > 0.6 && low < 0.88, text("under clouds that let 60 %% through, a gap 2.5 degrees above the horizon has %.2f of the light of a clear sky", low));
    expect(high > 0.95 && high < 1.02, text("and one at 40 degrees %.2f", high));
}

}   // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 1 && std::string(argv[1]) == "--cpu") {
        picture();
        tables_agree();
        slices();
        a_whole_day();
        before_hills(0);
        gaps(0);
        hills_meet_the_sky(0);
        const int missed = caught("hills do not know of the clouds", hills_meet_the_sky, kBreakAirInTheSun) + caught("air before a gap lies in the sun", gaps, 544) + caught("air adds no light", before_hills, 540) + caught("and does not care for the sun", before_hills, 541) + caught("and is lit in every shade", before_hills, 543) + caught("cells are said to be twice as likely", tables_agree, 401) + caught("haze shines everywhere", picture, 402) + caught("no light from the ground", picture, 403);
        g_failures += missed;
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
        on_the_gpu(gpu);
        vkDeviceWaitIdle(gpu.device);
        gpu_destroy(gpu);
        expect(validation_error_count() == 0, "validation has nothing to say");
    }
    std::printf("%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
