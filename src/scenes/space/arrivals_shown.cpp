// What one sees of ships that fall out of fast flight (arrivals.h).
#include "scenes/space/arrivals.h"
#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

using glm::dvec3;
using glm::vec3;

namespace {
constexpr vec3 kCold = {0.42f, 0.70f, 1.25f}, kWhite = {0.86f, 0.94f, 1.05f};
}

void FightShown::arrives(uint32_t ship, float length)
{
    // Those who come together come one after the other.
    float waits = 0;
    for (const auto& [id, a] : arrivals_) if (a.since < kOmen) waits = std::max(waits, kNextOne - a.since);
    arrivals_[ship] = {.since = -waits, .length = length};
}

void FightShown::arrivals_show(Stage& stage, Sounds& sounds, const FightView& v, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    for (auto& [id, a] : arrivals_) {
        a.since += v.dt;
        const Ship* s = world_find(v.now, id);
        const ArrivalLook look = arrival_look(a.since, a.length);
        if (!s || a.since < 0) continue;
        if (a.way == dvec3(0)) a.way = nose_of(*s);
        if (!a.stands) a.stood = s->place;
        const vec3 at = vec3(a.stood - v.origin), way = vec3(a.way), stern = at - way * (0.5f * a.length);
        const float brakes = arrival_brakes(a.length), away = static_cast<float>(glm::distance(v.eye, s->place));
        const float size = std::sqrt(a.length / 18), thick = size * std::max(1.0f, away / 700);      // from far away it is as thick as it has to be to be seen
        if (look.omen > 0) {
            effect_show(fx, {.look = Look::Flash, .place = at, .light = look.omen * vec3(5, 9, 17), .size = (2 + 9 * look.omen) * thick});
            effect_show(fx, {.look = Look::Glare, .place = at, .other = {2.0f * size, 0, 0}, .light = 0.5f * look.omen * kCold, .size = 0.10f + 0.12f * look.omen});
        }
        if (!look.there) continue;
        // Its way stays behind for a while as a line of light that gets wider and fainter.
        const float old = a.since - kOmen - brakes, wide = old > 0 ? 1 + 2.2f * old : 1.0f;
        const vec3 begins = stern - way * (look.back + (look.longer - 1) * a.length), far = begins - way * std::min(130 * a.length, 5200 * size) * (old > 0 ? 1.0f : 1 - 0.2f * look.light);
        const float light = look.light * look.light * (old > 0 ? 0.55f : 1.0f);
        effect_show(fx, {.look = Look::Streak, .place = begins, .other = far, .light = light * vec3(3.4f, 6.0f, 11.0f), .size = 1.4f * thick * wide});
        effect_show(fx, {.look = Look::Streak, .place = begins, .other = far, .light = 0.22f * light * kCold, .size = 8 * thick * wide});
        if (old < 0) effect_show(fx, {.look = Look::Flash, .place = begins, .light = vec3(6, 10, 18), .size = 7 * thick});
        if (old < 0) wanted.push_back({.place = begins, .radius = 2 * size, .light = 60000.0f * size * size * kCold});
        if (old < 0 || a.stands) continue;
        // It stands: what it has pushed before it goes on without it, in a ring.
        a.stands = true;
        const vec3 up = vec3(s->facing * dvec3(0, 1, 0)), right = glm::cross(way, up), speed = vec3(s->speed);
        for (int i = 0; i < 26; ++i) {
            const float turn = 6.2831853f * (static_cast<float>(i) + 0.5f * any_way().x) / 26;
            const vec3 out = std::cos(turn) * right + std::sin(turn) * up;
            effect_add(fx, {.look = Look::Smoke, .place = at + (0.5f * a.length) * way + 3.0f * size * out, .speed = speed + (150.0f * out + 60.0f * way) * size, .light = {0.34f, 0.46f, 0.66f}, .size = 1.8f * size, .grows = 26 * size, .life = 0.75f, .hides = 0.20f});
            if (i % 2) effect_add(fx, {.look = Look::Streak, .place = at + 4.0f * size * out, .speed = speed + (260.0f * out + 420.0f * way) * size, .light = {5, 9, 16}, .size = 0.35f * size, .life = 0.35f, .tail = 0.09f, .along = speed});
        }
        effect_add(fx, {.look = Look::Flash, .place = at + (0.5f * a.length) * way, .speed = speed, .light = {14, 22, 38}, .size = 6 * thick, .grows = 50 * thick, .life = 0.22f});
        bursts_.push_back({s->place, vec3(0.4f, 0.7f, 1.3f) * 60000.0f * size, 0.5f, 0.5f, std::min(5 * size, 10.0f), 0.35f});
        sound_play(sounds, "arrival", {.own = true}, away > 1500 ? 0.5f : 0.75f, a.length > 60 ? 0.7f : 1.0f);
        shakes = std::max(shakes, 0.35f * size * (1 - glm::smoothstep(200.0f, 1600.0f, away)));
    }
    std::erase_if(arrivals_, [&](const auto& a) { return !world_find(v.now, a.first) || arrival_look(a.second.since, a.second.length).over; });
}

// Where the giant comes: a storm of dark gas that winds itself up about a light, for seconds. Then it breaks open, the bow pushes through, and what is left of it drifts apart. The first one was a ring of drawn lines, and Philipp
// called it by its name: "that portal thingy at the beginning when the ship jumps in is kinda crappy and looks cheap" (2026-12-30).
void FightShown::tear_shows(Stage& stage, Sounds& sounds, const FightView& v, const glm::mat4& it, float stern, float since, std::vector<FreeLamp>& wanted)
{
    const TearLook t = tear_look(since);
    const float was = std::exchange(tear_was_, since);
    if (t.over) return;
    Effects& fx = stage.effects();
    const vec3 middle = vec3(it * glm::vec4(0, 0, stern - 25, 1)), up = glm::normalize(vec3(it[1])), right = glm::normalize(vec3(it[0])), ahead = -glm::normalize(vec3(it[2]));
    const float beat = std::floor(since * 13), flash = 0.72f + 0.28f * std::sin(127.1f * beat + 3 * since);
    const float strong = t.light * flash;
    effect_show(fx, {.look = Look::Rift, .place = middle, .other = (1 + since) * ahead, .light = 5.0f * strong * kWhite, .size = t.wide, .hides = rift_hides(t.dense, t.open)});
    if (since < kTears + 0.8f) effect_show(fx, {.look = Look::Glare, .place = middle, .other = {10, 0, 0}, .light = 0.9f * strong * kWhite, .size = 0.05f + 0.10f * t.omen});
    // It lights whatever is around: her side, his wings, and in the end the hull that comes out of it.
    wanted.push_back({.place = middle + 0.25f * t.wide * ahead, .radius = 10, .light = strong * 420000.0f * kCold});
    if (t.open > 0) for (const float s : {-1.0f, 1.0f}) wanted.push_back({.place = middle + 60.0f * ahead + s * 125.0f * right + 30.0f * up, .radius = 8, .light = strong * 90000.0f * kWhite});
    shakes = std::max(shakes, since < kTears ? 0.04f + 0.20f * t.omen * t.omen : 0.50f * t.light);
    if (was < 0.05f || was > since) sound_play(sounds, "storm", {.own = true}, 0.9f);
    if (was < kTears && since >= kTears) {
        // It breaks open: a wave runs out from it that one feels three kilometres away.
        sound_play(sounds, "explosion", {.own = true}, 0.55f, 0.5f);           // the rest is in the storm's own sound, which breaks open at the same moment
        shakes = 1.0f;
        effect_add(fx, {.look = Look::Flash, .place = middle, .light = {30, 42, 62}, .size = 90, .grows = 500, .life = 0.45f});
        bursts_.push_back({dvec3(middle) + v.origin, vec3(0.6f, 0.8f, 1.2f) * 2200000.0f, 0.9f, 0.9f, 10});
        for (int i = 0; i < 34; ++i) {
            const vec3 any = glm::normalize(any_way() + vec3(0, 0.001f, 0)), out = glm::normalize(any - 0.55f * glm::dot(any, ahead) * ahead);
            effect_add(fx, {.look = Look::Smoke, .place = middle + 160.0f * out, .speed = (240.0f + 260.0f * std::abs(any.x)) * out, .light = {0.16f, 0.21f, 0.29f}, .size = 60, .grows = 170, .life = 3.4f, .hides = 0.16f});
        }
    }
}
