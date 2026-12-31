// The gun around which a Gyrfalcon is built (game/sim/weapons.h, Gun::Bow): it glows for more than half a second, and then all of that comes out at once.
#include "game/sim/ability.h"
#include "scenes/space/fight_shown.h"

#include <algorithm>
#include <cmath>

using glm::dvec3;
using glm::vec3;

namespace {
constexpr vec3 kEmber = {1.0f, 0.30f, 0.07f}, kHot = {1.0f, 0.74f, 0.42f};
}

// book-begin: bow-gun
void FightShown::bow_shows(Stage& stage, Sounds& sounds, const FightView& v, uint32_t id, const glm::mat4& at, const vec3& mouth, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const Ship& ship = *world_find(v.now, id);
    const Mounted& m = mounted_[id];
    const vec3 end = vec3(at * glm::vec4(mouth, 1)), ahead = vec3(at * glm::vec4(0, 0, -1, 0)), right = vec3(at * glm::vec4(1, 0, 0, 0)), speed = vec3(ship.speed);
    const SoundPlace from = id == v.player ? SoundPlace{.own = true} : SoundPlace{.at = end};
    const float loads = std::clamp(ship.guns[1].charge / std::max(v.bow_charge, 0.01f), 0.0f, 1.0f);
    float& was = bow_loads_[id];
    if (loads > 0 && was <= 0) sound_play(sounds, "bow_loads", from, 0.7f);
    was = loads;
    if (loads > 0) {
        // Deep in the bore it begins to glow, and climbs towards the muzzle. What one sees most of it is its light on the two prows beside it.
        const float strong = loads * loads * (0.85f + 0.15f * std::sin(90 * loads));
        const vec3 colour = glm::mix(kEmber, kHot, loads), deep = end - (1.6f * (1 - loads) - 0.15f) * ahead;
        effect_show(fx, {.look = Look::Flash, .place = deep, .light = 26 * strong * colour, .size = 0.45f + 0.55f * loads});
        effect_show(fx, {.look = Look::Flash, .place = end + 0.2f * ahead, .light = 2.6f * strong * colour, .size = 1.2f + 2.6f * loads});
        wanted.push_back({.place = end + 0.9f * ahead, .radius = 0.35f, .light = 900 * strong * colour});
    }
    if (m.flash > 0.999f && ship.arms.guns[1].gun == Gun::Bow && v.dt > 0) {         // the picture in which it goes off
        effect_add(fx, {.look = Look::Flash, .place = end + 1.5f * ahead, .speed = speed, .light = {70, 46, 24}, .size = 2.6f, .grows = 26, .life = 0.10f});
        effect_add(fx, {.look = Look::Fire, .place = end + 2.0f * ahead, .speed = speed + 30.0f * ahead, .light = vec3(13, 9, 6), .size = 1.0f, .grows = 9, .life = 0.22f});
        for (const float s : {-1.0f, 1.0f})                 // the gas leaves the slots of the brake, to both sides and a little back
            for (int i = 0; i < 4; ++i) {
                const float k = static_cast<float>(i);
                const vec3 way = s * right - 0.45f * ahead + 0.25f * any_way();
                effect_add(fx, {.look = Look::Smoke, .place = end - 0.7f * ahead + s * (0.8f + 0.9f * k) * right, .speed = 0.94f * speed + (34.0f - 6 * k) * way, .light = {0.42f, 0.39f, 0.36f}, .size = 0.5f + 0.2f * k, .grows = 5.5f, .life = 0.7f + 0.12f * k, .hides = 0.34f});
            }
        sparks(stage, dvec3(end) + v.origin, ship.speed + dvec3(120.0f * ahead), {26, 16, 7}, 12, 60, v);
        bursts_.push_back({dvec3(end + 3.0f * ahead) + v.origin, vec3(1, 0.62f, 0.32f) * 26000.0f, 0.14f, 0.14f, 1});
    }
    if (m.kick > 0 && loads <= 0 && ship.arms.guns[1].gun == Gun::Bow)              // the bore cools down while the barrel comes out again
        effect_show(fx, {.look = Look::Flash, .place = end - 0.1f * ahead, .light = 7 * m.kick * m.kick * kEmber, .size = 0.5f}), wanted.push_back({.place = end + 0.8f * ahead, .radius = 0.3f, .light = 160 * m.kick * m.kick * kEmber});
}

// A shell as heavy as a man: a hot body with a tail, and thin smoke that stays where it has been.
void FightShown::bow_shell_shows(Stage& stage, const FightView& v, const Shot& s, const vec3& at, float age, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const vec3 light = s.side == kOurs ? vec3(1, 0.72f, 0.36f) : vec3(1, 0.36f, 0.12f), way = vec3(s.speed);
    effect_show(fx, {.look = Look::Streak, .place = at, .other = at - std::clamp(age - 0.004f, 0.0f, 0.030f) * way, .light = 58.0f * light, .size = 0.55f});
    effect_show(fx, {.look = Look::Dot, .place = at, .light = 20.0f * light, .size = 1.7f});
    wanted.push_back({.place = at, .radius = 0.5f, .light = 2600.0f * light});
    if ((bow_smoke_ -= v.dt) > 0 || age < 0.02f) return;
    bow_smoke_ = 0.012f;
    effect_add(fx, {.look = Look::Smoke, .place = at, .speed = 2.0f * any_way(), .light = {0.20f, 0.19f, 0.18f}, .size = 0.35f, .grows = 1.6f, .life = 0.8f, .hides = 0.16f});
}
// book-end: bow-gun
