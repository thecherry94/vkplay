// What a signal turns out to be: a dead ship among its pieces, or a buoy that calls. The rules are game/signs.h.
#include "scenes/space/fight_shown.h"

#include "game/signs.h"
#include "game/sim/system.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using glm::dvec3;
using glm::vec3;

void FightShown::signs_go(Stage& stage)
{
    for (const Handle h : derelict_) stage.remove(kPiecesRun, h, true);
    if (hulk_) stage.remove(kShipsRun, hulk_, true);
    derelict_.clear(), hulk_ = {};
}

// book-begin: signs-shown
void FightShown::signs_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted)
{
    const Sign* near = nullptr;
    if (v.signs && v.places)
        for (const Sign& s : *v.signs)
            if (glm::distance((*v.places)[s.place].place, v.eye) < 30000) near = &s;
    if (!near || near->kind != Sign::Kind::Wreck) signs_go(stage);
    if (!near) return;
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const vec3 middle = vec3((*v.places)[near->place].place - v.origin);
    const auto beat = [&](double every, double at) { return static_cast<float>(std::exp(-7 * (now / every + at - std::floor(now / every + at)))); };
    if (near->kind != Sign::Kind::Wreck) {
        // A buoy: a small lamp, twice every two seconds. Whether somebody is beside it who needs help is another matter.
        const float light = beat(2, 0) + beat(2, 0.82);
        effect_show(fx, {.look = Look::Dot, .place = middle, .light = light * vec3(18, 11, 2), .size = 5});
        wanted.push_back({.place = middle, .radius = 0.5f, .light = light * vec3(1, 0.62f, 0.12f) * 900.0f});
        return;
    }
    // A heavy ship that has been dead for long. It turns over once in some minutes, and so do its pieces, each about an axis of its own.
    uint64_t chance = near->place * 7919 + 3;
    const auto turned = [&](double seconds) {
        const dvec3 axis = glm::normalize(chance_ball(chance) + dvec3(0.01, 0, 0));
        return glm::mat4_cast(glm::quat(glm::angleAxis(6.283185307 * (now / seconds + chance_share(chance)), axis)));
    };
    const glm::mat4 hulk = glm::translate(glm::mat4(1), middle) * turned(210) * glm::scale(glm::mat4(1), vec3(4.2f));     // a freighter of its kind
    if (!hulk_) hulk_ = stage.spawn(kShipsRun, stage.mesh("marabou"), hulk, true);
    else stage.move(kShipsRun, hulk_, hulk);
    for (uint32_t i = 0; i < 26; ++i) {
        const vec3 off = vec3(chance_ball(chance)) * 230.0f;
        const float size = 1.2f + 3.0f * static_cast<float>(chance_share(chance));
        const glm::mat4 at = glm::translate(glm::mat4(1), middle + off + 60.0f * glm::normalize(off)) * turned(25 + 60 * chance_share(chance)) * glm::scale(glm::mat4(1), vec3(size));
        if (i == derelict_.size()) derelict_.push_back(stage.spawn(kPiecesRun, stage.mesh("wreck_marabou_" + std::to_string(i % 8)), at, true));
        else stage.move(kPiecesRun, derelict_[i], at);
    }
    // Its own emergency lights, or one would see nothing of it with the sun behind it.
    for (const vec3& p : {vec3(16, 9, -14), vec3(-15, -6, 12), vec3(2, 14, 20)})
        wanted.push_back({.place = vec3(hulk * glm::vec4(p, 1)), .radius = 1.5f, .light = (0.75f + 0.25f * static_cast<float>(std::sin(now * 2.1 + static_cast<double>(p.x)))) * vec3(0.55f, 0.85f, 1) * 15000.0f});
    // One lamp still works, more or less; and somewhere a cable burns through.
    const vec3 lamp = vec3(hulk * glm::vec4(0, 6.5f, 4, 1));
    const float fails = beat(3.1, 0) * (std::sin(now * 53) > -0.3 ? 1.0f : 0.2f);
    effect_show(fx, {.look = Look::Dot, .place = lamp, .light = fails * vec3(16, 2, 1), .size = 6});
    if (near->state != Sign::State::Done) effect_show(fx, {.look = Look::Dot, .place = middle, .light = (0.5f + 0.5f * beat(1.2, 0)) * vec3(0.6f, 3.2f, 2.2f), .size = 14});       // what is worth taking
    if (chance_share(chance_) < 1.3 * static_cast<double>(v.dt)) {
        const vec3 at = vec3(hulk * glm::vec4(-5, 1, -4, 1));
        sparks(stage, dvec3(at) + v.origin, 8.0 * dvec3(any_way()), {10, 13, 22}, 14, 17, v);
        bursts_.push_back({dvec3(at) + v.origin, vec3(0.6f, 0.8f, 1.2f) * 2500.0f, 0.12f, 0.12f, 0.5f, 0});
    }
}
// book-end: signs-shown
