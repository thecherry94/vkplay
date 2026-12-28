// The fast lanes as one sees them: rings at both ends, others who come and go, and from inside rings that fly past, companions, and whoever comes the other way. All of it follows from the clock.
#include "scenes/space/fight_shown.h"

#include "game/sim/lane.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr std::array<double, 7> kRingsAt = {0, 240, 540, 920, 1400, 2050, 2900};      // metres from the end of a track
constexpr vec3 kOut = {0.5f, 1.3f, 3.4f}, kIn = {3.2f, 1.7f, 0.5f};                     // blue leads away, amber arrives

glm::mat4 along(const vec3& at, const vec3& ahead)      // looks along its own -Z
{
    const vec3 right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(at, 1));
}
float fract(double x) { return static_cast<float>(x - std::floor(x)); }

}   // namespace

// book-begin: lanes-shown
void FightShown::lanes_show(Stage& stage, const FightView& v, const vec3& ours, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    size_t rings = 0, boats = 0, haulers = 0;
    const auto put = [&](std::vector<Handle>& all, size_t which, uint32_t run, const char* mesh, const glm::mat4& at) {
        if (which == all.size()) all.push_back(stage.spawn(run, stage.mesh(mesh), at, true));
        else stage.move(run, all[which], at);
    };
    const auto ring = [&](const glm::mat4& at, const vec3& light, float bright) {
        put(rings_, rings++, kRingsRun, "lane_ring", at);
        for (int k = 0; k < 9; ++k) {
            const float a = 6.2831853f * (static_cast<float>(k) + 0.5f) / 9;
            effect_show(fx, {.look = Look::Dot, .place = vec3(at * glm::vec4(77 * std::cos(a), 77 * std::sin(a), 0, 1)), .light = bright * light, .size = 5});
        }
    };
    const auto ship = [&](bool large, const glm::mat4& at, float work) {
        if (large) put(lane_haulers_, haulers++, kLaneHaulersRun, "hauler", at);
        else put(lane_boats_, boats++, kLaneBoatsRun, "boat", at);
        const float wide = large ? 4.2f : 4.3f, back = large ? 21.0f : 4.4f;
        for (const float x : {-wide, wide}) {
            const vec3 from = vec3(at * glm::vec4(x, large ? 0.0f : -0.3f, back, 1)), to = vec3(at * glm::vec4(x, large ? 0.0f : -0.3f, back + 5 + 22 * work, 1));
            effect_show(fx, {.look = Look::Flame, .place = from, .other = to, .light = (0.8f + 2.2f * work) * (large ? vec3(1.7f, 0.95f, 0.45f) : vec3(0.5f, 0.8f, 1.5f)), .size = large ? 1.5f : 0.7f});
        }
    };

    if (v.ride && v.ride->track) {
        const Track& t = *v.ride->track;
        const vec3 ahead = vec3(t.ahead), right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
        const vec3 middle = ours - right * static_cast<float>(v.ride->aside.x) - up * static_cast<float>(v.ride->aside.y);
        const auto since = static_cast<float>(v.ride->since), left = static_cast<float>(kLaneTakes) - since;
        const float full = std::clamp(std::min(since - 1.2f, left - 1.2f) / 1.5f, 0.0f, 1.0f);      // near its ends one sees the rings that are really there
        for (int i = 0; i < 4; ++i) {
            const float part = fract(now * 0.95 + i / 4.0), z = 2100 * (1 - part) - 260;
            if (full <= 0) break;
            ring(along(middle + z * ahead, ahead), t.back ? kIn : kOut, 1.6f * full);
            wanted.push_back({.place = middle + z * ahead + 60.0f * up, .radius = 4, .light = full * std::exp(-z * z / 14000) * vec3(0.45f, 0.75f, 1.3f) * 9000.0f});
        }
        // Whoever goes the same way at the same time flies in front, two or three of them.
        uint64_t chance = v.ride->which;
        const int others = 2 + static_cast<int>(chance_next(chance) % 2);
        for (int i = 0; i < others; ++i) {
            const auto k = static_cast<float>(i);
            const float side = i % 2 ? 1.0f : -1.0f, away = 130 + 120 * k + 40 * static_cast<float>(chance_share(chance));
            const vec3 sways = 5 * std::sin(0.7f * static_cast<float>(now) + 2 * k) * right + 4 * std::sin(0.9f * static_cast<float>(now) + k) * up;
            const float comes = std::clamp(since / 2.5f, 0.0f, 1.0f);
            ship(chance_share(chance) < 0.6, along(middle + (away + 500 * (1 - comes) * (1 - comes)) * ahead + side * 34 * right + (12 - 17 * k) * up + sways, ahead), 1.0f);
        }
        // Those who come the other way are lines of light.
        const vec3 other = middle - (static_cast<float>(kTracksApart)) * right;
        for (int i = 0; i < 5 && full > 0; ++i) {
            const double turn = now * 1.1 + i * 0.2 + 0.07 * std::sin(i * 5.0);
            uint64_t own = static_cast<uint64_t>(turn) * 31 + static_cast<uint64_t>(i) * 977 + 3;
            if (chance_share(own) < 0.45) continue;
            const float z = 3600 * (1 - fract(turn)) - 900;
            const vec3 at = other + z * ahead + 40.0f * vec3(chance_ball(own));
            effect_show(fx, {.look = Look::Beam, .place = at, .other = at + 380.0f * ahead, .light = full * vec3(3.4f, 1.9f, 0.7f), .size = 2.6f});
            effect_show(fx, {.look = Look::Dot, .place = at, .light = full * vec3(14, 10, 6), .size = 9});
        }
        return lanes_drop(stage, rings, boats, haulers);
    }

    for (size_t i = 0; v.system && i < v.system->lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(*v.system, i, back);
            for (const bool first : {true, false}) {
                const dvec3 end = first ? t.begin : t.end;
                if (glm::distance(end, v.eye) > 60000) continue;
                const vec3 at = vec3(end - v.origin), ahead = vec3(t.ahead), into = first ? ahead : -ahead;       // into the lane, away from the place
                for (size_t k = 0; k < kRingsAt.size(); ++k) {
                    // A light runs along them in the way one flies.
                    const float runs = std::exp(-3.5f * fract(now * 0.8 - (first ? 1 : -1) * static_cast<double>(k) / 7));
                    ring(along(at + static_cast<float>(kRingsAt[k]) * into, ahead), first ? kOut : kIn, 0.45f + 3.0f * runs);
                }
                wanted.push_back({.place = at - 30.0f * into, .radius = 5, .light = (first ? vec3(0.4f, 0.75f, 1.4f) : vec3(1.3f, 0.75f, 0.3f)) * 5000.0f});
                // Traders: slowly up to the first ring, and gone; or out of nowhere, and slower and slower.
                for (int k = 0; k < 3; ++k) {
                    const double turn = now / 33 + k / 3.0 + (first ? 0 : 0.17) + (back ? 0.4 : 0);
                    uint64_t own = static_cast<uint64_t>(turn) * 53 + static_cast<uint64_t>(k) * 7 + (first ? 1 : 2) + (back ? 100 : 0);
                    const float part = fract(turn), x = first ? part : 1 - part, gone = std::max(x - 0.72f, 0.0f) / 0.28f;
                    const float z = x < 0.72f ? -1500 + 1500 * x / 0.72f : 40 * gone + 60000 * gone * gone * gone * gone;
                    if (z > 45000) continue;
                    const vec3 aside = 30.0f * vec3(chance_ball(own)), way = z < 0 ? aside + 0.0002f * z * z * vec3(0, first ? 0.55f : -0.55f, 0) : aside;
                    const vec3 where = at + z * into + way;
                    ship(chance_share(own) < 0.5, along(where, ahead), first ? 0.45f + gone : 0.4f);
                    if (z > 400) effect_show(fx, {.look = Look::Beam, .place = where, .other = where - std::min(z, 6000.0f) * 0.3f * into, .light = (first ? kOut : kIn), .size = 2.2f});
                }
            }
        }
    lanes_drop(stage, rings, boats, haulers);
}
// book-end: lanes-shown

// Whatever is there and has not been asked for in this picture goes.
void FightShown::lanes_drop(Stage& stage, size_t rings, size_t boats, size_t haulers)
{
    const auto drop = [&](std::vector<Handle>& all, uint32_t run, size_t keep) {
        for (; all.size() > keep; all.pop_back()) stage.remove(run, all.back(), true);
    };
    drop(rings_, kRingsRun, rings), drop(lane_boats_, kLaneBoatsRun, boats), drop(lane_haulers_, kLaneHaulersRun, haulers);
}
