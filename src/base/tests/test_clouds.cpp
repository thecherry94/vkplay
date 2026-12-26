// Tests base/clouds.h without a GPU: that three maps taking turns never make the
// sky jump, that a held clock ends all work, that the wind carries clouds as far as it blows, that
// clouds neither make light nor swallow it, that they have the shape of clouds, and that their light is that of
// light which wanders through them by chance.
#include "base/air.h"
#include "base/day_sky.h"
#include "base/share_work.h"
#include "base/tests/cpu_shader.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <string>
#include <utility>

extern "C" void cs_lumps(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_wisps(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_clouds(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shade(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_walk(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_really(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_columns(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_seen(CpuGroups* groups, void* entry_parameters, void* globals);

using glm::vec3;
using glm::vec4;

namespace {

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

// ---- Turns ------------------------------------------------------------------------

// Every map says when it was made. What is shown is then a time, too, which has to run as evenly
// as the clock, a little behind it.
void turns(uint32_t mistake = 0)
{
    std::printf("three maps take turns\n");
    CloudTurns t;
    const CloudSettings s = clouds_checked({.amount = 0.5f});
    const vec3 light = {0, 1, 0};
    cloud_turn(t, cloud_field(s, 0, 180), light, 0);
    const auto made = [&](uint32_t map) { return t.fields[map].offset.z / 0.0015f; };   // seconds: heads rise 1.5 metres in each
    double before = 0, step = 0, late = 0;
    uint32_t rows = 0, most = 0;
    bool overwritten = false;
    for (uint32_t i = 1; i < 2000; ++i) {
        const double now = i / 60.0;
        const CloudWork work = cloud_turn(t, cloud_field(s, now, 180), light, 0);
        overwritten = overwritten || t.making == t.older || t.making == t.newer || work.all;
        const double w = static_cast<double>(cloud_blend(t, mistake)), shown = (1 - w) * static_cast<double>(made(t.older)) + w * static_cast<double>(made(t.newer));
        if (i > 800) step = std::max(step, std::abs(shown - before)), late = std::max(late, now - shown);
        before = shown;
        rows += work.count;
        most = std::max(most, work.count);
    }
    expect(!overwritten, "the map that is being made is never one that is shown");
    expect(step < 1.5 / 60, text("from frame to frame the sky gets at most %.4f s newer (a frame takes %.4f)", step, 1.0 / 60));
    expect(late < 9, text("it is %.1f s behind at most", late));
    expect(most == 3 && rows == 3 * 1999, text("every frame does the same work: %u pieces of a map", most));
}

// Somebody wants many clouds instead of few. The sky fades into them, and their shadows on the land come with them and not before.
void other_clouds()
{
    std::printf("other clouds\n");
    CloudTurns t;
    const auto field = [](uint32_t frame) { return cloud_field(clouds_checked({.amount = frame < 300 ? 0.2f : 0.8f}), frame / 60.0, 180); };
    const vec3 light = {0, 1, 0};
    float before = field(0).layer.z, step = 0, blend_step = 0, shown_before = 0;
    uint32_t begins = 0, ends = 0;
    for (uint32_t i = 0; i < 700; ++i) {
        const uint32_t newer = t.newer;
        cloud_turn(t, field(i), light, 0);
        const float cut = clouds_shown(t, field(i)).layer.z, blend = cloud_blend(t);
        step = std::max(step, std::abs(cut - before));
        if (i > 0 && t.newer == newer) blend_step = std::max(blend_step, blend - shown_before);
        if (cut != before && begins == 0) begins = i;
        if (cut != before) ends = i;
        before = cut, shown_before = blend;
    }
    expect(before == field(700).layer.z && begins > 300 && ends < 300 + 200, text("wanted in frame 300, they come from frame %u to frame %u", begins, ends));
    expect(step < 0.006f && blend_step < 0.02f, text("from frame to frame by at most %.4f of the pattern, and the blend by %.3f", static_cast<double>(step), static_cast<double>(blend_step)));
}

void rest()
{
    std::printf("a held clock\n");
    CloudTurns t;
    const CloudSettings s = clouds_checked({.amount = 0.5f});
    const vec3 light = {0, 1, 0};
    const CloudField field = cloud_field(s, 5, 180);
    expect(cloud_turn(t, field, light, 0).all && clouds_rest(t, field, light) && cloud_turn(t, field, light, 0).count == 0, "after the first frame nothing is left to do");
    uint32_t frames = 0;
    for (; frames < 1000 && !clouds_rest(t, cloud_field(s, 6, 180), light); ++frames) cloud_turn(t, cloud_field(s, 6, 180), light, 0);
    expect(frames > 250 && frames < 600, text("changed once, all maps are new and at rest after %u frames", frames));
    cloud_turn(t, cloud_field(s, 7, 180), light, 0.01f);
    expect(t.frames <= 4, text("a sun that races has its maps in %u frames", t.frames));
    CloudTurns storm;
    for (int i = 0; i < 400; ++i) cloud_turn(storm, cloud_field(clouds_checked({.amount = 0.5f, .wind = 100}), 0.2 * i, 180), light, 0);       // twelve times as fast as the strongest wind
    expect(storm.frames == 32, text("in a time lapse with a storm clouds have their maps in %u frames", storm.frames));
    const CloudSettings odd = clouds_checked({.amount = NAN, .wind = -5, .wind_from = INFINITY, .height = 1e9f});
    expect(odd.amount == 0 && odd.wind == 0 && odd.wind_from == 270 && odd.height == 6, "impossible settings are brought within their limits");
    const CloudField west = cloud_field(clouds_checked({.amount = 1, .wind = 10, .wind_from = 270}), 100, 180);
    expect(std::abs(west.offset.x + 1) < 1e-4f && std::abs(west.offset.y) < 1e-4f, "west wind carries clouds a kilometre to the east (+X) in 100 seconds of 10 m/s");
}

// ---- The maps ----------------------------------------------------------------------

// A picture with three dimensions that repeats in all of them.
struct CpuVolume : CpuImage {
    explicit CpuVolume(uint32_t n) : CpuImage({n, n * n}, CpuFormat::Unorm8), side(n) {}
    void sample_level(void*, const float* at, float, void* out, size_t size) override
    {
        const vec3 p = vec3(at[0], at[1], at[2]) * static_cast<float>(side) - 0.5f, low = glm::floor(p), part = p - low;
        const auto cell = [&](int x, int y, int z) {
            const int n = static_cast<int>(side);
            const auto round = [n](int v) { return static_cast<size_t>(((v % n) + n) % n); };
            return pixels[(round(z) * side + round(y)) * side + round(x)];
        };
        const int x = static_cast<int>(low.x), y = static_cast<int>(low.y), z = static_cast<int>(low.z);
        const auto plane = [&](int k) { return glm::mix(glm::mix(cell(x, y, k), cell(x + 1, y, k), part.x), glm::mix(cell(x, y + 1, k), cell(x + 1, y + 1, k), part.x), part.y); };
        const vec4 value = glm::mix(plane(z), plane(z + 1), part.z);
        std::memcpy(out, &value, size);
    }
    void* ref_at(const uint32_t* at) override { return &pixels[(size_t{at[2]} * side + at[1]) * side + at[0]]; }
    uint32_t side;
};

struct Globals {
    const VkDeviceAddress* push;
    CpuImage *lumps, *wisps;
    void* around;
    CpuImage* made;
};

struct Noise {
    CpuVolume lumps{128}, wisps{64};
    Noise()
    {
        const auto make = [](CpuEntry entry, CpuVolume& v) {
            share_work(v.side / 4, work_threads(), [&](uint32_t z) {
                Globals globals = {nullptr, nullptr, nullptr, nullptr, &v};
                CpuGroups groups = {{0, 0, z}, {v.side / 4, v.side / 4, z + 1}};
                entry(&groups, nullptr, &globals);
            });
            v.store();
        };
        make(cs_lumps, lumps);
        make(cs_wisps, wisps);
    }
};
Noise& noise()
{
    static Noise made;
    return made;
}

constexpr glm::uvec2 kSmall = {128, 128};
constexpr int kPlaces = 12;                // so many skies for a mean

float from_half(uint32_t bits) { return glm::unpackHalf1x16(static_cast<uint16_t>(bits)); }

std::vector<vec4> map_of(const CloudField& field, vec3 to_light, glm::uvec2 size = kSmall, uint32_t mistake = 0, uint32_t patience = 0)
{
    std::vector<glm::uvec2> packed(size_t{size.x} * size.y);
    const CloudFrame frame = {.field = field, .map = reinterpret_cast<VkDeviceAddress>(packed.data()), .to_light = vec4(to_light, 0.05f), .size = {size, 0, size.y / 2}, .work = {mistake, patience, 0, 0}};
    const VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
    share_work(size.y / 2 * size.x / 32, work_threads(), [&](uint32_t tile) {
        Globals globals = {&push, &noise().lumps, &noise().wisps, nullptr, nullptr};
        const uint32_t x = tile % (size.x / 32), y = tile / (size.x / 32);
        CpuGroups groups = {{x, y, 0}, {x + 1, y + 1, 1}};
        cs_clouds(&groups, nullptr, &globals);
    });
    std::vector<vec4> map;
    for (const glm::uvec2 v : packed) map.emplace_back(from_half(v.x & 0xffff), from_half(v.x >> 16), from_half(v.y & 0xffff), from_half(v.y >> 16));
    return map;
}

vec3 direction_of(uint32_t texel, uint32_t side) { return cloud_map_direction((glm::vec2(texel % side, texel / side) + 0.5f) / static_cast<float>(side)); }

// The square map and the sphere: there and back, no hole and no seam.
void square()
{
    std::printf("the square map\n");
    double off = 0, narrow = 9, wide = 0, whole = 0;
    constexpr uint32_t kSide = kCloudMap.x;
    for (uint32_t i = 0; i < kSide * kSide; i += 7) {
        const glm::vec2 place = (glm::vec2(i % kSide, i / kSide) + 0.5f) / static_cast<float>(kSide), back = cloud_map_place(3.0f * cloud_map_direction(place));
        off = std::max(off, static_cast<double>(glm::length(back - place)) * kSide);
    }
    for (const float up : {1.0f, 5.0f, 15.0f, 30.0f, 60.0f}) {
        for (float turn = 0.5f; turn < 360; turn += 3) {
            const float e = glm::radians(up), a = glm::radians(turn), step = 1e-3f;
            const auto at = [&](float e2, float a2) { return cloud_map_place({std::cos(e2) * std::sin(a2), std::sin(e2), std::cos(e2) * std::cos(a2)}) * static_cast<float>(kSide); };
            for (const glm::vec2 moved : {at(e + step, a) - at(e, a), at(e, a + step / std::cos(e)) - at(e, a)}) {
                const double texel = static_cast<double>(step / glm::length(moved)) / 0.00107;       // in pixels of a picture 1920 wide
                if (up < 10) narrow = std::min(narrow, texel), whole = std::max(whole, texel);
                wide = std::max(wide, texel);
            }
        }
    }
    expect(off < 0.05, text("there and back a place moves by %.3f texels at most", off));
    expect(whole < 1.7 && wide < 3.0, text("a texel is %.1f to %.1f pixels wide near the horizon, and %.1f at most up to 60 degrees", narrow, whole, wide));
}

// Of light on level ground: how much of the sky is open, and how much sunlight the clouds send down.
struct Ground {
    double open = 0, sun = 0, above = 0;
};
Ground on_the_ground(const std::vector<vec4>& map)
{
    static const std::vector<double> weights = [] {            // how much of the light on level ground comes from each texel
        std::vector<double> w(size_t{kSmall.x} * kSmall.y);
        double all = 0;
        for (uint32_t i = 0; i < w.size(); ++i) {
            // By its corners: two triangles on the sphere, seen by the ground.
            const auto corner = [&](uint32_t a, uint32_t b) { return cloud_map_direction(glm::vec2(i % kSmall.x + a, i / kSmall.x + b) / glm::vec2(kSmall)); };
            const vec3 a = corner(0, 0), b = corner(1, 0), c = corner(1, 1), d = corner(0, 1);
            w[i] = 0.5 * static_cast<double>(glm::length(glm::cross(c - a, d - b)) * direction_of(i, kSmall.x).y);
            all += w[i];
        }
        for (double& x : w) x /= all;
        return w;
    }();
    Ground g;
    for (size_t i = 0; i < map.size(); ++i) {
        g.open += weights[i] * static_cast<double>(map[i].w);
        g.sun += weights[i] * static_cast<double>(map[i].x) * std::acos(-1.0);
        g.above += weights[i] * static_cast<double>(map[i].y);
    }
    return g;
}

void light_and_cover()
{
    std::printf("light through clouds\n");
    const vec3 sun = glm::normalize(vec3(0.5f, 0.8f, 0.3f));
    double before = 2;
    bool closes = true, sane = true;
    for (const float amount : {0.2f, 0.5f, 0.8f, 1.0f}) {
        const std::vector<vec4> map = map_of(cloud_field(clouds_checked({.amount = amount}), 0, 180), sun);
        for (const vec4& v : map) sane = sane && v.x >= 0 && v.x < 30 && v.y >= 0 && v.y <= 1 && v.z >= 0 && v.z <= 1 && v.w >= 0 && v.w <= 1;
        const Ground g = on_the_ground(map);
        std::printf("     amount %.2f: %.0f %% of the sky open; clouds send down %.2f of the sunlight that falls on them\n", static_cast<double>(amount), 100 * g.open, g.sun / static_cast<double>(sun.y));
        closes = closes && g.open < before;
        // One sky may be emptier than another. On average they are as asked, also at places where the curve was not measured.
        double open = 0;
        for (int i = 0; i < kPlaces; ++i) {
            const float where = 5 + 8.1f * static_cast<float>(i);
            CloudField f = cloud_field(clouds_checked({.amount = amount}), 0, 180);
            f.offset.x = where, f.offset.y = -1.3f * where;
            open += on_the_ground(map_of(f, sun)).open / kPlaces;
        }
        expect(std::abs(1 - open - static_cast<double>(amount)) < 0.1, text("asked for %.0f %% of cover, got %.0f %% on average", 100 * static_cast<double>(amount), 100 * (1 - open)));
        before = g.open;
        // What is above a closed cover gives 124 000 lux at most, and 10 000 to 25 000 are left on an overcast noon.
        if (amount == 1.0f) expect(g.open < 0.05 && g.sun / static_cast<double>(sun.y) > 0.06 && g.sun / static_cast<double>(sun.y) < 0.35, "a closed cover lets through as much as an overcast day has");
    }
    expect(closes, "more clouds, less open sky");
    expect(sane, "no direction gives more light than there is");
}

// The outline of a cloud gets longer the closer one looks. Lovejoy (1982) measured a fractal dimension of 1.35 on
// pictures of real clouds and rain, from one kilometre to a thousand. A pebble has 1, and our first clouds had 1.03.
void outline()
{
    std::printf("the outline of the clouds\n");
    constexpr glm::uvec2 kFine = {1024, 1024};
    const std::vector<vec4> map = map_of(cloud_field(clouds_checked({.amount = 0.45f}), 0, 180), glm::normalize(vec3(0.5f, 0.8f, 0.3f)), kFine);
    // How many squares of so many texels the outline passes through. Between 20 and 60 degrees, where clouds do not hide each other.
    const auto passes = [&](uint32_t side) {
        uint32_t count = 0;
        for (uint32_t y = 160 / side; y < 384 / side; ++y) {
            for (uint32_t x = 160 / side; x < 864 / side; ++x) {
                bool cloud = false, sky = false;
                for (uint32_t i = 0; i < side * side; ++i) (map[size_t{y * side + i / side} * kFine.x + x * side + i % side].w < 0.5f ? cloud : sky) = true;
                count += cloud && sky;
            }
        }
        return count * side / (side - 1.0);      // an edge between two squares is in neither
    };
    const double dimension = std::log(passes(2) / passes(32)) / std::log(16.0);
    // Ours reach 1.09. They had 1.15 when their heads ate the tops of flat domes to crumbs, and those crumbs were counted as outline. Which of the two is the better sky was
    // judged by eye on 2026-12-26, old and new at twice the size.
    expect(dimension > 1.08 && dimension < 1.4, text("dimension %.3f, that of real clouds is 1.35, of a pebble 1", dimension));
}

// A cloud may be small, but clear air is clear: no swarms of crumbs beside the towers, and no smoke above them. An island is a piece of cloud of less than about a degree across,
// all by itself; so is what looks like that behind the edge of a nearer cloud.
struct Islands {
    double each = 0, covered = 0;            // for a sky, between 10 and 60 degrees; share of it that is covered
};
Islands count_islands(uint32_t mistake)
{
    constexpr uint32_t kSide = 768, kSkies = 8, kSmallest = 40;          // texels of 2 to 4 thousandths of the distance
    Islands found;
    for (uint32_t sky = 0; sky < kSkies; ++sky) {
        CloudField f = cloud_field(clouds_checked({.amount = sky % 2 == 0 ? 0.3f : 0.4f}), 0, 180);
        f.offset.x = 9.1f * static_cast<float>(sky), f.offset.y = -4.7f * static_cast<float>(sky);
        const std::vector<vec4> map = map_of(f, glm::normalize(vec3(-0.5f, 0.8f, 0.3f)), {kSide, kSide}, mistake);
        std::vector<uint8_t> cloud(map.size());
        double sum = 0, all = 0;
        for (uint32_t i = 0; i < map.size(); ++i) {
            const float up = direction_of(i, kSide).y;
            if (up < 0.17f || up > 0.87f) continue;
            cloud[i] = map[i].w < 0.7f;
            sum += cloud[i], ++all;
        }
        found.covered += sum / all / kSkies;
        for (uint32_t i = 0; i < cloud.size(); ++i) {
            if (!cloud[i]) continue;
            std::vector<uint32_t> piece = {i};
            cloud[i] = 0;
            bool cut = false;                // the piece goes on beyond the rim of what is looked at
            for (size_t k = 0; k < piece.size(); ++k) {
                for (int n = 0; n < 9; ++n) {
                    const uint32_t next = piece[k] + static_cast<uint32_t>((n / 3 - 1) * static_cast<int>(kSide) + n % 3 - 1);
                    if (next >= cloud.size()) continue;
                    const float up = direction_of(next, kSide).y;
                    cut = cut || up < 0.17f || up > 0.87f;
                    if (!cloud[next]) continue;
                    cloud[next] = 0;
                    piece.push_back(next);
                }
            }
            if (piece.size() < kSmallest && !cut) found.each += 1.0 / kSkies;
        }
    }
    return found;
}
void islands(uint32_t mistake = 0)
{
    std::printf("islands\n");
    const Islands i = count_islands(mistake);
    // 26 now, and 84 when heads take a fixed share of `s`.
    expect(i.each < 35, text("%.1f crumbs of cloud in a sky of which %.0f %% are covered", i.each, 100 * i.covered));
}

// Whoever takes four times as many steps, each a quarter as long, sees the same clouds. Our old clouds had pieces bitten off their sunny tops: a ray that passed close to one cloud had
// used up its steps before it came to the next, and reported clear sky.
void steps(uint32_t mistake = 0)
{
    std::printf("steps\n");
    double off = 0, more = 0, count = 0;
    for (int i = 0; i < 4; ++i) {
        CloudField f = cloud_field(clouds_checked({.amount = 0.4f}), 0, 180);
        f.offset.x = 11.0f * static_cast<float>(i);
        const vec3 sun = {0, 1, 0};
        const std::vector<vec4> quick = map_of(f, sun, kSmall, mistake), patient = map_of(f, sun, kSmall, 0, 3);
        for (size_t at = 0; at < quick.size(); ++at) {
            off += std::abs(static_cast<double>(quick[at].w - patient[at].w));
            more += static_cast<double>(quick[at].w - patient[at].w);
            ++count;
        }
    }
    expect(off / count < 0.03 && std::abs(more / count) < 0.006, text("against a patient walk %.2f %% of the sky are different, %.2f %% too open", 100 * off / count, 100 * more / count));
}

// ---- Shape and light under the magnifying glass --------------------------------------

// Must match WalkFrame in test_cloud_walk.slang.
struct WalkFrame {
    CloudField field;
    VkDeviceAddress from = 0, found = 0;
    vec4 to_light = {};
    glm::uvec4 count = {};
    VkDeviceAddress day = 0, unused = 0;
};
std::vector<vec4> walk(CpuEntry entry, uint32_t numbers, const CloudField& field, const std::vector<vec4>& from, vec3 to_light = {0, 1, 0}, uint32_t walks = 0, uint32_t mistake = 0, const DayFrame* day = nullptr)
{
    std::vector<vec4> found(numbers * from.size());
    const WalkFrame frame = {field, reinterpret_cast<VkDeviceAddress>(from.data()), reinterpret_cast<VkDeviceAddress>(found.data()), vec4(to_light, 0.05f), {static_cast<uint32_t>(from.size()), walks, 5, mistake}, reinterpret_cast<VkDeviceAddress>(day)};
    const VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
    noise();
    share_work(static_cast<uint32_t>((from.size() + 15) / 16), work_threads(), [&](uint32_t i) {
        Globals globals = {&push, &noise().lumps, &noise().wisps, nullptr, nullptr};
        CpuGroups groups = {{i, 0, 0}, {i + 1, 1, 1}};
        entry(&groups, nullptr, &globals);
    });
    return found;
}

// Fair-weather clouds have one level at which they begin, and their towers end in round heads that are about as wide as high.
void shape(float taller = 1)
{
    std::printf("the shape of the clouds\n");
    constexpr int kSide = 256;
    constexpr float kStep = 0.04f;           // kilometres: ten by ten in all
    CloudField field = cloud_field(clouds_checked({.amount = 0.4f}), 0, 180);
    field.layer.y *= taller;
    std::vector<vec4> places;
    for (int i = 0; i < kSide * kSide; ++i) places.emplace_back(kStep * static_cast<float>(i % kSide), kStep * static_cast<float>(i / kSide), 0, 0);
    const std::vector<vec4> found = walk(cs_columns, 1, field, places);
    std::vector<float> lower;
    double highest = 0;
    for (const vec4& f : found) {
        if (f.y - f.x > 0.25f) lower.push_back(f.x - field.layer.x);
        highest = std::max(highest, static_cast<double>(f.y - field.layer.x));
    }
    std::ranges::sort(lower);
    const float uneven = lower[lower.size() * 9 / 10] - lower[lower.size() / 10], level = lower[lower.size() / 2];
    expect(uneven > 0.01f && uneven < 0.12f && std::abs(level) < 0.1f, text("undersides are level but for %.0f m, %.0f m from where they should be", 1000 * static_cast<double>(uneven), 1000 * static_cast<double>(level)));
    // Every top: how wide is what stands within 200 metres below it?
    uint32_t tops = 0, spikes = 0;
    std::vector<double> widths;
    for (int y = 3; y < kSide - 3; ++y) {
        for (int x = 3; x < kSide - 3; ++x) {
            const float top = found[static_cast<size_t>(y * kSide + x)].y;
            if (top < field.layer.x + 0.4f) continue;
            bool is_top = true;
            for (int k = 0; k < 49; ++k) is_top = is_top && (k == 24 || found[static_cast<size_t>((y + k / 7 - 3) * kSide + x + k % 7 - 3)].y < top + (k < 24 ? 0.0f : 1e-6f));
            if (!is_top) continue;
            std::vector<uint8_t> seen(found.size());
            std::vector<int> work = {y * kSide + x};
            seen[static_cast<size_t>(work[0])] = 1;
            size_t area = 0;
            while (!work.empty()) {
                const int at = work.back(), u = at % kSide, v = at / kSide;
                work.pop_back();
                ++area;
                for (const auto [a, b] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)}) {
                    const int next = (v + b) * kSide + u + a;
                    if (u + a < 0 || u + a >= kSide || v + b < 0 || v + b >= kSide || seen[static_cast<size_t>(next)] || found[static_cast<size_t>(next)].y < top - 0.2f) continue;
                    seen[static_cast<size_t>(next)] = 1;
                    work.push_back(next);
                }
            }
            widths.push_back(2000 * static_cast<double>(kStep) * std::sqrt(static_cast<double>(area) / std::acos(-1.0)));
            ++tops;
            spikes += widths.back() < 230;            // narrower than one head
        }
    }
    std::ranges::sort(widths);
    expect(tops > 30 && widths[tops / 2] > 300 && spikes * 8 < tops, text("%u tops, the highest %.0f m above the lower side; 200 m below them they are %.0f m wide, one in %.0f is a spike", tops, 1000 * highest, tops ? widths[tops / 2] : 0.0, static_cast<double>(tops) / std::max(spikes, 1u)));
}

struct Hour {
    const char* name;
    float up, amount;                // sine of the sun's height
};
constexpr Hour kHours[] = {{"14:00, single clouds", 0.83f, 0.3f}, {"17:00", 0.45f, 0.3f}, {"18:30", 0.22f, 0.3f}, {"18:30, many clouds", 0.22f, 0.7f}, {"noon, closed", 0.91f, 1.0f}};
struct Places {
    CloudField field;
    vec3 sun = {};
    std::vector<vec4> from;
};
Places places_at(const Hour& hour, uint32_t count)
{
    Places p;
    p.field = cloud_field(clouds_checked({.amount = hour.amount}), 0, 180);
    const float flat = std::sqrt(1 - hour.up * hour.up);
    p.sun = {-0.94f * flat, hour.up, -0.34f * flat};
    for (uint32_t i = 0; i < count; ++i) {       // evenly over the sky, but for its lowest three degrees
        const float up = 0.05f + 0.85f * (static_cast<float>(i) + 0.5f) / static_cast<float>(count), turn = 2.39996323f * static_cast<float>(i), across = std::sqrt(1 - up * up);
        p.from.emplace_back(across * std::cos(turn), up, across * std::sin(turn), 0);
    }
    return p;
}

// What the picture makes of light with a few reads, against light that wanders through the same clouds by chance.
void by_chance(uint32_t mistake = 0)
{
    std::printf("light by chance\n");
    for (const Hour& hour : kHours) {
        const Places p = places_at(hour, 1536);
        const std::vector<vec4> found = walk(cs_walk, 4, p.field, p.from, p.sun, 40, mistake);
        std::vector<std::pair<double, double>> light;         // ours, and the truth
        double above = 0;
        for (size_t i = 0; i < p.from.size(); ++i) {
            const vec4 t = found[4 * i], o = found[4 * i + 1];
            if (o.z == 0 || o.w > 0.95f) continue;           // this ray met no cloud, or looks almost into the sun: there one droplet more or less is worth all others together
            light.emplace_back(static_cast<double>(o.x), static_cast<double>(t.x + t.y + t.z));
            above += static_cast<double>(o.y - t.w);
        }
        // In order of ours: the truth has noise, and its darkest places would be those where chance was unkind.
        std::ranges::sort(light);
        const size_t n = light.size();
        const auto share = [&](size_t from, size_t to) {
            std::pair<double, double> sum;
            for (size_t i = from; i < to; ++i) sum.first += light[i].first, sum.second += light[i].second;
            return sum.first / std::max(sum.second, 1e-9);
        };
        double mean = 0;
        for (const auto& [ours, truth] : light) mean += truth / static_cast<double>(n);
        const double whole = share(0, n), dark = share(0, n / 3), bright = share(n * 2 / 3, n);
        above /= static_cast<double>(n);
        expect(n > 200 && std::abs(whole - 1) < 0.25 && dark > 0.4 && dark < 1.6 && std::abs(bright - 1) < 0.45 && std::abs(above) < 0.08,
               text("%s: %.2f of the true light (%.4f), %.2f in the darkest third, %.2f in the brightest; from above %+.2f", hour.name, whole, mean, dark, bright, above));
    }
}

// For tools/sky/cloud_light.py: test_clouds places <file> [<rays per hour>] [<walks>]
int write_places(int argc, char** argv)
{
    std::FILE* file = std::fopen(argv[2], "wb");
    if (!file) return std::printf("cannot write %s\n", argv[2]), 1;
    const uint32_t count = argc > 3 ? static_cast<uint32_t>(std::atoi(argv[3])) : 4096, walks = argc > 4 ? static_cast<uint32_t>(std::atoi(argv[4])) : 256;
    for (const Hour& hour : kHours) {
        const Places p = places_at(hour, count);
        const std::vector<vec4> found = walk(cs_walk, 4, p.field, p.from, p.sun, walks), really = walk(cs_really, 2, p.field, p.from, p.sun);
        for (size_t i = 0; i < p.from.size(); ++i) {
            if (found[4 * i + 1].z == 0) continue;
            const vec4 row[7] = {found[4 * i], found[4 * i + 1], found[4 * i + 2], found[4 * i + 3], really[2 * i], really[2 * i + 1], vec4(hour.up, hour.amount, 0, 0)};
            std::fwrite(row, sizeof(row), 1, file);
        }
        std::printf("%s\n", hour.name);
    }
    std::fclose(file);
    return 0;
}

// A map that was made ten seconds ago, somewhere else, shows what a map made here and now does: the wind has blown and somebody has walked, and the shader knows how high each cloud is.
enum class Forgotten { Nothing, Wind, Height };
void drift(Forgotten what = Forgotten::Nothing)
{
    std::printf("the wind carries the clouds, and we walk\n");
    constexpr uint32_t kSide = 512;
    const vec3 sun = glm::normalize(vec3(0.5f, 0.8f, 0.3f));
    const CloudSettings s = clouds_checked({.amount = 0.45f, .wind = 20});
    const CloudField then = cloud_field(s, 0, 180, {400, -300}), now = cloud_field(s, 10, 180, {520, -210});      // 200 m of wind and 150 of ours: more than ever happens before a new map is there
    const auto packed = [&](const CloudField& field) {
        std::vector<glm::uvec2> map;
        for (const vec4 v : map_of(field, sun, {kSide, kSide})) map.emplace_back(glm::packHalf2x16({v.x, v.y}), glm::packHalf2x16({v.z, v.w}));
        return map;
    };
    const std::vector<glm::uvec2> old = packed(then), fresh = packed(now);
    std::vector<vec4> ways;
    for (uint32_t i = 0; i < 60000; ++i) {
        const float up = 0.1f + 0.8f * (static_cast<float>(i) + 0.5f) / 60000, turn = 2.39996323f * static_cast<float>(i), across = std::sqrt(1 - up * up);
        ways.emplace_back(across * std::cos(turn), up, across * std::sin(turn), 0);
    }
    const auto seen = [&](const std::vector<glm::uvec2>& map, const CloudField& made) {
        CloudTurns turns;
        turns.fields[turns.older] = turns.fields[turns.newer] = made;
        DayFrame day;
        day_clouds(day, turns, now, {}, what == Forgotten::Wind ? kBreakNoWind : what == Forgotten::Height ? 760u : 0u);
        day.work.z = what == Forgotten::Wind ? kBreakNoWind : what == Forgotten::Height ? 760u : 0u;
        day.map.x = kSide;
        day.to_sun.w = 0.05f;
        day.older = day.newer = reinterpret_cast<VkDeviceAddress>(map.data());
        return walk(cs_seen, 1, now, ways, sun, 0, 0, &day);
    };
    const std::vector<vec4> was = seen(old, then), is = seen(fresh, now);
    // Tops by themselves, 700 metres above the lower side and more: they are what a map without heights puts in the wrong place.
    double off = 0, tops = 0, light = 0, sum = 0;
    for (size_t i = 0; i < ways.size(); ++i) {
        const vec4 v = is[i];
        off += std::abs(static_cast<double>(was[i].w - v.w)) / static_cast<double>(ways.size());
        const glm::uvec2 texel = glm::uvec2(cloud_map_place(vec3(ways[i])) * static_cast<float>(kSide));
        if (from_half(fresh[size_t{texel.y} * kSide + texel.x].y & 0xffff) * now.layer.y < 0.7f) continue;       // beside a cloud, too: there it is as high as the cloud
        ++tops;
        light += static_cast<double>(std::abs(was[i].w - v.w)), sum += static_cast<double>(1 - v.w);
    }
    expect(off < 0.035 && tops > 500 && light / sum < 0.135, text("the old map is %.1f %% off on average, high towers %.0f %%", 100 * off, 100 * light / sum));
}

// For films: when does a cloud pass before the sun? test_clouds sun <hour> <share> <wind m/s> <seconds>, for all winds.
// The one tile of the sky's map in which this direction lies: how much shows through there.
uint32_t piece_of(glm::uvec2 tile, uint32_t rows) { return 4 * ((tile.y + rows * 64 - tile.x * 29 % rows) % rows) + tile.x % 4; }      // as cs_clouds deals them out
double through_towards(const CloudField& field, vec3 d)
{
    const glm::uvec2 tile = glm::min(glm::uvec2(cloud_map_place(d) * glm::vec2(kCloudMap)), kCloudMap - 1u) / 8u;
    std::vector<glm::uvec2> packed(size_t{kCloudMap.x} * kCloudMap.y);
    const CloudFrame frame = {.field = field, .map = reinterpret_cast<VkDeviceAddress>(packed.data()), .to_light = vec4(d, 0.05f), .size = {kCloudMap, piece_of(tile, kCloudMap.y / 8), 1}};
    const VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
    Globals globals = {&push, &noise().lumps, &noise().wisps, nullptr, nullptr};
    CpuGroups groups = {{tile.x / 4, 0, 0}, {tile.x / 4 + 1, 1, 1}};
    cs_clouds(&groups, nullptr, &globals);
    double through = 0;
    for (uint32_t i = 0; i < 64; ++i) through += static_cast<double>(from_half(packed[(tile.y * 8 + i / 8) * size_t{kCloudMap.x} + tile.x * 8 + i % 8].y >> 16)) / 64;
    return through;
}

void shadows_on_the_land(uint32_t mistake = 0)
{
    // Whoever stands in the shadow of a cloud sees it before the sun, in the middle of the world as well as in a hamlet at its edge. So the map of the land has to say of a place what the
    // picture of the sky, made for somebody who stands there, says in the direction of the sun: two different walks through the same clouds.
    std::printf("shadows of clouds on the land\n");
    constexpr int kTimes = 240;
    double differ = 0, shaded = 0, half = 0, sky = 0;
    for (int i = 0; i < kTimes; ++i) {
        const double when = 330.0 * i;                                                     // seconds of wind, for other clouds each time
        const glm::vec2 stands = {-1460.0f + 40.0f * static_cast<float>(i % 73), 892.0f - 64.0f * static_cast<float>(i % 29)};
        const CloudSettings s = clouds_checked({.amount = 0.5f});
        const CloudField field = cloud_field(s, when, 180), here_seen = cloud_field(s, when, 180, mistake == kBreakSkyStaysBehind ? glm::vec2(0) : stands);
        const float up = glm::radians(25.0f + 40.0f * static_cast<float>(i % 7) / 6), around = 0.9f * static_cast<float>(i);
        const vec3 to_sun = {std::cos(up) * std::sin(around), std::sin(up), -std::cos(up) * std::cos(around)};
        float land[8 * 8];
        CloudFrame frame = {.field = field, .map = reinterpret_cast<VkDeviceAddress>(land), .to_light = vec4(to_sun, 0), .size = {8, 8, 0, 0}, .work = {mistake, 0, 0, 0}, .land = {stands / 1000.0f - 0.256f, 0.064f, 0}};
        VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
        Globals globals = {&push, &noise().lumps, &noise().wisps, nullptr, nullptr};
        CpuGroups groups = {{0, 0, 0}, {1, 1, 1}};
        cs_shade(&groups, nullptr, &globals);
        const double here = static_cast<double>(land[4 * 8 + 4]);      // where one stands
        const double there = through_towards(here_seen, to_sun);
        differ += std::abs(here - there) / kTimes;
        sky += (1 - there) / kTimes;
        shaded += (1 - here) / kTimes;
        half += (here > 0.1 && here < 0.9 ? 1.0 : 0.0) / kTimes;
    }
    expect(differ < 0.12, text("%.0f %% of the land lies in shade, %.0f %% on an edge; of %.0f %% the sky says something else (%.0f %% shaded there)", 100 * shaded, 100 * half, 100 * differ, 100 * sky));
}

void before_the_sun(int argc, char** argv)
{
    const auto number = [&](int i, double otherwise) { return argc > i ? std::atof(argv[i]) : otherwise; };
    const double hour = number(2, 11), amount = number(3, 0.5), wind = number(4, 60), seconds = number(5, 12);
    const SunPlace place = sun_place(hour, 48, 80);
    const double e = place.elevation * std::acos(-1.0) / 180, a = (180 - place.compass) * std::acos(-1.0) / 180;
    const vec3 to_sun(std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e));
    for (int from = 0; from < 360; from += 30) {
        std::printf("wind from %3d:", from);
        for (double t = 0; t <= seconds; t += 1) {
            const CloudField field = cloud_field(clouds_checked({.amount = static_cast<float>(amount), .wind = static_cast<float>(wind), .wind_from = static_cast<float>(from)}), t, 180);
            std::printf(" %.1f", through_towards(field, to_sun));
        }
        std::printf("\n");
    }
}

// For eyes: clouds as the map holds them, without a renderer, a denoiser or an upscaler behind it.
// test_clouds look <file.ppm> <hour> <share> <yaw> <pitch> <texels to a side of the map> [<pixels wide>] [<north>] [<day of the year>]
int look(int argc, char** argv)
{
    const auto number = [&](int i, double otherwise) { return argc > i ? std::atof(argv[i]) : otherwise; };
    const float hour = static_cast<float>(number(3, 17.95)), amount = static_cast<float>(number(4, 0.5)), yaw = glm::radians(static_cast<float>(number(5, 0))), pitch = glm::radians(static_cast<float>(number(6, 20)));
    const uint32_t side = std::max(static_cast<uint32_t>(number(7, kCloudMap.x)) / 32u, 1u) * 32u, wide = static_cast<uint32_t>(number(8, 960)), high = wide * 9 / 16;
    DaySettings day;
    day.hours = hour;
    day.north = static_cast<float>(number(9, 100));
    day.day = static_cast<float>(number(10, 80));
    day.clouds = clouds_checked({.amount = amount});
    const AirTables air = air_tables(air_with_haze(day.haze));
    const DayMoment moment = day_moment(air, day, {}, {});
    const glm::uvec2 size = {side, side}, tiles = size / 8u;
    std::vector<glm::uvec2> packed(size_t{size.x} * size.y);

    const vec3 ahead = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)}, right = {std::cos(yaw), 0, -std::sin(yaw)}, up = glm::cross(right, ahead);
    const float half = std::tan(glm::radians(30.0f));
    const auto place = [&](uint32_t x, uint32_t y) {
        const float u = (2 * (static_cast<float>(x) + 0.5f) / static_cast<float>(wide) - 1) * 16 / 9, v = 1 - 2 * (static_cast<float>(y) + 0.5f) / static_cast<float>(high);
        const vec3 d = ahead + half * (u * right + v * up);
        return d.y < 0 ? glm::vec2(-9) : cloud_map_place(d) * static_cast<float>(side);           // below the horizon: nowhere
    };
    std::vector<uint8_t> wanted(size_t{tiles.x} * tiles.y);
    for (uint32_t y = 0; y < high; ++y) {
        for (uint32_t x = 0; x < wide; ++x) {
            const glm::vec2 p = place(x, y);
            if (p.x < 0) continue;
            for (int k = 0; k < 4; ++k) {
                const glm::uvec2 texel = glm::uvec2(glm::clamp(p + glm::vec2(k & 1, k >> 1) - 0.5f, 0.0f, static_cast<float>(side - 1)));
                wanted[size_t{texel.y / 8} * tiles.x + texel.x / 8] = 1;
            }
        }
    }
    std::vector<glm::uvec2> work;
    for (uint32_t i = 0; i < wanted.size(); ++i) {
        if (wanted[i]) work.push_back({i % tiles.x, i / tiles.x});
    }
    const CloudField field = cloud_field(day.clouds, 0, day.north);
    share_work(static_cast<uint32_t>(work.size()), work_threads(), [&](uint32_t i) {
        const uint32_t piece = piece_of(work[i], tiles.y), x = work[i].x / 4;
        const CloudFrame frame = {.field = field, .map = reinterpret_cast<VkDeviceAddress>(packed.data()), .to_light = vec4(moment.to_light, 0.05f), .size = {size, piece, 1}};
        const VkDeviceAddress push = reinterpret_cast<VkDeviceAddress>(&frame);
        Globals globals = {&push, &noise().lumps, &noise().wisps, nullptr, nullptr};
        CpuGroups groups = {{x, 0, 0}, {x + 1, 1, 1}};
        cs_clouds(&groups, nullptr, &globals);
    });

    std::FILE* file = std::fopen(argv[2], "wb");
    if (!file) return std::printf("cannot write %s\n", argv[2]), 1;
    std::fprintf(file, "P6 %u %u 255\n", wide, high);
    const float exposure = std::exp2(moment.stops + 0.2f);
    for (uint32_t y = 0; y < high; ++y) {
        for (uint32_t x = 0; x < wide; ++x) {
            const glm::vec2 p = place(x, y) - 0.5f, low = glm::clamp(glm::floor(p), 0.0f, static_cast<float>(side - 2)), part = glm::clamp(p - low, 0.0f, 1.0f);
            vec4 seen(0, 0, 0, 0.1f);
            if (p.x > -1) {
                seen = vec4(0);
                for (int k = 0; k < 4; ++k) {
                    const glm::uvec2 texel = glm::uvec2(low) + glm::uvec2(k & 1, k >> 1), v = packed[size_t{texel.y} * side + texel.x];
                    seen += ((k & 1) ? part.x : 1 - part.x) * ((k >> 1) ? part.y : 1 - part.y) * vec4(from_half(v.x & 0xffff), from_half(v.x >> 16), from_half(v.y & 0xffff), from_half(v.y >> 16));
                }
                seen.z = std::max(1 - seen.w - seen.y, 0.0f);
            }
            const vec3 light = exposure * (seen.x * moment.cloud_sun + seen.y * moment.cloud_above + seen.z * moment.cloud_below + seen.w * 0.8f * moment.cloud_above);
            for (int c = 0; c < 3; ++c) {
                const float shown = 1 - std::exp(-light[c]);
                std::fputc(static_cast<int>(255 * (shown <= 0.0031308f ? 12.92f * shown : 1.055f * std::pow(shown, 1 / 2.4f) - 0.055f) + 0.5f), file);
            }
        }
    }
    std::fclose(file);
    return 0;
}

int caught(const char* name, uint32_t mistake, const auto& test)
{
    std::printf("-- mistake %u, %s: a failure wanted\n", mistake, name);
    const int before = g_failures;
    test();
    const bool found = g_failures > before;
    g_failures = before;
    if (!found) std::printf("FAIL mistake %u is not noticed\n", mistake);
    return found ? 0 : 1;
}

}   // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 1 && std::string(argv[1]) == "sun") return before_the_sun(argc, argv), 0;
    if (argc > 2 && std::string(argv[1]) == "look") return look(argc, argv);
    if (argc > 2 && std::string(argv[1]) == "places") return write_places(argc, argv);
    if (argc > 1 && std::string(argv[1]) == "shape") return outline(), islands(), shape(), light_and_cover(), 0;
    if (argc > 1) {
        for (float k = 0.25f; k < 0.90f; k += 0.025f) {
            double open = 0;
            for (int i = 0; i < kPlaces; ++i) {
                const float where = 7.3f * static_cast<float>(i);
                CloudField f = cloud_field(clouds_checked({.amount = 0.4f}), 0, 180);
                f.layer.z = k;
                f.offset.x = where, f.offset.y = 1.7f * where;
                open += on_the_ground(map_of(f, {0, 1, 0})).open / kPlaces;
            }
            std::printf("%.3f %.3f\n", static_cast<double>(k), 1 - open);
        }
        return 0;
    }
    turns();
    rest();
    other_clouds();
    square();
    light_and_cover();
    outline();
    steps();
    islands();
    shape();
    by_chance();
    drift();
    shadows_on_the_land();
    const int missed = caught("shadows lie straight below their clouds", 542, [] { shadows_on_the_land(542); }) + caught("the sky stays behind when one walks away", kBreakSkyStaysBehind, [] { shadows_on_the_land(kBreakSkyStaysBehind); }) + caught("a finished map is shown at once", kBreakCloudsJump, [] { turns(kBreakCloudsJump); }) + caught("the wind is forgotten", kBreakNoWind, [] { drift(Forgotten::Wind); }) + caught("all clouds are taken for one level", 760, [] { drift(Forgotten::Height); }) +
                       caught("steps run out before a ray is through", 750, [] { steps(750); }) + caught("no cloud stands in the shadow of another", 751, [] { by_chance(751); }) + caught("clouds twice as high as they should be", 752, [] { shape(2); }) + caught("heads eat as deep on a flat dome as on a steep one", 753, [] { islands(753); });
    g_failures += missed;
    std::printf("%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
