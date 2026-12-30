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

// Where the giant comes: a crack that runs up and down before one's eyes, longer and brighter, and then a mouth with a burning edge out of which it pushes its bow.
void FightShown::tear_shows(Stage& stage, Sounds& sounds, const FightView& v, const glm::mat4& it, float stern, float since, std::vector<FreeLamp>& wanted)
{
    const TearLook t = tear_look(since);
    const float was = std::exchange(tear_was_, since);
    if (t.over) return;
    Effects& fx = stage.effects();
    const vec3 middle = vec3(it * glm::vec4(0, 0, stern, 1)), up = glm::normalize(vec3(it[1])), right = glm::normalize(vec3(it[0])), ahead = -glm::normalize(vec3(it[2]));
    const auto rough = [&](float x, int turn) {                 // -1 to 1, another one fifteen times a second
        const float n = std::sin(127.1f * x + 311.7f * static_cast<float>(turn + static_cast<int>(since * 15))) * 43758.55f;
        return 2 * (n - std::floor(n)) - 1;
    };
    const float wild = 0.75f + 0.25f * rough(0.3f, 7), strong = since < kTears ? t.omen * t.omen : std::max(t.open, 0.0f);
    if (since < kTears) {
        // The crack, and what leaps out of it to the sides.
        const float half = 30 + 230 * t.omen * t.omen;
        vec3 last = middle - half * up;
        for (int i = 1; i <= 12; ++i) {
            const float y = -1 + 2 * static_cast<float>(i) / 12, bends = (1 - y * y) * 26 * (0.4f + t.omen);
            const vec3 next = middle + half * y * up + bends * rough(y, 1) * right + 0.5f * bends * rough(y, 2) * ahead;
            effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = (1 + 9 * strong) * wild * kWhite, .size = 0.8f + 3.2f * strong});
            if (rough(y, 3) > 0.35f) effect_show(fx, {.look = Look::Beam, .place = next, .other = next + (40 + 130 * t.omen) * (rough(y, 4) * right + 0.6f * rough(y, 5) * up), .light = (0.6f + 4 * strong) * kCold, .size = 0.5f + strong});
            last = next;
        }
        // Dust from all around falls into it.
        if (chance_share(chance_) < 60 * static_cast<double>(v.dt) * static_cast<double>(t.omen)) {
            const vec3 from = 520.0f * glm::normalize(any_way() + vec3(0, 0.001f, 0));
            effect_add(fx, {.look = Look::Streak, .place = middle + from, .speed = -1.15f * from, .light = 2.4f * kCold, .size = 0.8f, .life = 0.8f, .tail = 0.16f});
        }
    } else if (t.open > 0) {
        // Its mouth: a ragged ring that burns, as wide as the ship, and light that stands in it.
        const vec3 wide = 150.0f * t.open * right, high = 118.0f * t.open * up;
        const auto edge = [&](int i) { const float a = 6.2831853f * static_cast<float>(i % 36) / 36; return middle + (1 + 0.10f * rough(static_cast<float>(i % 36), 1)) * (std::cos(a) * wide + std::sin(a) * high) + 9.0f * rough(static_cast<float>(i % 36), 2) * ahead; };
        for (int i = 0; i < 36; ++i) {
            const vec3 a = edge(i), b = edge(i + 1);
            effect_show(fx, {.look = Look::Beam, .place = a, .other = b, .light = 8.0f * wild * kWhite, .size = 2.6f});
            effect_show(fx, {.look = Look::Beam, .place = a, .other = b, .light = 0.5f * kCold, .size = 13});
            if (i % 3 == 0 && rough(static_cast<float>(i), 6) > 0) effect_show(fx, {.look = Look::Beam, .place = a, .other = a + 0.75f * (a - middle) * std::abs(rough(static_cast<float>(i), 7)) + 40.0f * rough(static_cast<float>(i), 8) * ahead, .light = 3.0f * kCold, .size = 1.2f});
        }
        effect_show(fx, {.look = Look::Dot, .place = middle - 20.0f * ahead, .light = 0.22f * t.open * kCold, .size = 210});
        for (int i = 0; i < 4; ++i) wanted.push_back({.place = middle + 30.0f * ahead + (i < 2 ? (i ? 1.0f : -1.0f) * wide : (i > 2 ? 1.0f : -1.0f) * high), .radius = 8, .light = 150000.0f * t.open * wild * kWhite});
    }
    effect_show(fx, {.look = Look::Glare, .place = middle, .other = {12, 0, 0}, .light = (since < kTears ? 0.2f + 1.5f * strong : 1.7f * std::exp(-3.5f * (since - kTears))) * wild * kWhite, .size = 0.08f + 0.20f * strong});       // once it is open one is to see what comes
    if (since < kTears) effect_show(fx, {.look = Look::Flash, .place = middle, .light = 3.0f * strong * wild * kCold, .size = 20 + 45 * strong});
    wanted.push_back({.place = middle + 40.0f * ahead, .radius = 10, .light = strong * wild * 520000.0f * kCold});
    shakes = std::max(shakes, since < kTears ? 0.05f + 0.22f * t.omen * t.omen : 0.55f * t.open);
    if (was < 0.05f || was > since) sound_play(sounds, "great_loads", {.own = true}, 0.6f, 0.62f);
    if (was < kTears && since >= kTears) {
        // It breaks open: a wave runs out from it that one feels three kilometres away.
        sound_play(sounds, "arrival", {.own = true}, 1.0f, 0.42f), sound_play(sounds, "explosion", {.own = true}, 0.8f, 0.45f);
        shakes = 1.0f;
        effect_add(fx, {.look = Look::Flash, .place = middle, .light = {40, 58, 90}, .size = 120, .grows = 900, .life = 0.55f});
        bursts_.push_back({dvec3(middle) + v.origin, vec3(0.6f, 0.8f, 1.2f) * 2200000.0f, 0.9f, 0.9f, 10});
        for (int i = 0; i < 72; ++i) {
            const float a = 6.2831853f * (static_cast<float>(i) + 0.4f * any_way().x) / 72;
            const vec3 out = std::cos(a) * right + std::sin(a) * up;
            effect_add(fx, {.look = Look::Smoke, .place = middle + 110.0f * out, .speed = 640.0f * out + 40.0f * any_way(), .light = {0.30f, 0.40f, 0.56f}, .size = 26, .grows = 150, .life = 2.4f, .hides = 0.28f});
            effect_add(fx, {.look = Look::Streak, .place = middle + 90.0f * out, .speed = 1500.0f * out + 300.0f * ahead + 160.0f * any_way(), .light = {7, 12, 20}, .size = 1.6f, .life = 1.3f, .tail = 0.12f});
        }
    }
    if (was < kTears + kPushes + kCloses - 0.12f && since >= kTears + kPushes + kCloses - 0.12f)
        effect_add(fx, {.look = Look::Flash, .place = middle, .light = {18, 28, 46}, .size = 40, .grows = 120, .life = 0.3f}), sound_play(sounds, "torn", {.own = true}, 0.45f, 0.6f);
}
