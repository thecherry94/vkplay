// What one sees of a Buzzard's splinters (sim/ability.h, key B): its launchers go off all around, and a moment later the air is full of small bursts, as of old guns against aeroplanes. No ring and no ball:
// Philipp wants things that burst, not lines that are drawn. Ahead there are none, or he would not see whom he shoots at.
#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

using glm::dvec3;
using glm::vec3;

// book-begin: splinters-shown
void FightShown::splinters_go(Stage& stage, const Ship& ship, const FightView& v)
{
    Effects& fx = stage.effects();
    const glm::mat3 stands = glm::mat3_cast(glm::quat(ship.facing));
    const vec3 middle = vec3(ship.place - v.origin), speed = vec3(ship.speed), nose = stands * vec3(0, 0, -1);
    // The launchers: on both shoulders, below the edge, and on the pods (buzzard.py).
    for (const vec3& at : {vec3(5.35f, 1.6f, -5.9f), vec3(7.2f, 0.72f, 2.4f), vec3(11.7f, 0.47f, 3.6f), vec3(3.0f, 2.9f, 6.0f), vec3(5.0f, -2.4f, 0.0f)}) for (const float s : {-1.0f, 1.0f}) {
        const vec3 own = at * vec3(s, 1, 1), out = stands * glm::normalize(own * vec3(1, 1.4f, 0.4f)), from = middle + stands * own;
        effect_add(fx, {.look = Look::Flash, .place = from, .speed = speed, .light = {48, 33, 18}, .size = 1.0f, .grows = 11, .life = 0.10f});
        effect_add(fx, {.look = Look::Fire, .place = from + 0.8f * out, .speed = speed + 26.0f * out, .light = vec3(7.0f, 6.0f, 4.8f), .size = 0.8f, .grows = 4.5f, .life = 0.45f});
        for (int i = 0; i < 4; ++i) {
            const float fast = 14.0f + 15.0f * static_cast<float>(i);              // a cloud that is drawn out, not a ball
            effect_add(fx, {.look = Look::Smoke, .place = from + 0.06f * fast * out, .speed = speed + fast * out + 5.0f * any_way(), .light = {0.17f, 0.16f, 0.145f}, .size = 0.9f, .grows = 6.5f - static_cast<float>(i), .life = 1.5f + 0.5f * static_cast<float>(chance_share(chance_)), .hides = 0.62f, .tail = 1.4f});
        }
        for (int i = 0; i < 4; ++i) effect_add(fx, {.look = Look::Streak, .place = from, .speed = speed + (120.0f + 110.0f * static_cast<float>(chance_share(chance_))) * glm::normalize(out + 0.9f * any_way()), .light = {20, 11, 4}, .size = 0.07f, .life = 0.20f + 0.25f * static_cast<float>(chance_share(chance_)), .tail = 0.014f, .along = speed});
    }
    bursts_.push_back({ship.place, vec3(1, 0.72f, 0.42f) * 9000.0f, 0.12f, 0.12f, 3, 0});
    for (int i = 0; i < 34; ++i) {
        vec3 way = any_way();
        if (glm::length(way) < 1e-3f) continue;
        way = glm::normalize(way);
        if (glm::dot(way, nose) > 0.90f) continue;
        const double far = chance_in(chance_, 34, 112);
        flak_.push_back({ship.place + dvec3(way) * far, ship.speed, static_cast<float>(far / 440)});
    }
}
// Whatever bursts goes on with the ship that has thrown it.
void FightShown::flak_shows(Stage& stage, const FightView& v)
{
    Effects& fx = stage.effects();
    for (Flak& f : flak_) {
        f.at += f.speed * static_cast<double>(v.dt);
        if ((f.in -= v.dt) > 0) continue;
        const vec3 at = vec3(f.at - v.origin), speed = vec3(f.speed);
        const float large = 0.7f + 0.7f * static_cast<float>(chance_share(chance_));
        effect_add(fx, {.look = Look::Flash, .place = at, .speed = speed, .light = {56, 39, 21}, .size = 1.4f * large, .grows = 17 * large, .life = 0.11f});
        effect_add(fx, {.look = Look::Fire, .place = at, .speed = 0.95f * speed, .light = vec3(7.2f, 6.2f, 5.0f), .size = 1.1f * large, .grows = 6.0f * large, .life = 0.55f});
        for (int i = 0; i < 4; ++i) effect_add(fx, {.look = Look::Smoke, .place = at + 2.6f * large * any_way(), .speed = 0.9f * speed + 7.0f * any_way(), .light = {0.105f, 0.098f, 0.090f}, .size = 1.3f * large, .grows = 4.6f * large, .life = 0.9f + 1.5f * static_cast<float>(chance_share(chance_)), .hides = 0.68f});
        sparks(stage, f.at, f.speed, {22, 13, 5}, 5, 46, v);
        bursts_.push_back({f.at, vec3(1, 0.74f, 0.46f) * 6500.0f, 0.10f, 0.10f, 1, 0});
    }
    std::erase_if(flak_, [](const Flak& f) { return f.in <= 0; });
}
// book-end: splinters-shown
