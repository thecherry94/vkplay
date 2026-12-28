// Raiders in fast flight as one sees them: they come up from behind, take the ship between them on burning lines, and the way out opens ahead. What is true of it is in game/ambush.h.
#include "scenes/space/fight_shown.h"

#include "game/ambush.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using glm::dvec3;
using glm::vec3;

// Where a raider hangs beside its prey, in the frame of that ship. come: 0 far behind, 1 in its place.
vec3 hunter_place(int which, int count, float come, double now)
{
    const float side = which % 2 ? 1.0f : -1.0f, high = which < 2 ? 15.0f : -13.0f, wide = count > 2 && which >= 2 ? 40.0f : 46.0f;
    const auto t = static_cast<float>(now), k = static_cast<float>(which);
    const vec3 sways = {4 * std::sin(1.9f * t + 2 * k), 3 * std::sin(2.7f * t + k), 5 * std::sin(1.3f * t + 3 * k)};
    const float late = std::clamp(come * 1.25f - 0.08f * k, 0.0f, 1.0f), left = (1 - late) * (1 - late);
    return vec3(side * wide, high, -30 - 5 * k) + sways + left * vec3(side * 60, 20, 900);
}

void FightShown::hunters_go(Stage& stage)
{
    for (const Handle h : hunters_) stage.remove(kShipsRun, h, true);
    hunters_.clear();
}

// book-begin: ambush-shown
void FightShown::ambush_shows(Stage& stage, const FightView& v, const glm::mat4& ship, std::vector<FreeLamp>& wanted)
{
    const Ambush* const a = v.ambush;
    const bool pulls = a && a->state == Ambush::State::Pulls;
    if (!pulls && !(a && a->state == Ambush::State::Hunted && a->since > kHuntFor - 2.2)) return hunters_go(stage);
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const float come = pulls ? 1.0f : static_cast<float>((a->since - (kHuntFor - 2.2)) / 2.2);
    const vec3 ours = vec3(ship[3]), ahead = -vec3(ship[2]);
    const float lost = pulls ? 1 - static_cast<float>(a->pull.balance) : 0.3f, jerk = pulls ? static_cast<float>(a->pull.jerk) : 0.0f;
    for (int i = 0; i < std::min(a->raiders, 4); ++i) {
        const vec3 own = hunter_place(i, a->raiders, come, now), at = vec3(ship * glm::vec4(own, 1));
        // It looks where its prey flies, a little towards it.
        const vec3 to = glm::normalize(ahead + 0.25f * glm::normalize(ours - at)), right = glm::normalize(glm::cross(to, vec3(ship[1]))), up = glm::cross(right, to);
        const glm::mat4 stands = glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-to, 0), glm::vec4(at, 1)) * glm::rotate(glm::mat4(1), (own.x > 0 ? 0.35f : -0.35f) * come, vec3(0, 0, 1));
        const auto which = static_cast<size_t>(i);
        if (which == hunters_.size()) hunters_.push_back(stage.spawn(kShipsRun, stage.mesh("skua"), stands, true));
        else stage.move(kShipsRun, hunters_[which], stands);
        const auto on_it = [&](const vec3& p) { return vec3(stands * glm::vec4(p, 1)); };
        for (const float x : {-2.3f, 2.3f}) effect_show(fx, {.look = Look::Flame, .place = on_it({x, -0.1f, 8.3f}), .other = on_it({x, -0.1f, 24}), .light = vec3(8, 3, 0.9f), .size = 0.9f});
        if (!pulls) continue;
        // The line that holds us: it burns the brighter the more they win, and lashes when they jerk.
        const vec3 from = on_it({0, -0.8f, -8}), hold = ours + 0.12f * (from - ours);
        const float burns = (0.5f + 0.9f * lost + 1.6f * jerk) * (0.8f + 0.2f * static_cast<float>(std::sin(now * 83 + 2.4 * i)));
        const vec3 across = glm::normalize(glm::cross(from - hold, ahead));
        vec3 last = from;
        for (int k = 1; k <= 14; ++k) {
            const float part = static_cast<float>(k) / 14, bow = std::sin(3.14159265f * part);
            const vec3 next = glm::mix(from, hold, part) + bow * across * ((0.7f + 3.5f * jerk) * static_cast<float>(std::sin(now * 31 + 9 * static_cast<double>(part) + i)));
            effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = burns * vec3(9, 2.0f, 0.5f), .size = 0.42f});
            effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = burns * vec3(8, 6, 4), .size = 0.13f});
            last = next;
        }
        effect_show(fx, {.look = Look::Dot, .place = hold, .light = burns * vec3(9, 3, 1.0f), .size = 1.3f});
        wanted.push_back({.place = hold + 2.0f * glm::normalize(hold - ours), .radius = 0.6f, .light = burns * vec3(1, 0.32f, 0.10f) * 170.0f});
        if (chance_share(chance_) < (6 + 30 * static_cast<double>(jerk)) * static_cast<double>(v.dt)) sparks(stage, dvec3(hold) + v.origin, 30.0 * dvec3(any_way()), {20, 8, 2.5f}, 5, 26, v);
    }
    if (!pulls) return;

    // The way out: rings of light that come towards us out of the place to which one has to fly. Whoever is in it sees them pass around the ship.
    const vec3 to = vec3(a->pull.to), right = glm::normalize(glm::cross(to, std::abs(to.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, to);
    const auto held = static_cast<float>(a->pull.held);
    for (int ring = 0; ring < 7; ++ring) {
        const float part = static_cast<float>((now * (0.5 + 0.7 * static_cast<double>(held)) + ring / 7.0) - std::floor(now * (0.5 + 0.7 * static_cast<double>(held)) + ring / 7.0)), z = 620 * (1 - part) * (1 - part) + 60;
        const float shown = std::min(1.0f, 4 * part) * std::min(1.0f, 5 * (1 - part)) * (0.35f + 0.9f * held);
        const vec3 middle = ours + z * to;
        vec3 last = {};
        for (int k = 0; k <= 32; ++k) {
            const float angle = 6.2831853f * static_cast<float>(k) / 32 + 0.4f * static_cast<float>(ring);
            const vec3 next = middle + 44.0f * (std::cos(angle) * right + std::sin(angle) * up);
            if (k > 0 && k % 4 != 0) effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = shown * glm::mix(vec3(0.5f, 1.4f, 4.0f), vec3(0.6f, 3.4f, 3.0f), held), .size = 0.7f});
            last = next;
        }
    }
    shakes = std::max(shakes, 0.16f + 0.30f * lost + 0.55f * jerk);
}
// book-end: ambush-shown

// Torn out of it: space snaps shut behind the ship, which burns with sparks until its controls are back.
void FightShown::torn_out(Stage& stage, const FightView& v, const vec3& at, const vec3& ahead)
{
    Effects& fx = stage.effects();
    effect_add(fx, {.look = Look::Flash, .place = at + 30.0f * ahead, .light = {90, 110, 170}, .size = 40, .grows = 420, .life = 0.55f});
    effect_add(fx, {.look = Look::Flash, .place = at, .light = {70, 26, 9}, .size = 14, .grows = 60, .life = 0.9f});
    for (int i = 0; i < 46; ++i) {
        const vec3 aside = any_way();
        effect_add(fx, {.look = Look::Streak, .place = at + 26.0f * aside + 60.0f * ahead, .speed = -(700 + 900 * static_cast<float>(chance_share(chance_))) * ahead + 160.0f * aside, .light = i % 3 ? vec3(6, 10, 22) : vec3(22, 8, 3), .size = 0.8f, .life = 0.5f + 0.5f * static_cast<float>(chance_share(chance_)), .tail = 0.12f});
    }
    bursts_.push_back({dvec3(at) + v.origin, vec3(0.6f, 0.75f, 1.2f) * 60000.0f, 0.7f, 0.7f, 6});
    sparks(stage, dvec3(at) + v.origin, dvec3(400.0f * ahead), {26, 12, 4}, 70, 60, v);
    hurt = shakes = 1;
}
