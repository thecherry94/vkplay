#include "scenes/space/nest_shown.h"

#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using glm::vec3;

float nest_power(const Nest& n)
{
    const auto t = static_cast<float>(n.dark_for);
    if (t <= 0) return 1;
    return t > 1.5f ? 0.0f : (1 - t / 1.5f) * (std::sin(t * 41) + std::sin(t * 67 + 1) > -0.3f ? 1.0f : 0.1f);
}

namespace {

// Somebody in a suit, or a boat, on the way from one place to the other and back: he turns round at each end.
glm::mat4 underway(const Den::Walk& way, double part, float sways)
{
    const double t = part < 0.5 ? 2 * part : 2 - 2 * part, soft = t * t * (3 - 2 * t);
    const vec3 to = glm::normalize(vec3(way.to - way.from)), at = vec3(glm::mix(way.from, way.to, soft)) + vec3(0, 0.5f * sways * std::sin(static_cast<float>(part) * 40), 0);
    const float turn = glm::smoothstep(0.47f, 0.53f, static_cast<float>(part)) - glm::smoothstep(0.97f, 1.0f, static_cast<float>(part)) - 1 + glm::smoothstep(0.0f, 0.03f, static_cast<float>(part));
    const vec3 flat = glm::normalize(vec3(to.x, 0.25f * to.y, to.z) + vec3(1e-4f, 0, 0)), side = glm::normalize(glm::cross(flat, vec3(0, 1, 0)));
    glm::mat4 m(glm::vec4(side, 0), glm::vec4(glm::cross(side, flat), 0), glm::vec4(-flat, 0), glm::vec4(at, 1));
    m = glm::rotate(m, turn * 3.14159265f, vec3(0, 1, 0));
    return glm::rotate(m, -0.25f * sways + 0.06f * sways * std::sin(static_cast<float>(part) * 55), vec3(1, 0, 0));
}

}   // namespace

// book-begin: nest-shown
void FightShown::nest_lives(Stage& stage, Sounds& sounds, const FightView& v, const glm::mat4& nest, std::vector<FreeLamp>& wanted)
{
    if (!v.den || !v.nest) return;
    const Den& den = *v.den;
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto fract = [](double x) { return x - std::floor(x); };
    const auto place = [&](const vec3& p) { return vec3(nest * glm::vec4(p, 1)); };
    const auto shines = [&](const vec3& at, const vec3& light, float size) { effect_show(fx, {.look = Look::Dot, .place = at, .light = light, .size = size}); };
    const auto flicker = [&](double fast, double shift) { return static_cast<float>(0.84 + 0.11 * std::sin(now * fast + shift) + 0.05 * std::sin(now * fast * 2.7 + 3 * shift)); };
    const vec3 eye = vec3(v.eye - v.origin);
    const float power = nest_power(*v.nest);
    const bool alarm = v.nest->state == Nest::State::Alarm;

    // All that the reactor feeds is one thing, and there is another one that looks the same without its light.
    if (const char* wants = v.nest->dark_for > 0.7 ? "nest_dark" : "nest_lit"; lit_ != wants) {
        if (lights_) stage.remove(kNestLightsRun, lights_, true);
        lights_ = stage.spawn(kNestLightsRun, stage.mesh(wants), nest, true), lit_ = wants;
    }

    // Lamps on walls, so close that each stone throws a shadow; one of them has a loose contact. In the hall a few stand for all that burns there.
    for (size_t i = 0; i < den.lamps.size() && power > 0; ++i) {
        const float light = i == 7 && std::sin(now * 23) * std::sin(now * 7.1) > 0.35 ? 0.15f : 1.0f;
        wanted.push_back({.place = place(vec3(den.lamps[i])), .radius = 1.2f, .light = power * light * vec3(1, 0.62f, 0.32f) * 760.0f});
    }
    if (power > 0) {
        for (const auto& [at, light] : {std::pair{vec3(50, 88, -50), vec3(1, 0.60f, 0.30f) * 12000.0f}, {vec3(-130, -110, 76), vec3(1, 0.40f, 0.16f) * 9000.0f}, {vec3(128, -76, -130), vec3(1, 0.62f, 0.32f) * 5000.0f}, {vec3(-70, 50, -186), vec3(1, 0.50f, 0.22f) * 5500.0f}})
            wanted.push_back({.place = place(at), .radius = 4, .light = power * light});
        for (const glm::dvec3& at : den.bars) wanted.push_back({.place = place(vec3(at)), .radius = 2, .light = power * vec3(1, 0.30f, 0.42f) * (900 + 300 * static_cast<float>(std::exp(-6 * fract(now * 1.9))))});      // to the beat
    }
    for (const glm::dvec3& at : den.glows) wanted.push_back({.place = place(vec3(at)), .radius = 5, .light = vec3(0.10f, 0.85f, 0.95f) * 1300.0f});
    // Before the throat: what hangs on the thorns is lit from below, in red.
    wanted.push_back({.place = place({77, -50, 875}), .radius = 4, .light = vec3(1, 0.20f, 0.06f) * flicker(2.3, 1) * 7500.0f});

    // Somebody has seen something: red lights turn, on batteries of their own.
    if (alarm || v.nest->dark_for > 0)
        for (size_t i = 0; i < den.parks.size(); ++i) {
            const double a = now * 5.2 + 1.3 * static_cast<double>(i);
            const vec3 at = place(vec3(den.parks[i].at) + vec3(0, 11, 0)), to = glm::mat3(nest) * vec3(std::cos(a), -0.12f, std::sin(a));
            wanted.push_back({.place = at, .radius = 0.6f, .light = vec3(1, 0.07f, 0.03f) * 26000.0f, .ahead = to, .cone = 34, .edge = 14});
            shines(at, vec3(9, 0.5f, 0.2f) * (0.3f + std::max(0.0f, glm::dot(to, glm::normalize(eye - at)))), 2.4f);
        }

    // The reactor, wherever it hangs. Hit, it stutters; gone, there is only what is left of its cage, and that glows for a while.
    if (const Ship* core = world_find(v.now, v.nest->reactor)) {
        const float beats = flicker(9, 0) * (0.8f + 0.2f * static_cast<float>(std::sin(now * 1.7))) * (core->hull < 0.6f && std::sin(now * 31) + std::sin(now * 47) > 0.9 ? 0.25f : 1.0f);
        const vec3 at = vec3(core->place - v.origin), aside = glm::normalize(eye - at + vec3(0.1f, 0, 0));
        wanted.push_back({.place = at + 25.0f * aside, .radius = 4, .light = beats * vec3(0.25f, 0.55f, 1.2f) * 9000.0f});
        core_was_ = nest * glm::translate(glm::mat4(1), vec3(glm::inverse(glm::dmat3(glm::mat3(nest))) * (core->place - v.origin - glm::dvec3(place({0, 0, 0})))));
        if (core->hull < 0.75f && chance_share(chance_) < 9 * static_cast<double>(v.dt)) sparks(stage, core->place + 14.0 * glm::dvec3(any_way()), glm::dvec3(0), {6, 12, 26}, 5, 24, v);
    } else if (v.nest->dark_for > 0.12 && v.nest->reactor) {
        if (!core_dead_) core_dead_ = stage.spawn(kRemainsRun, stage.mesh("reactor_dead"), core_was_, true);
        const float cools = std::exp(-static_cast<float>(v.nest->dark_for) / 25);
        wanted.push_back({.place = vec3(core_was_[3]) + vec3(0, 4, 0), .radius = 3, .light = (0.15f + cools) * flicker(13, 2) * vec3(1, 0.30f, 0.06f) * 3500.0f});
    }

    // Sunlight, seen from the side: dust hangs in the shaft and in the hall behind it. As bright as the sun is there, and gone for whoever looks along it.
    const vec3 sun = glm::mat3(nest) * vec3(den.sun);
    const float along = std::abs(glm::dot(glm::normalize(eye - place({0, 0, 0}) + vec3(0.01f, 0, 0)), sun)), shown = 1 - glm::smoothstep(0.80f, 0.97f, along);
    for (int i = 0; i < 38 && shown > 0; ++i) {                 // soft lights in a row, so close that nobody can count them
        const vec3 at = place({0, 0, 0}) + (19.0f * static_cast<float>(i) - 215.0f) * sun;
        const float near = glm::smoothstep(15.0f, 110.0f, glm::distance(at, eye));                                  // whoever flies through it is in clear air
        shines(at, shown * near * (0.85f + 0.15f * flicker(0.5, 0.9 * i)) * vec3(0.062f, 0.056f, 0.046f), 62);
    }

    // Who has not flown out yet stands on a deck.
    int light = 0, heavy = 0;
    for (size_t i = static_cast<size_t>(v.nest->wave); i < v.nest->sends.size(); ++i) light += v.nest->sends[i].light, heavy += v.nest->sends[i].heavy;
    parked_.resize(std::max(parked_.size(), den.parks.size()));
    for (size_t i = 0; i < den.parks.size(); ++i) {
        const Den::Park& p = den.parks[i];
        const bool there = (p.heavy ? heavy : light)-- > 0;
        if (!there) {
            if (parked_[i]) stage.remove(kParkedRun, parked_[i], true), parked_[i] = {};
            continue;
        }
        if (!parked_[i]) parked_[i] = stage.spawn(kParkedRun, stage.mesh(p.heavy ? "marabou" : "skua"), nest * glm::rotate(glm::translate(glm::mat4(1), vec3(p.at)), p.turned + 3.14159265f, vec3(0, 1, 0)), true);
    }

    // Those who float about, each with a lamp on his helmet, and a boat that carries what has been stolen from one side to the other.
    const size_t all = den.goes.size() + den.cargo.size();
    for (size_t i = 0; i < all; ++i) {
        const bool boat = i >= den.goes.size();
        const Den::Walk& way = boat ? den.cargo[i - den.goes.size()] : den.goes[i];
        const double takes = 2 * glm::distance(way.from, way.to) / (boat ? 11 : alarm ? 7.5 : 4.5);
        const glm::mat4 at = nest * underway(way, fract(now / takes + 0.37 * static_cast<double>(i)), boat ? 0.0f : 1.0f);
        std::vector<Handle>& these = boat ? nest_boats_ : walkers_;
        const uint32_t run = boat ? kNestBoatsRun : kSpacersRun;
        if (const size_t own = boat ? i - den.goes.size() : i; these.size() <= own) these.push_back(stage.spawn(run, stage.mesh(boat ? "boat" : "spacer"), at, true));
        else stage.move(run, these[own], at);
        const vec3 head = vec3(at * glm::vec4(0, boat ? 0.6f : 0.95f, boat ? -8.0f : -0.25f, 1)), ahead = -glm::normalize(vec3(at[2]));
        if (const float away = glm::distance(head, eye); away < 420) {
            shines(head, vec3(3.4f, 3.1f, 2.6f) * (0.35f + 0.65f * std::max(0.0f, glm::dot(ahead, (eye - head) / std::max(away, 1.0f)))), boat ? 1.6f : 0.55f);
            wanted.push_back({.place = head + 0.4f * ahead, .radius = 0.12f, .light = vec3(1, 0.93f, 0.80f) * (boat ? 1500.0f : 260.0f), .ahead = ahead, .cone = 42, .edge = 18});
        }
    }

    // Somebody is always mending something.
    const double turn = now / 5.2;
    const auto which = static_cast<uint64_t>(turn);
    uint64_t own = which * 7919 + 17;
    if (!den.parks.empty())
        if (const Den::Park& mends = den.parks[chance_next(own) % den.parks.size()]; turn - std::floor(turn) < 0.3 + 0.5 * chance_share(own)) {
            uint64_t arc = static_cast<uint64_t>(now * 47) * 131 + 5;
            const float bright = 0.35f + 0.65f * static_cast<float>(chance_share(arc));
            const vec3 at = place(vec3(mends.at) + vec3(5, -1.5f, 4));
            shines(at, bright * vec3(20, 28, 42), 2.0f);
            wanted.push_back({.place = at, .radius = 0.4f, .light = bright * vec3(0.55f, 0.75f, 1.2f) * 900.0f});
            if (chance_share(chance_) < 14 * static_cast<double>(v.dt) && glm::distance(at, eye) < 600) sparks(stage, glm::dvec3(at) + v.origin, glm::dvec3(0), {16, 10, 4}, 3, 12, v);
        }
    // The way in: it winks at whoever comes, and nobody has asked for it.
    const float beat = std::exp(-6 * static_cast<float>(fract(now * 0.55)));
    shines(place({77, 42, 823}), (0.3f + 12 * beat) * vec3(1, 0.08f, 0.04f), 5);
    // The dish: a light on its hut, quicker while they call.
    if (const Ship* dish = world_find(v.now, v.nest->dish)) {
        const float calls = v.nest->call == Nest::Call::Sent ? 4.0f : 0.8f;
        const vec3 at = vec3(dish->place - v.origin) + 34.0f * glm::mat3_cast(glm::quat(dish->facing))[1];
        const float blinks = std::exp(-5 * static_cast<float>(fract(now * static_cast<double>(calls)))), away = glm::distance(at, eye);
        shines(at, (0.6f + 12 * blinks) * vec3(1, 0.12f, 0.06f), 5 + 0.011f * away);                 // as large for the eye from two kilometres as from close by
        // And a thread of red light that stands on it, to be seen over the edge of the rock. A radio beam has none, but nobody would find it.
        const vec3 up = glm::mat3_cast(glm::quat(dish->facing))[1];
        effect_show(fx, {.look = Look::Beam, .place = at, .other = at + 700.0f * up, .light = (0.35f + 0.9f * blinks) * vec3(1.6f, 0.16f, 0.08f), .size = 0.8f + 0.0016f * away});
        wanted.push_back({.place = at, .radius = 1, .light = vec3(1, 0.75f, 0.45f) * 5000.0f});
    }

    // Music from the bar, as one hears it through a wall and a helmet.
    if (!den.bars.empty()) {
        const SoundPlace from = {.at = place(vec3(den.bars[0]))};
        const float loud = power > 0.99f && glm::distance(from.at, eye) < 900 ? 1.5f : 0.0f;
        if (loud > 0 && !music_) music_ = sound_loop(sounds, "den_music", from, loud);
        else if (loud > 0) sound_change(sounds, music_, from, loud, 1);
        else if (music_) sound_stop(sounds, music_), music_ = {};
    }
}
// book-end: nest-shown
