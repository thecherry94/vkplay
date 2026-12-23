// The rings that rain makes on water (shaders/rain_rings.slang), without a
// GPU: against rings worked out in double precision by asking all squares
// around, not only the four closest.
#include "base/rain.h"
#include "base/tests/cpu_shader.h"

#include <cmath>
#include <cstdio>
#include <string>

extern "C" void cs_rings(CpuGroups* groups, void* entry_parameters, void* globals);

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

glm::dvec3 rain_random(int64_t x, int64_t z, uint32_t number)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(z) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    h ^= h >> 15;
    return {(h & 2047) / 2048.0, (h >> 11 & 2047) / 2048.0, (h >> 22) / 1024.0};
}

// Water at height 0 with a roof over x > 1.
RainMap pond()
{
    RainMap map = {.corner = {-10, -10}, .per_metre = 20, .size = {400, 400}, .heights = std::vector<float>(160000, 0.0f)};
    for (size_t i = 0; i < map.heights.size(); ++i) map.heights[i] = i % 400 >= 220 ? 3.0f : 0.0f;
    return map;
}

glm::dvec2 slope(const RainMap& map, double amount, double clock, glm::dvec2 at)
{
    glm::dvec2 sum(0);
    const int64_t mx = static_cast<int64_t>(std::floor(at.x / 0.42)), mz = static_cast<int64_t>(std::floor(at.y / 0.42));
    for (int64_t z = mz - 2; z <= mz + 2; ++z) {
        for (int64_t x = mx - 2; x <= mx + 2; ++x) {
            for (uint32_t which = 0; which < 3; ++which) {
                const double turn = std::fmod(clock, 256.0) + rain_random(x, z, 5000 + which).x, age = turn - std::floor(turn);
                const glm::dvec3 drop = rain_random(x, z, 6000 + 256 * which + (static_cast<uint32_t>(std::floor(turn)) & 255));
                if (age >= 0.8 || drop.z >= amount) continue;
                const glm::dvec2 middle = (glm::dvec2(x, z) + glm::dvec2(drop)) * 0.42, away = at - middle;
                const double distance = std::max(glm::length(away), 1e-4), behind = distance - age * 0.22, inside = 1 - behind * behind / (0.032 * 0.032);
                if (inside <= 0 || !open_to_sky(map, glm::vec3(middle.x, 0, middle.y))) continue;
                sum += away / distance * (0.16 * inside * inside * (1 - age / 0.8) * std::sin(2 * 3.14159265358979 / 0.034 * behind));
            }
        }
    }
    return sum;
}

constexpr VkExtent2D kGrid = {200, 200};
CpuImage probe(const RainMap& map, float amount, double clock, uint32_t mistake, glm::vec2 corner)
{
    const RainData rain = rain_data(map, reinterpret_cast<VkDeviceAddress>(map.heights.data()), amount, clock, mistake);
    CpuImage slopes(kGrid);
    const struct {
        const RainData* rain;
        glm::vec2 corner;
        float step, height;
    } push = {&rain, corner, 0.0123f, 0.0f};
    struct {
        const void* push;
        CpuImage* slopes;
    } globals = {&push, &slopes};
    cpu_dispatch(cs_rings, kGrid, [&](const auto& go) { go(&globals); });
    return slopes;
}
struct Off {
    double worst = 0, rms = 0, steep = 0, water = 0;    // steep: mean slope (rms); water: share that is not level
};
Off off(const RainMap& map, float amount, double clock, uint32_t mistake, glm::vec2 corner)
{
    const CpuImage got = probe(map, amount, clock, mistake, corner);
    Off o;
    for (uint32_t y = 0; y < kGrid.height; ++y) {
        for (uint32_t x = 0; x < kGrid.width; ++x) {
            const glm::dvec2 at = glm::dvec2(corner) + 0.0123 * glm::dvec2(x, y), right = slope(map, amount, clock, at);
            const glm::vec4& p = got.pixels[size_t{y} * kGrid.width + x];
            const double wrong = glm::length(glm::dvec2(p.x, p.y) - right);
            if (!(wrong <= o.worst)) o.worst = wrong;
            o.rms += wrong * wrong / got.pixels.size();
            o.steep += glm::dot(right, right) / got.pixels.size();
            o.water += (glm::length(right) > 0.01) / double(got.pixels.size());
            // The normal leans against the slope.
            if (glm::length(glm::dvec2(p.z, p.w) + glm::dvec2(p.x, p.y) / std::sqrt(1 + glm::dot(glm::dvec2(p.x, p.y), glm::dvec2(p.x, p.y)))) > 1e-4) o.worst = 1;
        }
    }
    o.rms = std::sqrt(o.rms);
    o.steep = std::sqrt(o.steep);
    return o;
}

}   // namespace

int main()
{
    const RainMap map = pond();
    double worst = 0;
    Off open;
    for (const double clock : {0.0, 3.3, 255.97, 1e5 + 0.4}) {
        for (const glm::vec2 corner : {glm::vec2(-3, -3), glm::vec2(-0.5f, 1), glm::vec2(-9, 5)}) {
            open = off(map, 1, clock, 0, corner);
            worst = std::max(worst, open.worst);
        }
    }
    expect(worst < 0.01, text("rings where they should be, also across the squares' borders: %.4f off at most", worst));
    const Off heavy = off(map, 1, 3.3, 0, {-3, -3}), light = off(map, 0.3f, 3.3, 0, {-3, -3});
    expect(heavy.water > 0.2 && light.water < 0.6 * heavy.water && light.water > 0.03, text("in motion: %.0f %% of the water in heavy rain (slope %.3f), %.0f %% in light rain", 100 * heavy.water, heavy.steep, 100 * light.water));
    const Off stands = off(map, 1, 3.3, 204, {-3, -3}), dry = off(map, 1, 3.3, 205, {0.4f, -3});
    expect(stands.rms > 0.02, text("rings that do not spread (204): %.3f", stands.rms));
    expect(dry.rms > 0.01, text("rings under a roof (205): %.3f", dry.rms));
    bool level = true;
    for (const glm::vec4& p : probe(map, 0, 3.3, 0, {-3, -3}).pixels) level = level && p.z == 0 && p.w == 0;
    for (const glm::vec4& p : probe({}, 1, 3.3, 0, {-3, -3}).pixels) level = level && p.z == 0 && p.w == 0;
    expect(level, "without rain, or without a map, the water is level");
    std::printf("%s\n", g_failures == 0 ? "rings ok" : "rings WRONG");
    return g_failures == 0 ? 0 : 1;
}
