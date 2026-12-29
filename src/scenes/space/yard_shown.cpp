#include "scenes/space/yard_shown.h"

#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using glm::dvec3;
using glm::vec3;

namespace {

// The way of all tugs: corners of a closed curve, and how fast one flies there, m/s.
struct Corner {
    vec3 at;
    float speed;
};
constexpr std::array<Corner, 25> kWay = {{{{-492, 0, 284}, 13}, {{-488, 6, 430}, 45}, {{-430, 14, 610}, 60}, {{-250, 8, 770}, 60}, {{-70, -2, 760}, 45}, {{-20, -5, 610}, 34}, {{-20, -5, 400}, 32},
                                          {{-20, -5, 180}, 30}, {{-20, -5, -40}, 16}, {{-21, -4, -80}, 10}, {{-14.8f, -3, -94.8f}, 8}, {{0, -1, -101}, 8}, {{14.8f, 1, -94.8f}, 8}, {{21, 2, -80}, 10},
                                          {{20, 5, -40}, 16}, {{20, 5, 180}, 36}, {{20, 5, 400}, 42}, {{26, 8, 610}, 50}, {{-20, 60, 850}, 60}, {{-330, 80, 880}, 65}, {{-540, 40, 600}, 55},
                                          {{-560, 5, 284}, 16}, {{-550, 3, 260}, 12}, {{-526, 1, 250}, 12}, {{-502, 0, 260}, 12}}};
constexpr float kGivenAway = 10.9f;             // behind the door, where it turns

// A curve through all of them, the same at its end as at its beginning.
vec3 way_at(float where)
{
    const int n = static_cast<int>(kWay.size()), i = static_cast<int>(std::floor(where));
    const float t = where - std::floor(where);
    const auto p = [&](int k) { return kWay[static_cast<size_t>(((i + k) % n + n) % n)].at; };
    // Corners stand unevenly far apart: so the curve counts in the roots of their distances, or it would swing out before the close ones.
    const float a = std::sqrt(glm::distance(p(-1), p(0))), b = std::sqrt(glm::distance(p(0), p(1))), c = std::sqrt(glm::distance(p(1), p(2)));
    const vec3 m0 = b * ((p(0) - p(-1)) / a - (p(1) - p(-1)) / (a + b) + (p(1) - p(0)) / b), m1 = b * ((p(1) - p(0)) / b - (p(2) - p(0)) / (b + c) + (p(2) - p(1)) / c);
    const float t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * p(0) + (t3 - 2 * t2 + t) * m0 + (3 * t2 - 2 * t3) * p(1) + (t3 - t2) * m1;
}

// At which place of the curve one is after which share of the time.
const std::vector<float>& way_times()
{
    static const std::vector<float> all = [] {
        constexpr int kFine = 64;
        std::vector<float> t = {0};
        for (int k = 0; k < static_cast<int>(kWay.size()) * kFine; ++k) {
            const float where = static_cast<float>(k) / kFine, share = glm::smoothstep(0.0f, 1.0f, where - std::floor(where));
            const size_t i = static_cast<size_t>(k / kFine);
            t.push_back(t.back() + glm::distance(way_at(where), way_at(where + 1.0f / kFine)) / glm::mix(kWay[i].speed, kWay[(i + 1) % kWay.size()].speed, share));
        }
        for (float& x : t) x /= t.back();
        t.back() = 1;
        return t;
    }();
    return all;
}
float where_after(float part)
{
    const std::vector<float>& t = way_times();
    part -= std::floor(part);
    const auto next = std::clamp<size_t>(static_cast<size_t>(std::ranges::upper_bound(t, part) - t.begin()), 1, t.size() - 1);
    return (static_cast<float>(next - 1) + (part - t[next - 1]) / std::max(t[next] - t[next - 1], 1e-9f)) / 64;
}

}   // namespace

Tug tug_at(float part)
{
    const float where = where_after(part);
    const vec3 at = way_at(where), ahead = glm::normalize(way_at(where + 0.02f) - way_at(where - 0.02f));
    const vec3 right = glm::normalize(glm::cross(ahead, vec3(0, 1, 0))), up = glm::cross(right, ahead);
    const float speed = glm::mix(kWay[static_cast<size_t>(where) % kWay.size()].speed, kWay[(static_cast<size_t>(where) + 1) % kWay.size()].speed, where - std::floor(where));
    return {.at = glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(at, 1)),
            .carries = glm::smoothstep(0.02f, 0.30f, where) * (1 - glm::smoothstep(kGivenAway - 0.5f, kGivenAway, where)), .work = std::clamp(speed / 60, 0.1f, 1.0f)};
}

// book-begin: yard
void FightShown::yard_lives(Stage& stage, const FightView& v, const glm::mat4& yard, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto fract = [](double x) { return static_cast<float>(x - std::floor(x)); };
    const auto place = [&](const vec3& p) { return vec3(yard * glm::vec4(p, 1)); };
    const auto shines = [&](const vec3& at, const vec3& light, float size) { effect_show(fx, {.look = Look::Dot, .place = at, .light = light, .size = size}); };
    const auto some = [](uint64_t which) { return static_cast<float>(chance_share(which)); };       // 0 to 1, always the same one

    // Many small floodlights hang in the arches; a few large ones stand for all of them. Inside the hull it is lit for those who work there, and light falls out of the door.
    for (int i = 0; i < 3; ++i) {
        const float z = 330.0f * static_cast<float>(i - 1);
        wanted.push_back({.place = place({40, 196, z}), .radius = 5, .light = vec3(1, 0.94f, 0.84f) * 17000.0f});
        wanted.push_back({.place = place({40, -196, z}), .radius = 5, .light = vec3(1, 0.94f, 0.84f) * 12000.0f});
        wanted.push_back({.place = place({0, 40, 100 + 150.0f * static_cast<float>(i)}), .radius = 2, .light = vec3(1, 0.90f, 0.74f) * 2400.0f});
    }
    wanted.push_back({.place = place({0, 0, -22}), .radius = 5, .light = vec3(1, 0.74f, 0.42f) * 4500.0f});
    wanted.push_back({.place = place({-440, -20, -430}), .radius = 6, .light = vec3(1, 0.32f, 0.08f) * (0.85f + 0.15f * static_cast<float>(std::sin(now * 2.3))) * 5000.0f});

    // Each robot welds for a few seconds, then moves on by a hand's breadth, then welds again. An arc is never still.
    for (size_t i = 0; i < kYardHands.size(); ++i) {
        const double turn = now / 4.3 + 0.37 * static_cast<double>(i);
        const uint64_t which = static_cast<uint64_t>(turn) * 131 + i * 7919 + 1;
        if (some(which) < 0.30f || fract(turn) > 0.35f + 0.6f * some(which + 50021)) continue;
        const float bright = 0.35f + 0.65f * some(static_cast<uint64_t>(now * 47) * 131 + i);
        const vec3 at = place(kYardHands[i]);
        shines(at, bright * vec3(20, 28, 42), 3.2f);
        wanted.push_back({.place = at, .radius = 0.5f, .light = bright * vec3(0.55f, 0.75f, 1.2f) * 2200.0f});
        if (chance_share(chance_) < 14 * static_cast<double>(v.dt) && glm::distance(at, vec3(v.eye - v.origin)) < 1200) sparks(stage, dvec3(at) + v.origin, dvec3(0), {16, 10, 4}, 4, 16, v);
    }

    const float blink = std::exp(-5 * fract(now / 1.6));
    shines(place(kYardBlinks[2]), blink * vec3(14, 1.4f, 0.7f), 4);
    for (int i = 0; i < 7; ++i)                                                             // one after the other: this way into the dock
        for (int k = 0; k < 2; ++k) {
            const float runs = std::exp(-6 * fract(now * 0.7 + i / 7.0));
            shines(place(kYardBlinks[static_cast<size_t>(k)] + vec3(4, 0, 160 * i)), (0.5f + 13 * runs) * vec3(1, 0.10f, 0.05f), 3.5f + 2 * runs);
        }

    const auto put = [&](std::vector<Handle>& all, size_t which, uint32_t run, const char* mesh, const glm::mat4& at) {
        if (which == all.size()) all.push_back(stage.spawn(run, stage.mesh(mesh), at, true));
        else stage.move(run, all[which], at);
    };
    for (int i = 0; i < kTugs; ++i) {
        const Tug tug = tug_at(fract(now / static_cast<double>(kTugRound) + static_cast<double>(i) / kTugs));
        const glm::mat4 at = yard * tug.at;
        const auto on_it = [&](const vec3& p) { return vec3(at * glm::vec4(p, 1)); };
        put(boats_, static_cast<size_t>(i), kTugsRun, "tug", at);
        put(panels_, static_cast<size_t>(i), kPanelsRun, "panel", at * glm::translate(glm::mat4(1), vec3(0, 0, -9)) * glm::scale(glm::mat4(1), vec3(std::max(tug.carries, 0.01f))));
        for (const float x : {-3.9f, 3.9f}) effect_show(fx, {.look = Look::Flame, .place = on_it({x, 0, 10}), .other = on_it({x, 0, 12 + 12 * tug.work}), .light = (0.8f + 2 * tug.work) * vec3(0.5f, 0.8f, 1.5f), .size = 1.2f});
        if (fract(now / 1.1 + 0.31 * i) < 0.09f) shines(on_it({0, 5, 0}), vec3(18, 9, 1.5f), 2.4f);
        for (const float x : {-2.2f, 2.2f}) shines(on_it({x, 2.4f, -3.6f}), vec3(5, 4.8f, 4.2f), 0.8f);
    }
}
// book-end: yard
