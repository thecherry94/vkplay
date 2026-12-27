// Water and clear bodies without a graphics card: bending, tint and total reflection against
// other formulas; the waves; the pattern they make of the sun, against millions of single rays;
// what floats; and the file that describes a pool.
//   test_water [<number of a deliberate mistake>]
#include "base/model.h"
#include "base/reference/material.h"
#include "base/tests/cpu_shader.h"
#include "base/water.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

extern "C" void ask_water(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void ask_face(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void ask_shadow(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void ask_foam(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_problems = 0;
void expect(bool ok, const char* what)
{
    if (!ok) ++g_problems;
    std::printf("%s %s\n", ok ? "  ok  " : "WRONG ", what);
}

struct Question {
    glm::vec4 at, to_sun;
};
struct Answer {
    glm::vec4 first, second;
};
struct Push {
    const WaterData* water;
    const Question* questions;
    Answer* answers;
    uint32_t count, mistake;
};
std::vector<Answer> ask(void (*shader)(CpuGroups*, void*, void*), const WaterData& water, const std::vector<Question>& questions, uint32_t mistake)
{
    std::vector<Answer> answers(questions.size());
    const Push push = {&water, questions.data(), answers.data(), static_cast<uint32_t>(questions.size()), mistake};
    const Push* globals = &push;
    CpuGroups groups = {{0, 0, 0}, {(push.count + 63) / 64, 1, 1}};
    shader(&groups, nullptr, &globals);
    return answers;
}

const Pool kPool = {.rect = {-0.45f, 0.83f, 1.85f, 2.07f}, .level = 0.085f, .bottom = -0.413f, .fall = {1.44f, 1.23f}, .strength = 1.0f, .foam = 0.05f, .swell = 0.012f};
MaterialData filling()
{
    MaterialData m;
    m.base_color = {0.988f, 0.9975f, 0.9978f, 1};
    m.clear = 1.333f;
    return m;
}

// ---- One face ------------------------------------------------------------------------

void faces(uint32_t mistake)
{
    std::vector<Question> questions;
    for (const double index : {1.0 / 1.333, 1.333, 1.0 / 1.5, 1.5, 1.0 / 2.4, 2.4}) {
        for (int i = 0; i <= 89; ++i) {
            const double a = glm::radians(i + 0.5 * (i < 89)), turn = 0.7 * i;
            const glm::dvec3 n = glm::normalize(glm::dvec3(std::cos(turn), 1.5, std::sin(2 * turn))), x = glm::normalize(glm::cross(n, glm::dvec3(0.3, 0.1, 1)));
            questions.push_back({glm::vec4(glm::vec3(x * std::sin(a) - n * std::cos(a)), 0.01f * static_cast<float>(i)), glm::vec4(glm::vec3(n), static_cast<float>(index))});
        }
    }
    const std::vector<Answer> answers = ask(ask_face, {}, questions, mistake);
    double bent = 0, share = 0, tint = 0;
    int sides = 0, total = 0;
    for (size_t i = 0; i < questions.size(); ++i) {
        const glm::dvec3 d(questions[i].at), n(questions[i].to_sun);
        const double ratio = questions[i].to_sun.w, cosine = -glm::dot(d, n), sine = std::sqrt(1 - cosine * cosine);
        const ref::FaceShares face = ref::face_shares(cosine, ratio, 1);
        const bool passes = face.cosine_on > 0;
        total += passes ? 0 : 1;
        if ((answers[i].first.w > 0) != passes) ++sides;
        share = std::max(share, std::abs(answers[i].second.x - face.mirrors));
        if (passes && answers[i].first.w > 0) {
            // By angles: the way on lies in the plane of both, asin(ratio * sin) from the normal's other side.
            const double on = std::asin(std::min(ratio * sine, 1.0));
            const glm::dvec3 along = sine > 1e-9 ? (d + n * cosine) / sine : glm::dvec3(0);
            bent = std::max(bent, glm::length(glm::dvec3(answers[i].first) - (along * std::sin(on) - n * std::cos(on))));
        }
        const double metres = questions[i].at.w;
        tint = std::max(tint, glm::length(glm::dvec3(answers[i].second.y, answers[i].second.z, answers[i].second.w) -
                                          glm::dvec3(std::exp(100 * metres * std::log(0.99)), std::exp(100 * metres * std::log(0.95)), std::exp(100 * metres * std::log(0.8)))));
    }
    std::printf("%zu faces, %d throw all light back: bent wrongly by %.6f, shares off by %.6f, tint by %.6f\n", questions.size(), total, bent, share, tint);
    expect(sides == 0 && total > 100, "all light is thrown back where it should be, and only there");
    expect(bent < 2e-3, "light is bent as Snell says");        // where nearly all is thrown back, single precision has few digits left
    expect(share < 2e-3, "each face throws back what Fresnel says");
    expect(tint < 1e-5, "twice the way takes the same share twice");
}

// ---- Waves ----------------------------------------------------------------------------

void waves(uint32_t mistake)
{
    // Known numbers: long waves on deep water, the slowest ripple there is, and shallow water.
    const auto speed = [](double length, double depth) { return wave_speed(2 * glm::pi<double>() / length, depth) * length / (2 * glm::pi<double>()); };
    expect(std::abs(speed(1.0, 100) - 1.249) < 0.003, "a wave of 1 m runs at 1.25 m/s");
    expect(std::abs(speed(0.0171, 100) - 0.231) < 0.002 && speed(0.012, 1) > speed(0.0171, 1) && speed(0.025, 1) > speed(0.0171, 1), "none is slower than one of 1.7 cm, 0.23 m/s");
    expect(std::abs(speed(10.0, 0.05) - std::sqrt(9.81 * 0.05)) < 0.002, "in shallow water all are as fast as the root of 9.81 times the depth");

    const WaterData now = water_at(kPool, filling(), 7.25, true);
    std::vector<Question> questions;
    for (int i = 0; i < 4000; ++i) {
        const glm::vec2 at = {-0.45f + 2.3f * std::fmod(i * 0.618034f, 1.0f), 0.83f + 1.24f * std::fmod(i * 0.754878f, 1.0f)};
        if (glm::distance(at, glm::vec2(kPool.fall)) > 0.16f) questions.push_back({glm::vec4(at, 0, 0), {0, 1, 0, 0}});     // there it boils, in the shader alone
    }
    const std::vector<Answer> answers = ask(ask_water, now, questions, mistake);
    double apart = 0, steepest = 0, by_height = 0, most = 0;
    for (size_t i = 0; i < questions.size(); ++i) {
        const glm::vec2 at(questions[i].at);
        const WaterPoint p = water_point(now, at);
        apart = std::max(apart, double(glm::length(glm::vec2(answers[i].first) - p.slope)));
        steepest = std::max(steepest, double(glm::length(p.slope)));
        most = std::max(most, std::abs(double(p.height)));
        // The slope is that of the heights, but for how the rings get lower on their way, which it leaves out.
        const float d = 2e-4f;
        const glm::vec2 slope = {(water_point(now, at + glm::vec2(d, 0)).height - water_point(now, at - glm::vec2(d, 0)).height) / (2 * d),
                                 (water_point(now, at + glm::vec2(0, d)).height - water_point(now, at - glm::vec2(0, d)).height) / (2 * d)};
        by_height += glm::dot(slope - p.slope, slope - p.slope);
    }
    by_height = std::sqrt(by_height / static_cast<double>(questions.size()));
    std::printf("steepest %.3f, highest %.1f mm; the shader and the program differ by %.6f, slope and heights by %.4f\n", steepest, most * 1000, apart, by_height);
    expect(apart < 2e-4, "the shader and the program see the same waves");
    expect(by_height < 0.006, "the slopes belong to the heights");
    expect(steepest > 0.03 && steepest < 0.3 && most < 0.01, "ripples, no storm");
    // The same moment, the same water; another moment, another.
    const WaterData again = water_at(kPool, filling(), 7.25, true), later = water_at(kPool, filling(), 7.30, true);
    expect(std::equal(&now.rect.x, &now.rect.x + sizeof(now) / 4, &again.rect.x) && glm::length(water_point(later, {1, 1}).slope - water_point(now, {1, 1}).slope) > 1e-3f, "the clock alone decides");
}

// ---- The sun on the ground ----------------------------------------------------------------

struct Random {
    uint64_t state = 0x9E3779B97F4A7C15ull;
    double next()
    {
        state ^= state << 13, state ^= state >> 7, state ^= state << 17;
        return double(state >> 11) * 0x1p-53;
    }
};

// The net of triangles as the graphics card draws it, here with many points in each. Against it single rays, bent
// by the heights of the water alone, in double precision.
void pattern(uint32_t mistake)
{
    const WaterData water = water_at({.rect = kPool.rect, .level = kPool.level, .bottom = kPool.bottom, .fall = {}, .swell = 0.06f}, filling(), 3.0, true);
    const glm::dvec3 sun = glm::normalize(glm::dvec3(0.5, 0.8, 0.25));
    const glm::dvec2 first(kPool.rect.x, kPool.rect.y), size = glm::dvec2(kPool.rect.z, kPool.rect.w) - first;
    constexpr int kWide = 46, kHigh = 25, kCellsX = 200, kCellsZ = 110;
    std::vector<glm::dvec3> net(kWide * kHigh), rays(kWide * kHigh);       // light, and that times how far aside it has come in
    const auto add = [&](std::vector<glm::dvec3>& to, glm::dvec2 at, glm::dvec2 from, double light) {
        const glm::dvec2 place = (at - first) / size * glm::dvec2(kWide, kHigh);
        if (place.x >= 0 && place.y >= 0 && place.x < kWide && place.y < kHigh) to[int(place.y) * kWide + int(place.x)] += light * glm::dvec3(1, from - at);
    };

    const glm::dvec2 step = 1.1 * size / glm::dvec2(kCellsX, kCellsZ), from = first - 0.05 * size;
    std::vector<Question> corners;
    for (int z = 0; z <= kCellsZ; ++z) {
        for (int x = 0; x <= kCellsX; ++x) corners.push_back({glm::vec4(glm::vec2(from + glm::dvec2(x, z) * step), 0, 0), glm::vec4(glm::vec3(sun), 0)});
    }
    const std::vector<Answer> landed = ask(ask_water, water, corners, mistake);
    const double texel = size.x * size.y / (kWide * kHigh), cell = step.x * step.y;
    for (int z = 0; z < kCellsZ; ++z) {
        for (int x = 0; x < kCellsX; ++x) {
            const auto at = [&](int i, int k) { return glm::dvec2(landed[static_cast<size_t>((z + k) * (kCellsX + 1) + x + i)].first.z, landed[static_cast<size_t>((z + k) * (kCellsX + 1) + x + i)].first.w); };
            const glm::dvec2 a = at(0, 0), b = at(1, 0), c = at(1, 1), d = at(0, 1);
            constexpr int kFine = 6;
            for (int i = 0; i < kFine; ++i) {
                for (int k = 0; k < kFine; ++k) {
                    const double u = (i + 0.5) / kFine, v = (k + 0.5) / kFine;
                    const glm::dvec2 place = u >= v ? a + (b - a) * u + (c - b) * v : a + (d - a) * v + (c - d) * u;
                    add(net, place, from + glm::dvec2(x + u, z + v) * step, cell / (kFine * kFine) / texel);
                }
            }
        }
    }
    Random random;
    constexpr int kRays = 1'500'000;
    const double depth = water.level.x - water.level.y;
    const auto refracted = [&](glm::dvec3 n) {       // by angles
        const double c = glm::dot(n, sun), out = std::acos(c), in = std::asin(std::sin(out) / 1.333);
        const glm::dvec3 along = glm::normalize(n * c - sun);
        return along * std::sin(in) - n * std::cos(in);
    };
    const glm::dvec3 still = refracted({0, 1, 0});
    for (int i = 0; i < kRays; ++i) {
        const glm::dvec2 at = from + 1.1 * size * glm::dvec2(random.next(), random.next());
        const WaterPoint p = water_point(water, glm::vec2(at));
        const glm::dvec3 way = refracted(glm::normalize(glm::dvec3(-p.slope.x, 1, -p.slope.y)));
        const glm::dvec2 lands = at + depth * (glm::dvec2(way.x, way.z) / -way.y - glm::dvec2(still.x, still.z) / -still.y);
        add(rays, lands, at, 1.21 * size.x * size.y / kRays / texel);
    }
    double mean = 0, off = 0, varies = 0, most = 0, aside = 0, carried = 0;
    for (size_t i = 0; i < net.size(); ++i) {
        const double count = static_cast<double>(net.size());
        mean += net[i].x / count;
        off += (net[i].x - rays[i].x) * (net[i].x - rays[i].x) / count;
        varies += (rays[i].x - 1) * (rays[i].x - 1) / count;
        most = std::max(most, rays[i].x);
        const glm::dvec2 by_net = glm::dvec2(net[i].y, net[i].z) / net[i].x, by_rays = glm::dvec2(rays[i].y, rays[i].z) / rays[i].x;
        aside += glm::dot(by_net - by_rays, by_net - by_rays) / count;
        carried += glm::dot(by_rays, by_rays) / count;
    }
    std::printf("light on the ground: mean %.4f, varies by %.3f, at most %.2f; the net differs from single rays by %.4f\n", mean, std::sqrt(varies), most, std::sqrt(off));
    expect(std::sqrt(varies) > 0.25 && most > 1.8, "the waves gather the light");
    expect(std::abs(mean - 1) < 0.02, "no light is lost and none is invented");
    expect(std::sqrt(off) < 0.06, "the net brings the light where single rays bring it");       // the rays' own noise is 0.028

    std::printf("it has come in %.1f mm aside; the net is off by %.2f mm\n", 1000 * std::sqrt(carried), 1000 * std::sqrt(aside));
    expect(std::sqrt(carried) > 0.004 && aside < 0.02 * carried, "and knows through where it has come");
    const std::vector<Answer> bent = ask(ask_shadow, water, {{{0.7f, 1.45f, 0.03f, -0.02f}, glm::vec4(glm::vec3(sun), 0)}}, mistake);
    expect(glm::length(glm::vec2(bent[0].first) - glm::vec2(0.03f, -0.02f)) < 1e-4f && std::abs(bent[0].first.z - 2) < 1e-4f, "from there one looks for what stands in the sun");

    // Still water: the sun on the ground is that of the reference's formulas.
    const std::vector<Answer> ground = ask(ask_water, water, {{{0.7f, 1.45f, 0, 0}, glm::vec4(glm::vec3(sun), 0)}}, mistake);
    const ref::FaceShares face = ref::face_shares(sun.y, 1, 1.333);
    const glm::dvec3 share = (1 - face.mirrors) * sun.y / face.cosine_on * glm::pow(glm::dvec3(0.988, 0.9975, 0.9978), glm::dvec3(100 * depth / face.cosine_on));
    const double wrong = glm::length(glm::dvec3(ground[0].second) / share - 1.0), way = std::abs(ground[0].second.w - face.cosine_on);
    std::printf("sun below still water: off by %.5f, its direction by %.5f\n", wrong, way);
    expect(wrong < 1e-3, "what still water lets through of the sun");
    expect(way < 1e-3, "and from where it comes there");
}

// ---- What floats, and the file --------------------------------------------------------------

void floating(uint32_t mistake)
{
    double off = 0, leans = 0;
    for (int i = 0; i < 100; ++i) {
        const double clock = 0.37 * i;
        const WaterData now = water_at(kPool, filling(), clock + (mistake == kBreakSinks ? 0.35 : 0.0), true), truth = water_at(kPool, filling(), clock, true);
        const glm::vec3 at = {0.2f, 0.0865f, 1.5f};
        const glm::mat4 world = afloat(now, glm::translate(glm::mat4(1), at));
        const WaterPoint p = water_point(truth, {at.x, at.z}, 0.03f);
        off = std::max(off, std::abs(double(world[3].y - at.y - p.height)));
        const glm::vec3 up(world[1]);
        leans = std::max(leans, double(glm::length(glm::vec2(up.x, up.z) + p.slope * up.y)));
    }
    std::printf("a petal is off the water by %.2f mm at most, and leans wrongly by %.4f\n", off * 1000, leans);
    expect(off < 1e-5 && leans < 1e-4, "a petal rises, sinks and leans with the water");
    const WaterData now = water_at(kPool, filling(), 1, true);
    const glm::mat4 kerb = glm::translate(glm::mat4(1), {2.0f, 0.087f, 1.0f}), high = glm::translate(glm::mat4(1), {1.0f, 0.2f, 1.0f});
    expect(afloat(now, kerb) == kerb && afloat(now, high) == high, "what lies beside the pool or is still in the air is left alone");

    // Foam: close in the middle, torn further out, gone at twice its size. Nothing about it is finer than a pixel, or jumps from
    // one frame to the next: that would be salt.
    std::vector<Question> places;
    constexpr int kFoamSide = 80;
    for (int i = 0; i < kFoamSide * kFoamSide; ++i) {
        const glm::vec2 off = (glm::vec2(i % kFoamSide, i / kFoamSide) + 0.5f) / float(kFoamSide) * 2.0f - 1.0f;
        places.push_back({glm::vec4(kPool.fall + off * 2.2f * kPool.foam, 0, 0), {}});
    }
    float jumps = 0, steep = 0;
    double middle = 0, ring = 0, outside = 0, middles = 0, rings = 0;
    for (int frame = 0; frame < 150; ++frame) {
        const std::vector<Answer> now_foam = ask(ask_foam, water_at(kPool, filling(), 20 + frame / 60.0, true), places, mistake);
        const std::vector<Answer> next_foam = ask(ask_foam, water_at(kPool, filling(), 20 + (frame + 1) / 60.0, true), places, mistake);
        for (size_t i = 0; i < places.size(); ++i) {
            const glm::vec4 f = now_foam[i].first;
            const float out = glm::length(glm::vec2(places[i].at) - kPool.fall) / kPool.foam;
            jumps = std::max(jumps, std::abs(next_foam[i].first.x - f.x));
            steep = std::max({steep, std::abs(f.y - f.x), std::abs(f.z - f.x)});
            if (out < 0.4f) middle += f.x, ++middles;
            else if (out > 1.0f && out < 1.4f) ring += f.x, ++rings;
            else if (out > 2.0f) outside += f.x;
        }
    }
    std::printf("foam: %.2f of the middle, %.2f further out; it changes by at most %.2f in a frame and %.2f in a millimetre\n", middle / middles, ring / rings, jumps, steep);
    expect(middle / middles > 0.6 && middle / middles < 0.95 && ring / rings > 0.05 && ring / rings < 0.45 && outside == 0, "foam is close in the middle and torn further out");
    expect(jumps < 0.2f && steep < 0.45f, "foam is soft, and nothing in it jumps");

    // Whose pixels are whose: the pool's by its material, if nothing else is made of it.
    const glm::vec4 r = kPool.rect;
    const ModelDraw surface = {.material = 7, .clear = true, .min = {r.x, kPool.bottom, r.y}, .max = {r.z, kPool.level, r.w}};
    ModelDraw bottle = {.material = 9, .clear = true, .min = {r.x, kPool.level, r.y}, .max = {r.x + 0.1f, kPool.level + 0.3f, r.y + 0.1f}}, stream = bottle;
    stream.material = 7;
    std::vector<ModelDraw> apart = {{.material = 7}, bottle, surface}, shared = {stream, surface}, dry = {bottle};
    expect(mark_pool(kPool, apart) == 8 && apart[2].pool && !apart[2].clear && apart[1].clear && !apart[1].pool && !apart[0].pool, "the pool is known by its material");
    expect(mark_pool(kPool, shared) == 0 && shared[1].clear && !shared[1].pool && shared[0].clear, "but not if a stream is made of the same");
    expect(mark_pool(kPool, dry) == 0 && dry[0].clear, "nor if there is no water in it");

    Pool pool;
    uint32_t line = 0;
    expect(parse_pool("# a pool\npool 0 0 2 1  0.1 -0.4\nfall 1 0.5 1.2 0.05 0.5 # stream\nswell 0.01\n", pool, line) && pool.level == 0.1f && pool.strength == 1.2f && pool.swell == 0.01f, "a file is read");
    bool refused = true;
    uint32_t wrong_line = 0;
    for (const char* text : {"", "swell 0.01", "pool 0 0 2 1 0.1", "pool 2 0 0 1 0.1 -0.4", "pool 0 0 2 1 -0.4 0.1", "pool 0 0 2 1 0.1 nan", "pool 0 0 2 1 0.1 -0.4\nfall 5 5 1 0.05 0.5", "pool 0 0 2 1 0.1 -0.4\npool 0 0 2 1 0.1 -0.4",
                             "pool 0 0 2 1 0.1 -0.4\nfall 1 0.5 -1 0.05 0.5", "pool 0 0 2 1 0.1 -0.4\nswell 1e30", "pond 1 2 3"}) {
        refused = refused && !parse_pool(text, pool, wrong_line);
    }
    expect(refused && pool.level == 0.1f, "damaged ones are refused, and leave the pool as it was");

    // With a wind it is a lake: level for the G-buffer and for light, and as large as a lake is.
    Pool lake;
    expect(parse_pool("pool -3500 -3400 3500 -300 -44 -84\nwind 4 330 400\nbody 0.004 0.02 0.017\ndepths -3500 -3400 7000 3100\n", lake, line) && lake.wind.speed == 4 && lake.wind.from == 330 && lake.wind.fetch == 400 && lake.body.y == 0.02f && lake.depths.z == 7000,
           "a lake is read");
    const WaterData still = water_at(pool, filling(), 3, true), windy = water_at(lake, filling(), 3, true);
    expect(still.lake.x == 0 && still.slopes == 0 && windy.lake.x == 1 && std::abs(glm::length(glm::vec2(windy.wind)) - 1) < 1e-5f && windy.wind.y > 0.8f, "only there it is one, and the wind blows away from where it comes from");
    refused = true;
    for (const char* text : {"wind 0 330 400", "wind 4 330", "wind 4 330 1", "wind 99 330 400", "body 0.1 0.1 2", "body -1 0 0", "depths 0 0 0 10", "depths 0 0 10"}) refused = refused && !parse_pool((std::string("pool 0 0 200 100 0 -4\n") + text).c_str(), pool, wrong_line);
    expect(refused && pool.wind.speed == 0, "and what makes no sense is refused");
}

}   // namespace

int main(int argc, char** argv)
{
    const uint32_t mistake = argc > 1 ? static_cast<uint32_t>(std::atoi(argv[1])) : 0;
    faces(mistake);
    waves(mistake);
    pattern(mistake);
    floating(mistake);
    std::printf("%d wrong\n", g_problems);
    return g_problems ? 1 : 0;
}
