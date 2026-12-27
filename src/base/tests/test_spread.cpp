// The shine of curved things, spread over the pixel (shaders/spread.slang), without a GPU: a pixel that covers a piece of a smooth ball, asked at 4096
// places, against the one place that is asked in a frame.
#include "base/tests/cpu_shader.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

extern "C" void ask_spread(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void ask_shine(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[320];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

struct Asked {
    glm::vec4 n_x = {}, n_y = {}, normal = {0, 0, 1, 0}, half_way = {0, 0, 1, 0};
};
struct Probe {
    const Asked* asked = nullptr;
    float* answers = nullptr;
};
std::vector<float> ask(void (*entry)(CpuGroups*, void*, void*), std::vector<Asked> asked)
{
    const size_t wanted = asked.size();
    const auto rows = static_cast<uint32_t>((wanted + 8191) / 8192 * 8);
    asked.resize(size_t{rows} * 1024);
    std::vector<float> answers(asked.size());
    const Probe push = {asked.data(), answers.data()};
    const void* globals = &push;
    cpu_dispatch(entry, {1024, rows}, [&](const auto& go) { go(&globals); });
    answers.resize(wanted);
    return answers;
}
float spread(float roughness, glm::vec3 n_x, glm::vec3 n_y) { return ask(ask_spread, {{.n_x = glm::vec4(n_x, roughness), .n_y = glm::vec4(n_y, 0)}})[0]; }

// What has no curve stays as it is, to the last bit, also after the rounding of a rasterizer.
void test_flat()
{
    std::mt19937 random(3);
    std::uniform_real_distribution<float> share(0, 1), rounding(-3e-7f, 3e-7f);
    std::vector<Asked> asked;
    for (int i = 0; i < 20000; ++i) {
        const auto noise = [&] { return glm::vec3(rounding(random), rounding(random), rounding(random)); };
        asked.push_back({.n_x = glm::vec4(noise(), share(random)), .n_y = glm::vec4(noise(), 0)});
    }
    const std::vector<float> got = ask(ask_spread, asked);
    size_t changed = 0;
    for (size_t i = 0; i < got.size(); ++i) changed += got[i] != asked[i].n_x.w;
    expect(changed == 0, text("%zu of %zu flat places changed", changed, got.size()));

    // Pipes, thin and thick, lying any way across the pixels.
    std::vector<Asked> pipes;
    std::uniform_real_distribution<float> any(-1, 1);
    for (int i = 0; i < 20000; ++i) {
        const glm::vec3 around = glm::normalize(glm::vec3(any(random), any(random), any(random)) + glm::vec3(0, 0, 1e-3f)) * share(random);
        pipes.push_back({.n_x = glm::vec4(around * any(random), 0.045f + 0.5f * share(random)), .n_y = glm::vec4(around * any(random), 0)});
    }
    const std::vector<float> on_pipes = ask(ask_spread, pipes);
    changed = 0;
    for (size_t i = 0; i < on_pipes.size(); ++i) changed += on_pipes[i] != pipes[i].n_x.w;
    expect(changed == 0, text("%zu of %zu places on pipes changed", changed, on_pipes.size()));
}

// Never smoother, never beyond 1, more turning is never less rough, and without a jump where it begins.
void test_order()
{
    double jump = 0;
    bool ordered = true;
    for (const float roughness : {0.0f, 0.045f, 0.1f, 0.5f, 1.0f}) {
        std::vector<Asked> asked;
        for (int i = 0; i <= 4000; ++i) asked.push_back({.n_x = {static_cast<float>(i) / 2000.0f, 0, 0, roughness}, .n_y = {0, static_cast<float>(i) / 2000.0f, 0, 0}});
        const std::vector<float> got = ask(ask_spread, asked);
        for (size_t i = 0; i < got.size(); ++i) {
            ordered &= got[i] >= roughness && got[i] <= 1.0f && (i == 0 || got[i] >= got[i - 1]);
            if (i > 0 && roughness >= 0.045f) jump = std::max(jump, static_cast<double>(got[i] - got[i - 1]));
        }
    }
    expect(ordered && jump < 0.01, text("from flat to a whole turn it only gets rougher, by at most %.4f for 0.0005 radians", jump));
}

// book-begin: ball
// Two numbers for a pixel on a ball. How far the light that a frame shows of a lamp is from what the whole pixel shows of it, for lamps in all
// directions near the mirrored one: 0 right, 1 none of it there. And how much brighter than right it is at most: that is the flash.
struct Off {
    double shape = 0, flash = 0;
};
Off off_on_ball(float painted, float turns, float looks)
{
    // The ball and the pixel are the same all around, so lamps in one row say everything. The places lie closer than the shine of one of them is wide.
    constexpr int kPlaces = 448, kLamps = 48;
    const float reach = 1.3f * turns + 4.0f * painted * painted;
    std::vector<Asked> places(size_t{kPlaces} * kPlaces);
    std::vector<double> weights(places.size());
    double all = 0;
    for (size_t i = 0; i < places.size(); ++i) {
        // A round pixel with soft edges: a bell curve whose variance is that in spread.slang.
        const float x = (static_cast<float>(i % kPlaces) + 0.5f) / kPlaces * 3 - 1.5f, y = (static_cast<float>(i / kPlaces) + 0.5f) / kPlaces * 3 - 1.5f;
        places[i].normal = glm::vec4(glm::normalize(glm::vec3(x * turns, y * turns, 1)), 0);
        all += weights[i] = std::exp(-(x * x + y * y) / (2 * 0.159155));
    }
    double sum = 0, differs = 0, highest = 0, shown_highest = 0;
    for (int l = 0; l < kLamps; ++l) {
        const float away = (static_cast<float>(l) + 0.5f) / kLamps * reach;
        const glm::vec3 half_way = glm::normalize(glm::vec3(away, 0, 1));
        for (Asked& a : places) a.half_way = glm::vec4(half_way, painted);
        const std::vector<float> seen = ask(ask_shine, places);
        double right = 0;
        for (size_t i = 0; i < seen.size(); ++i) right += weights[i] / all * seen[i];
        const double shown = ask(ask_shine, {{.half_way = glm::vec4(half_way, looks)}})[0];
        sum += away * right, differs += away * std::abs(right - shown);       // so many lamps lie around at this distance
        highest = std::max(highest, right), shown_highest = std::max(shown_highest, shown);
    }
    return {differs / sum, shown_highest / highest};
}
// book-end: ball

void test_ball()
{
    // An eye: 8 mm of radius, roughness 0.06, pixels of 2.8 mm that become some of 1.04 mm. A kettle close by.
    for (const auto& [name, painted, turns] : {std::tuple{"an eye, a rendered pixel at 1.3 m", 0.06f, 0.35f}, std::tuple{"an eye, a shown pixel", 0.06f, 0.13f}, std::tuple{"a kettle at 1 m", 0.15f, 0.02f}}) {
        const float looks = spread(painted, {turns, 0, 0}, {0, turns, 0});
        const Off before = off_on_ball(painted, turns, painted), after = off_on_ball(painted, turns, looks);
        expect(after.shape < 0.5 && after.flash < 1.5, text("%s looks as rough as %.3f instead of %.2f: %.2f off instead of %.2f, a lamp at most %.2f times too bright instead of %.0f", name, looks, painted, after.shape, before.shape, after.flash, before.flash));
        if (turns > 0.1f) {
            expect(before.shape > 1 && before.flash > 20, text("%s as it is painted is wrong", name));
            const float half = spread(painted, {turns / 2, 0, 0}, {0, turns / 2, 0}), twice = spread(painted, {turns * 2, 0, 0}, {0, turns * 2, 0});
            expect(off_on_ball(painted, turns, half).shape > after.shape && off_on_ball(painted, turns, twice).shape > after.shape, "half as much and twice as much are both worse");
        }
    }
}

}   // namespace

int main()
{
    test_flat();
    test_order();
    test_ball();
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures == 0 ? 0 : 1;
}
