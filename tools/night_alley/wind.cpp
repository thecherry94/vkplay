// What moves in the lane, in night_alley_moving.gltf: a breath of wind that
// comes again every 24 seconds, and a cat that does as it pleases.
//
// Nothing that glows moves. The renderer aims at lamps that stand still; one
// that moves is found by chance only, and its light would be noise.
#include "alley.h"

#include <cmath>

namespace alley {

using glm::mat4, glm::quat, glm::vec3;

namespace {

constexpr int kKeys = 96;                   // of a movement in the wind: every quarter of a second
constexpr float kLasts = 24;                // seconds until everything is as it was
constexpr float kOnce = 2 * kPi / kLasts;   // one swing in that time; all others are multiples, so nothing jumps

struct Movement {
    std::string name;
    std::vector<float> times;
    std::vector<Turning> things;
};
std::vector<Movement> movements;   // the first is the wind
Rng chance(77);                    // its own, so that a still lane does not depend on it

// How strong the wind is, -1 .. 1.
float wind(float time) { return 0.50f * std::sin(kOnce * time) + 0.30f * std::sin(2 * kOnce * time + 1.9f) + 0.20f * std::sin(3 * kOnce * time + 4.1f); }

}   // namespace

// book-begin: sways
void sways(const std::string& name, int mesh, const mat4& place, const Sway& s)
{
    if (movements.empty()) {
        movements.push_back({"wind", {}, {}});
        for (int i = 0; i <= kKeys; ++i) movements[0].times.push_back(kLasts * static_cast<float>(i) / kKeys);
    }
    // Two axes: one carries the lower end where the wind blows, the other across.
    const vec3 down(0, -1, 0), forward = glm::cross(down, glm::normalize(s.blown)), aside = glm::cross(down, forward);
    const float lag = place[3].z / 1.5f;   // the wind walks down the lane
    static float swings, start, start_aside;
    if (!s.together) swings = static_cast<float>(s.swings) + std::floor(chance.in(0, 2.99f)), start = chance.in(0, 2 * kPi), start_aside = chance.in(0, 2 * kPi);
    const auto turn_at = [&](float time) {
        const float now = wind(time + lag), restless = 0.65f + 0.35f * now, swing = std::sin(swings * kOnce * time + start);
        const float a = s.one_way ? s.lean * (0.5f + 0.5f * now) + s.swing * restless * (0.5f + 0.5f * swing) : s.lean * now + s.swing * restless * swing;
        const float b = s.aside * restless * std::sin((swings + 1) * kOnce * time + start_aside);
        return glm::angleAxis(glm::radians(a), forward) * glm::angleAxis(glm::radians(b), aside);
    };
    const quat rest = glm::normalize(glm::quat_cast(glm::mat3(place)));
    Turning t{file.node_that_moves(name, mesh, place), {}, {}};
    for (const float time : movements[0].times) {
        constexpr float step = 0.02f;
        t.values.push_back(turn_at(time) * rest);
        t.slopes.push_back((turn_at(time + step) * rest - turn_at(time - step) * rest) / (2 * step));
    }
    movements[0].things.push_back(t);
}
// book-end: sways

// A cubic spline with no slope at its keys: it leaves each stop gently, arrives gently, and rests between two equal ones.
void turns(const std::string& name, int mesh, const mat4& place, vec3 axis, const std::vector<Stop>& stops)
{
    const quat rest = glm::normalize(glm::quat_cast(glm::mat3(place)));
    Movement m{name, {}, {{file.node_that_moves(name, mesh, place), {}, {}}}};
    for (const Stop& s : stops) {
        m.times.push_back(s.time);
        m.things[0].values.push_back(rest * glm::angleAxis(glm::radians(s.degrees), glm::normalize(axis)));
        m.things[0].slopes.push_back(quat(0, 0, 0, 0));
    }
    if (movements.empty()) movements.push_back({"wind", {}, {}});
    movements.push_back(m);
}

void write_movements()   // when all meshes are made
{
    for (const Movement& m : movements) {
        if (!m.things.empty()) file.animation(m.name, m.times, m.things);
    }
}

}   // namespace alley
