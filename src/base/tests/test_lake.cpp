// What a lake looks like in one pixel (lake.slang), without a graphics card: five facets stand for all the waves in it, and here they are held against a hundred thousand. The sun
// in the water has to be as much light as the water throws back of a whole sky that is as bright. And the edge: wet stones.
//   test_lake [<number of a deliberate mistake>]
#include "base/path_scene.h"
#include "base/reference/material.h"
#include "base/tests/cpu_shader.h"
#include "base/water.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <random>
#include <vector>

extern "C" void ask_lake(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_problems = 0;
void expect(bool ok, const char* what)
{
    if (!ok) ++g_problems;
    std::printf("%s %s\n", ok ? "  ok  " : "WRONG ", what);
}

// All of it must match test_lake_probe.slang.
struct Question {
    glm::vec4 at, v, to_sun, slopes;
};
struct Answer {
    glm::vec4 light, normal, slope, stone, look, looked;
};
struct Push {
    const WaterData* water;
    const Question* questions;
    Answer* answers;
    PathEnvironment sky;
    uint32_t count, mistake;
};
struct Globals {
    const Push* push;
    void* waves[2];
    void *along, *shore, *away, *between, *depths, *around, *far_and_wide, *edge;
    const void* frame;
    void* gbuffer[5];
};

// A sky that is bright at the horizon and dark above, warmer on one side; and its light in any direction.
constexpr uint32_t kWide = 256, kHigh = 128;
glm::vec3 sky_light(glm::vec3 d)
{
    const float low = std::pow(1 - std::max(d.y, 0.0f), 4.0f);
    return glm::vec3(0.2f, 0.35f, 0.7f) + low * glm::vec3(1.0f, 0.9f, 0.7f) + 0.3f * (1 + d.x) * glm::vec3(1, 0.5f, 0.2f);
}
struct Sky {
    std::vector<glm::vec4> texels;
    PathEnvironment ref;
    Sky()
    {
        for (uint32_t y = 0; y < kHigh; ++y) {
            for (uint32_t x = 0; x < kWide; ++x) {
                const float across = (float(x) + 0.5f) / kWide, down = (float(y) + 0.5f) / kHigh * std::numbers::pi_v<float>, turn = (across - 0.5f) * 2 * std::numbers::pi_v<float>;
                // As image_position in environment.slang.
                texels.push_back(glm::vec4(sky_light({std::sin(down) * std::sin(turn), std::cos(down), -std::sin(down) * std::cos(turn)}), 0));
            }
        }
        ref.texels = reinterpret_cast<VkDeviceAddress>(texels.data());
        ref.size = {kWide, kHigh, 0, 0};
    }
};

WaterData lake_water(const std::vector<glm::vec2>& slopes)
{
    const Pool pool = {.rect = {-1000, -1000, 1000, 1000}, .level = -44, .bottom = -60, .wind = {4, 330, 400}, .body = {0.004f, 0.02f, 0.017f}};
    MaterialData water;
    water.base_color = {0.997f, 0.999f, 0.9984f, 1};
    water.clear = 1.333f;
    WaterData data = water_at(pool, water, 3, true);
    data.slopes = reinterpret_cast<VkDeviceAddress>(slopes.data());
    return data;
}

std::vector<Answer> ask(const WaterData& water, const Sky& sky, const std::vector<Question>& questions, uint32_t mistake)
{
    std::vector<Answer> answers(questions.size());
    const Push push = {&water, questions.data(), answers.data(), sky.ref, static_cast<uint32_t>(questions.size()), mistake};
    alignas(16) const float frame[28] = {};         // no panorama
    Globals globals = {};
    globals.push = &push;
    globals.frame = frame;
    CpuGroups groups = {{0, 0, 0}, {(push.count + 63) / 64, 1, 1}};
    ask_lake(&groups, nullptr, &globals);
    return answers;
}

glm::vec3 up_at(float degrees, float around) { return {std::cos(glm::radians(degrees)) * std::sin(around), std::sin(glm::radians(degrees)), std::cos(glm::radians(degrees)) * std::cos(around)}; }

// ---- Five facets for all ----------------------------------------------------------------

void facets(const WaterData& water, const Sky& sky, uint32_t mistake)
{
    std::printf("five facets against a hundred thousand: light, share thrown back, area seen\n");
    std::mt19937 bits(7);
    const auto chance = [&] { return (static_cast<double>(bits()) + 0.5) / 4294967296.0; };
    const glm::vec2 wind(water.wind);
    double worst_light = 0, worst_share = 0, worst_area = 0, worst_look = 0, worst_look_share = 0;
    for (const float height : {2.0f, 5.0f, 12.0f, 30.0f, 70.0f}) {
        for (const float variance : {0.0005f, 0.004f, 0.014f}) {
            const glm::vec3 v = up_at(height, 0.9f);
            const glm::vec2 mean(0.02f, -0.01f), lost(variance, 0.7f * variance);
            // In the world: x along the wind and z across, turned.
            glm::dvec3 light(0);
            double area = 0, share = 0;
            constexpr int kMany = 100000;
            for (int i = 0; i < kMany; ++i) {
                const double r = std::sqrt(-2 * std::log(chance())), a = 2 * std::numbers::pi * chance();
                const glm::vec2 s = mean + glm::sqrt(lost) * glm::vec2(r * std::cos(a), r * std::sin(a)), slope(wind.x * s.x - wind.y * s.y, wind.y * s.x + wind.x * s.y);
                const glm::vec3 up(-slope.x, 1, -slope.y), n = glm::normalize(up);
                const double turned = std::max(glm::dot(up, v), 0.0f);
                if (turned <= 0) continue;
                const double thrown = ref::face_shares(glm::dot(n, v), 1, 1.333).mirrors;
                glm::vec3 on = glm::reflect(-v, n);
                on.y = std::abs(on.y);
                area += turned;
                share += turned * thrown;
                light += turned * thrown * glm::dvec3(sky_light(on));
            }
            std::vector<Question> questions;
            for (int i = 0; i < 1024; ++i) questions.push_back({{0, 0, 1, chance()}, glm::vec4(v, chance()), {0, 1, 0, chance()}, {mean, lost}});
            glm::dvec3 got(0);
            double got_share = 0, got_area = 0;
            for (const Answer& a : ask(water, sky, questions, mistake)) got += glm::dvec3(a.light) / 1024.0, got_share += a.light.w / 1024.0, got_area += a.normal.w / 1024.0;
            const double off = got.g / (light.g / area) - 1, off_share = got_share / (share / area) - 1, off_area = got_area / (area / kMany) - 1;
            std::printf("  %4.0f degrees above the water, slopes vary by %.4f: light %+5.1f %%, share %.3f (%+5.1f %%), area %+5.1f %%\n", double(height), double(variance), 100 * off, share / area, 100 * off_share, 100 * off_area);
            // One look instead: into the sky, evenly blurred over as much of it as the shader says.
            const Answer one = ask(water, sky, {questions.front()}, mistake).front();
            glm::dvec3 looked(0);
            for (int i = 0; i < 64 * 16; ++i) {
                const glm::vec2 p = glm::vec2(one.look) + (glm::vec2(i % 16, i / 16) + 0.5f - glm::vec2(8, 32)) / glm::vec2(16, 64) * glm::vec2(one.look.z, one.look.w);
                const float turn = 2 * std::numbers::pi_v<float> * (p.x - 0.5f), up = 0.5f * std::numbers::pi_v<float> * p.y * p.y;
                looked += glm::dvec3(sky_light({std::sin(turn) * std::cos(up), std::sin(up), -std::cos(turn) * std::cos(up)})) / 1024.0;
            }
            const double look = looked.g * double(one.looked.y) / (light.g / area) - 1, look_share = double(one.looked.y) / (share / area) - 1;
            std::printf("        in one look: light %+5.1f %%, share %+5.1f %%, area %+5.1f %%\n", 100 * look, 100 * look_share, 100 * (double(one.looked.x) / (area / kMany) - 1));
            worst_look = std::max(worst_look, std::abs(look)), worst_look_share = std::max(worst_look_share, std::abs(look_share));
            worst_light = std::max(worst_light, std::abs(off)), worst_share = std::max(worst_share, std::abs(off_share)), worst_area = std::max(worst_area, std::abs(off_area));
        }
    }
    expect(worst_light < 0.06 && worst_share < 0.06, "they throw back as much light");
    expect(worst_look < 0.06 && worst_look_share < 0.04, "one look is close to them");
    expect(worst_area < 0.06, "and are as large for the viewer");
}

// ---- The sun ----------------------------------------------------------------------------

double thrown_up(glm::vec3 v, glm::vec2 lost, glm::vec2 wind)
{
    std::mt19937 bits(11);
    const auto chance = [&] { return (static_cast<double>(bits()) + 0.5) / 4294967296.0; };
    double area = 0, share = 0;
    for (int i = 0; i < 200000; ++i) {
        const double r = std::sqrt(-2 * std::log(chance())), a = 2 * std::numbers::pi * chance();
        const glm::vec2 s = glm::sqrt(lost) * glm::vec2(r * std::cos(a), r * std::sin(a));
        const glm::vec3 up(-(wind.x * s.x - wind.y * s.y), 1, -(wind.y * s.x + wind.x * s.y)), n = glm::normalize(up);
        const double turned = std::max(glm::dot(up, v), 0.0f);
        area += turned;
        if (turned > 0 && glm::reflect(-v, n).y > 0) share += turned * ref::face_shares(glm::dot(n, v), 1, 1.333).mirrors;
    }
    return share / area;
}
// Suns everywhere, one beside the other, are an even sky. So all their images in the water together are as bright as that share of light that the water throws back.
void sun(const WaterData& water, const Sky& sky, uint32_t mistake)
{
    std::printf("the sun in the water\n");
    double worst = 0;
    for (const float height : {8.0f, 20.0f, 45.0f}) {
        for (const float variance : {0.002f, 0.012f}) {
            std::vector<Question> questions;
            std::vector<double> angles;
            constexpr int kRows = 500, kColumns = 1200;
            for (int y = 0; y < kRows; ++y) {
                for (int x = 0; x < kColumns; ++x) {
                    const float up = (float(y) + 0.5f) / kRows, turn = (float(x) + 0.5f) / kColumns * 2 * std::numbers::pi_v<float>, flat = std::sqrt(1 - up * up);
                    questions.push_back({{0, 0, 1, 0.5f}, glm::vec4(up_at(height, 0.4f), 0.5f), {flat * std::sin(turn), up, flat * std::cos(turn), 0.5f}, {0, 0, variance, 0.7f * variance}});
                }
            }
            double all = 0;
            for (const Answer& a : ask(water, sky, questions, mistake)) all += double(a.slope.z) * 2 * std::numbers::pi / (kRows * kColumns);
            // Where a wave throws the sun down onto the next one nobody follows it, so those do not count here.
            const double thrown = thrown_up(up_at(height, 0.4f), {variance, 0.7f * variance}, glm::vec2(water.wind));
            std::printf("  %2.0f degrees above the water, slopes vary by %.3f: %.4f, of an even sky %.4f\n", double(height), double(variance), all, thrown);
            worst = std::max(worst, std::abs(all / thrown - 1));
        }
    }
    expect(worst < 0.08, "suns everywhere are as bright in the water as an even sky");
}

// ---- The waves of the reference -----------------------------------------------------------

void slopes_by_address(const WaterData& water, const std::vector<glm::vec2>& slopes, const Sky& sky, uint32_t mistake)
{
    const glm::vec2 wind(water.wind), across(-wind.y, wind.x);
    std::vector<Question> questions;
    std::vector<glm::vec2> wanted;
    for (int i = 0; i < 400; ++i) {
        // Where a cell of the fine map has its middle; the coarse one lies anywhere and is worked out here once more.
        const glm::uvec2 cell(i * 37 % 256, i * 101 % 256);
        const glm::vec2 p = (glm::vec2(cell) + 0.5f) / 256.0f * kWaveMapSize[1] + kWaveMapSize[1] * 11.0f * glm::vec2(i % 19, i % 17);
        const auto read = [&](uint32_t map, glm::ivec2 at) { return slopes[size_t{map} * 65536 + size_t(at.y & 255) * 256 + size_t(at.x & 255)]; };
        const glm::vec2 c = p / kWaveMapSize[0] * 256.0f - 0.5f, low = glm::floor(c), part = c - low;
        const glm::ivec2 k(low);
        const glm::vec2 s = glm::mix(glm::mix(read(0, k), read(0, k + glm::ivec2(1, 0)), part.x), glm::mix(read(0, k + glm::ivec2(0, 1)), read(0, k + 1), part.x), part.y) + read(1, glm::ivec2(cell));
        wanted.push_back(wind * s.x + across * s.y);
        questions.push_back({glm::vec4(wind * p.x + across * p.y, 1, 0.5f), glm::vec4(0, 1, 0, 0.5f), {0, 1, 0, 0.5f}, {0, 0, 0.01f, 0.01f}});
    }
    const std::vector<Answer> answers = ask(water, sky, questions, mistake);
    double off = 0;
    float least = 9, most = 0;
    for (size_t i = 0; i < answers.size(); ++i) {
        const glm::vec2 got(answers[i].slope);
        const float much = glm::dot(got, wanted[i]) / glm::dot(wanted[i], wanted[i]);       // the breeze
        off = std::max(off, double(glm::length(got - much * wanted[i])));
        if (glm::length(wanted[i]) > 0.02f) least = std::min(least, much), most = std::max(most, much);
    }
    std::printf("the reference reads the same waves, at most %.4f apart, %.2f to %.2f times as steep where the breeze is weak or strong\n", off, double(least), double(most));
    expect(off < 3e-3 && least > 0.28f && most < 1.27f && most > 2 * least, "the reference reads the same waves");
}

// ---- The edge ------------------------------------------------------------------------------

void edge(const WaterData& water, const std::vector<glm::vec2>&, const Sky& sky, uint32_t mistake)
{
    const float heights[] = {-1, -0.01f, 0.005f, 0.2f};
    std::vector<Question> questions;
    for (const float h : heights) {
        for (int i = 0; i < 100; ++i) questions.push_back({{0.31f * float(i), 0.17f * float(i), h, 0.5f}, glm::vec4(0, 1, 0, 0.5f), {0, 1, 0, 0.5f}, {0, 0, 0.01f, 0.01f}});
    }
    const std::vector<Answer> a = ask(water, sky, questions, mistake);
    glm::vec4 mean[4] = {};
    for (size_t i = 0; i < a.size(); ++i) mean[i / 100] += a[i].stone / 100.0f;
    for (int k = 0; k < 4; ++k) std::printf("  a stone %+.3f m above the water: %.3f %.3f %.3f, roughness %.2f\n", double(heights[k]), double(mean[k].r), double(mean[k].g), double(mean[k].b), double(mean[k].a));
    expect(glm::length(mean[3] - glm::vec4(0.5f, 0.35f, 0.2f, 0.8f)) < 1e-4f, "a stone that no wave reaches is as it was");
    expect(mean[2].g / 0.35f > 0.35f && mean[2].g / 0.35f < 0.6f && mean[2].a < 0.4f && mean[2].r / mean[2].b > 0.5f / 0.2f * 1.2f, "at the water it is wet: half as bright, more colourful, and it shines");
    expect(mean[0].g < 0.8f * 0.35f && mean[0].g > mean[2].g && mean[0].a > 0.79f, "in the water the stone is darker as well, and the rest is done by the water above it");
}

}   // namespace

int main(int argc, char** argv)
{
    const uint32_t mistake = argc > 1 ? static_cast<uint32_t>(std::atoi(argv[1])) : 0;
    const std::vector<glm::vec2> slopes = wave_slopes(wave_spectrum({4, 330, 400}), 3);
    const WaterData water = lake_water(slopes);
    const Sky sky;
    facets(water, sky, mistake);
    sun(water, sky, mistake);
    slopes_by_address(water, slopes, sky, mistake);
    edge(water, slopes, sky, mistake);
    expect(CpuImage::faults == 0, "no access outside a picture");
    std::printf("%d wrong\n", g_problems);
    return g_problems == 0 ? 0 : 1;
}
