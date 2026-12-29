#include "scenes/space/nest_shown.h"

#include "game/nest.h"
#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using glm::vec3;

// book-begin: nest-shown
void FightShown::nest_lives(Stage& stage, const FightView& v, const glm::mat4& nest, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto place = [&](const vec3& p) { return vec3(nest * glm::vec4(p, 1)); };
    const auto shines = [&](const vec3& at, const vec3& light, float size) { effect_show(fx, {.look = Look::Dot, .place = at, .light = light, .size = size}); };
    const auto flicker = [&](double fast, double shift) { return static_cast<float>(0.84 + 0.11 * std::sin(now * fast + shift) + 0.05 * std::sin(now * fast * 2.7 + 3 * shift)); };

    // Lamps on the walls of the throat, so close that each stone throws a shadow; one of them has a loose contact. In the hall a few stand for all that burns there.
    for (size_t i = 0; i < kNestThroat.size(); ++i) {
        const float light = i == 7 && std::sin(now * 23) * std::sin(now * 7.1) > 0.35 ? 0.15f : 1.0f;
        wanted.push_back({.place = place(kNestThroat[i]), .radius = 1.2f, .light = light * vec3(1, 0.62f, 0.32f) * 620.0f});
    }
    for (const auto& [at, light] : {std::pair{vec3(40, 70, -40), vec3(1, 0.60f, 0.30f) * 9000.0f}, {vec3(-110, -90, 60), vec3(1, 0.34f, 0.12f) * 6500.0f}, {vec3(100, -60, -110), vec3(1, 0.62f, 0.32f) * 3500.0f}, {vec3(-60, 40, -150), vec3(1, 0.50f, 0.22f) * 4000.0f}})
        wanted.push_back({.place = place(at), .radius = 4, .light = light});
    const float beats = flicker(9, 0) * (0.8f + 0.2f * static_cast<float>(std::sin(now * 1.7)));
    wanted.push_back({.place = place(kNestHeart + vec3(24, 6, 22)), .radius = 4, .light = beats * vec3(0.25f, 0.55f, 1.2f) * 7000.0f});
    for (const vec3& at : kNestGlows) wanted.push_back({.place = place(at), .radius = 5, .light = vec3(0.10f, 0.85f, 0.95f) * 1100.0f});
    // Before the throat: what hangs on the thorns is lit from below, in red.
    wanted.push_back({.place = place({62, -40, 700}), .radius = 4, .light = vec3(1, 0.20f, 0.06f) * flicker(2.3, 1) * 5200.0f});

    // Sunlight, seen from the side: dust hangs in the shaft and in the hall behind it. As bright as the sun is there, and gone for whoever looks along it.
    const vec3 sun = glm::mat3(nest) * glm::normalize(kNestSun), eye = vec3(v.eye - v.origin);
    const float along = std::abs(glm::dot(glm::normalize(eye - place({0, 0, 0}) + vec3(0.01f, 0, 0)), sun)), shown = 1 - glm::smoothstep(0.80f, 0.97f, along);
    for (int i = 0; i < 34 && shown > 0; ++i) {                 // soft lights in a row, so close that nobody can count them
        const vec3 at = place({0, 0, 0}) + (17.0f * static_cast<float>(i) - 175.0f) * sun;
        const float near = glm::smoothstep(15.0f, 110.0f, glm::distance(at, eye));                                  // whoever flies through it is in clear air
        shines(at, shown * near * (0.85f + 0.15f * flicker(0.5, 0.9 * i)) * vec3(0.062f, 0.056f, 0.046f), 52);
    }

    // Who has not flown out yet stands on a deck.
    int light = 0, heavy = 0;
    for (int i = v.nest ? v.nest->wave : 0; i < kNestWaves; ++i) light += kNestSends[static_cast<size_t>(i)].light, heavy += kNestSends[static_cast<size_t>(i)].heavy;
    for (size_t i = 0; i < kNestParks.size(); ++i) {
        const Parked& p = kNestParks[i];
        const bool there = (p.heavy ? heavy : light)-- > 0;
        if (parked_.size() <= i) parked_.push_back({});
        if (!there) {
            if (parked_[i]) stage.remove(kParkedRun, parked_[i], true), parked_[i] = {};
            continue;
        }
        if (!parked_[i]) parked_[i] = stage.spawn(kParkedRun, stage.mesh(p.heavy ? "marabou" : "skua"), nest * glm::rotate(glm::translate(glm::mat4(1), p.at), p.turned + 3.14159265f, vec3(0, 1, 0)), true);
    }

    // Somebody is always mending something.
    const double turn = now / 5.2;
    const auto which = static_cast<uint64_t>(turn);
    uint64_t own = which * 7919 + 17;
    const Parked& mends = kNestParks[chance_next(own) % kNestParks.size()];
    if (turn - std::floor(turn) < 0.3 + 0.5 * chance_share(own)) {
        uint64_t arc = static_cast<uint64_t>(now * 47) * 131 + 5;
        const float bright = 0.35f + 0.65f * static_cast<float>(chance_share(arc));
        const vec3 at = place(mends.at + vec3(5, -1.5f, 4));
        shines(at, bright * vec3(20, 28, 42), 2.0f);
        wanted.push_back({.place = at, .radius = 0.4f, .light = bright * vec3(0.55f, 0.75f, 1.2f) * 900.0f});
        if (chance_share(chance_) < 14 * static_cast<double>(v.dt) && glm::distance(at, eye) < 600) sparks(stage, glm::dvec3(at) + v.origin, glm::dvec3(0), {16, 10, 4}, 3, 12, v);
    }
    // The way in: it winks at whoever comes, and nobody has asked for it.
    const float beat = std::exp(-6 * static_cast<float>(now * 0.55 - std::floor(now * 0.55)));
    shines(place({62, 36, 657}), (0.3f + 12 * beat) * vec3(1, 0.08f, 0.04f), 5);
}
// book-end: nest-shown
