// What a game's flashes and smoke are at a moment: pure arithmetic (base/effects.h).
#include "base/effects.h"

#include <cmath>
#include <cstdio>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}
bool alike(glm::vec3 a, glm::vec3 b) { return glm::distance(a, b) < 1e-4f * (1 + glm::length(b)); }

}   // namespace

int main()
{
    const EffectBirth flash = {.look = Look::Flash, .place = {10, 0, -50}, .speed = {5, 0, 0}, .light = {40, 20, 8}, .size = 4, .grows = 30, .life = 2};
    EffectNow n = effect_at(flash, 0);
    expect(alike(n.place, flash.place) && alike(n.light, flash.light) && n.size == 4, "it begins as it was given");
    n = effect_at(flash, 1);
    expect(alike(n.place, {15, 0, -50}) && alike(n.light, flash.light / 8.0f) && std::abs(n.size - (4 + 30 * 2 * 0.875f / 3)) < 1e-3f, "half way");
    n = effect_at(flash, 2);
    expect(glm::length(n.light) == 0 && std::abs(n.size - 24) < 1e-3f, "at its end there is no light left, and it is as large as it gets");
    const EffectNow smoke = effect_at({.look = Look::Smoke, .light = glm::vec3(1), .size = 1, .life = 1, .hides = 0.8f}, 0.5f);
    expect(std::abs(smoke.hides - 0.4f) < 1e-5f && alike(smoke.light, glm::vec3(0.4f)), "smoke hides less and less, and is only as bright as it is thick");
    expect(effect_at({.look = Look::Smoke, .life = 1, .hides = 0.8f}, 0).hides == 0, "and does not pop into being");
    const EffectNow streak = effect_at({.look = Look::Streak, .place = {0, 0, 0}, .speed = {0, 0, -100}, .life = 1, .tail = 0.1f}, 0.05f);
    expect(alike(streak.place, {0, 0, -5}) && alike(streak.other, {0, 0, 0}), "a streak is no longer than its way so far");

    const EffectNow with_a_ship = effect_at({.look = Look::Streak, .speed = {300, 0, -20}, .life = 1, .tail = 0.1f, .along = {300, 0, 0}}, 0.5f);
    expect(alike(with_a_ship.place, {150, 0, -10}) && alike(with_a_ship.other, {150, 0, -8}), "sparks from a fast ship: no longer than their own way");

    const EffectNow fire = effect_at({.look = Look::Fire, .place = {3, 1, 4}, .size = 2, .grows = 6, .life = 2}, 1);
    expect(fire.other.x == 0.5f && fire.other.y >= 0 && fire.other.y < 1 && fire.other.z == 1 && fire.size > 5, "a fire knows its age, and which one it is");

    Effects e;
    for (uint32_t i = 0; i < kMostEffects + 900; ++i) effect_add(e, {.place = {0, 0, -1}, .life = 1 + static_cast<float>(i % 5000) * 0.001f});
    float shortest = 1e9f;
    for (const Effects::Living& l : e.living) shortest = std::min(shortest, l.birth.life);
    expect(e.living.size() == kMostEffects && std::abs(shortest - 1.9f) < 0.0015f, "when it is full, those that last longest stay");
    effect_add(e, {.life = 0.5f});
    expect(e.living.size() == kMostEffects && e.living[0].birth.life > 1, "and nobody makes room for less");
    effects_forget(e);
    effect_add(e, {.place = {NAN, 0, 0}}), effect_add(e, {.life = NAN}), effect_add(e, {.size = -1}), effect_show(e, {.place = {0, INFINITY, 0}}), effect_show(e, {.size = 0});
    expect(e.living.empty() && e.now.empty(), "nonsense is not taken");

    effect_add(e, {.place = {0, 0, -20}, .life = 5});
    effect_show(e, {.place = {0, 0, -80}});
    effect_show(e, {.place = {0, 0, 30}});                                                              // behind the eye
    effect_show(e, {.look = Look::Beam, .place = {0, 0, 5}, .other = {0, 0, -100}});                    // begins behind it
    std::vector<EffectNow> seen = effects_in_sight(e, {0, 0, 0}, {0, 0, -1});
    expect(seen.size() == 3 && seen[0].place.z == -80 && seen[1].look == Look::Beam && seen[2].place.z == -20, "the farthest first, and nothing from behind");
    effects_shift(e, {1000, 0, 0});
    seen = effects_in_sight(e, {1000, 0, 0}, {0, 0, -1});
    expect(seen.size() == 3 && seen[0].place.x == 1000 && seen[1].other.x == 1000 && seen[2].place.x == 1000, "when the middle of the world moves, all of it goes along");
    if (g_failures == 0) std::printf("effects begin, fade and end\n");
    return g_failures ? 1 : 0;
}
