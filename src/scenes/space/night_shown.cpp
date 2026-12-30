// The first night, as it is seen (game/story/night.h): two ships of 700 metres, the beam between them, what burns, and boats that leave.
#include "game/story/night.h"
#include "scenes/space/arrivals.h"
#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr vec3 kItsLight = {0.72f, 0.87f, 1.0f}, kEmber = {1.0f, 0.10f, 0.02f};       // of its lamps and thrusters, cold white; and a dull glow while it takes its power
constexpr vec3 kRed = {1.0f, 0.045f, 0.030f}, kHottest = {1.0f, 0.13f, 0.085f};      // its beam (Philipp, 2026-12-30: "can we make that huge ass laser red?"), and the thread in the middle of it
constexpr float kItsStern = 335;        // metres behind its middle
constexpr int kSpots = 9;               // on her left side, where it has cut her: they begin to burn one after the other
constexpr vec3 kBurns[kSpots] = {{-37, 8, -60}, {-36, -6, 40}, {-35, 14, 130}, {-31, 2, -170}, {-38, -12, -10}, {-20, 34, 90}, {-34, 6, 215}, {-26, -4, -250}, {-37, 12, 70}};

}   // namespace

void FightShown::night_show(Stage& stage, Sounds& sounds, const FightView& v, std::vector<FreeLamp>& wanted)
{
    const Night* n = v.night && v.night->on ? v.night : nullptr;
    const vec3 eye = vec3(v.eye - v.origin);
    Effects& fx = stage.effects();
    const auto pose = [&](const Ship& s) {
        const Ship* old = world_find(v.before, s.id);
        const dvec3 at = old && glm::distance(old->place, s.place) < 200 ? glm::mix(old->place, s.place, v.part) : s.place;
        const glm::quat facing = glm::quat(old ? glm::normalize(glm::slerp(old->facing, s.facing, v.part)) : s.facing);
        return glm::translate(glm::mat4(1), vec3(at - v.origin)) * glm::mat4_cast(facing);
    };
    const Ship* const giants[2] = {n ? world_find(v.now, n->meridian) : nullptr, n ? world_find(v.now, n->stranger) : nullptr};
    glm::mat4 at[2] = {glm::mat4(1), glm::mat4(1)}, squeezed = glm::mat4(1);
    float falls = 1e9f;                     // seconds since the black one has begun to come
    bool hides = false;
    for (int i = 0; i < 2; ++i) {
        const Handle mesh = giants[i] ? body(i ? "stranger" : "meridian") : Handle{};
        if (giants[i]) at[i] = pose(*giants[i]);
        if (i == 1 && giants[1]) {                          // the black one comes out of its tear
            falls = n->beat == Night::Beat::FallsOut ? static_cast<float>(n->since) : 1e9f;
            tear_shows(stage, sounds, v, at[1], kItsStern, falls, wanted);
            if (const float out = tear_look(falls).out; out < 1) squeezed = at[1] * tear_squeezes(std::max(out, 1e-3f), kItsStern) * glm::inverse(at[1]), at[1] = squeezed * at[1], hides = out <= 0;
        }
        if (!mesh || (i == 1 && hides)) {
            if (giants_[i]) stage.remove(kStationRun, giants_[i], true), giants_[i] = {};
        } else if (!giants_[i]) giants_[i] = stage.spawn(kStationRun, mesh, at[i], true);
        else stage.move(kStationRun, giants_[i], at[i]);
    }
    std::set<uint32_t> there;
    for (const Ship& s : v.now.ships) {
        if ((s.kind != ShipKind::GreatMouth && s.kind != ShipKind::Shielder) || hides) continue;
        there.insert(s.id);
        const uint32_t run = s.kind == ShipKind::GreatMouth ? kMouthRun : kShielderRun;
        LaneThing& thing = on_giant_[s.id];
        const glm::mat4 here = squeezed * pose(s);
        if (!thing.is) thing.run = run, thing.is = stage.spawn(run, stage.mesh(s.kind == ShipKind::GreatMouth ? "great_mouth" : "shielder"), here, true);
        else stage.move(run, thing.is, here);
    }
    std::erase_if(on_giant_, [&](const auto& t) { return !there.contains(t.first) && (stage.remove(t.second.run, t.second.is, true), true); });

    const float clock = static_cast<float>(static_cast<double>(v.now.step % 1200000) * kStep);
    // Lights of her own: the mouth for boats, the tower, her engines. She is whole and lit until she goes.
    if (giants[0] && giants_[0]) {
        const Ship& she = *giants[0];
        const bool lives = she.dying <= 0;
        const auto to = [&](const vec3& p) { return vec3(at[0] * glm::vec4(p, 1)); };
        const glm::quat stands = glm::quat_cast(at[0]);
        const float power = lives ? 1.0f : glm::fract(7.3f * clock) < 0.4f ? 0.3f : 0.0f;
        for (const float side : {-1.0f, 1.0f}) {
            for (const float z : {-34.0f, 4.0f, 40.0f}) wanted.push_back({.place = to({side * 34, 6, z}), .radius = 1.6f, .light = power * vec3(1, 0.82f, 0.58f) * 2600.0f});
            for (const float y : {15.5f, -15.5f}) engine_burns(fx, to({side * 66, y, 355}), stands, 9.0f, 0.55f * power, vec3(0.35f, 0.75f, 1.9f), eye, v.right, false, 0.7f);
            wanted.push_back({.place = to({side * 66, 0, 372}), .radius = 8, .light = power * vec3(0.3f, 0.62f, 1) * 9000.0f});
        }
        engine_burns(fx, to({0, 1.5f, 343}), stands, 13.5f, 0.55f * power, vec3(0.35f, 0.75f, 1.9f), eye, v.right, false, 0.8f);
        for (const float z : {-262.0f, -150.0f, 150.0f, 240.0f}) wanted.push_back({.place = to({0, 46, z}), .radius = 1.0f, .light = power * vec3(0.85f, 0.92f, 1) * 1500.0f, .ahead = -vec3(at[0][1]), .cone = 62});
        // Where she has been cut she burns: a spot more for each tenth that she has lost.
        const float hurts = lives ? 1 - she.hull : 1.0f;
        for (int i = 0; i < kSpots; ++i) {
            const float strong = glm::clamp((hurts - 0.10f * static_cast<float>(i)) * 6, 0.0f, 1.0f);
            if (strong <= 0) break;
            const vec3 spot = to(kBurns[i]), out = glm::normalize(vec3(at[0] * glm::vec4(kBurns[i].x, 0.6f * kBurns[i].y, 0, 0)));
            wanted.push_back({.place = spot + 9.0f * out, .radius = 5, .light = strong * (0.75f + 0.25f * std::sin(17 * clock + 2.1f * static_cast<float>(i))) * vec3(1, 0.42f, 0.12f) * 14000.0f});
            float& wait = burns_[static_cast<size_t>(i)];
            if ((wait -= v.dt) > 0) continue;
            wait = 0.09f;
            const vec3 any = any_way();
            effect_add(fx, {.look = Look::Fire, .place = spot + 5.0f * any, .speed = vec3(she.speed) + 14.0f * out + 5.0f * any_way(), .light = strong * vec3(7.0f, 5.4f, 4.0f), .size = 7, .grows = 11, .life = 1.5f});
            effect_add(fx, {.look = Look::Smoke, .place = spot + 6.0f * any_way(), .speed = vec3(she.speed) + 16.0f * out + 6.0f * any_way(), .light = {0.09f, 0.08f, 0.078f}, .size = 9, .grows = 14, .life = 5.0f, .hides = 0.55f});
            if (any.x > 0.6f) sparks(stage, dvec3(spot) + v.origin, she.speed, {26, 14, 5}, 6, 40, v);
        }
        // Her boats, out of both mouths, one after the other, each with a lamp that blinks.
        const double since = n->beat == Night::Beat::Boats && n->saved ? n->since - 9 : n->beat > Night::Beat::Boats && n->saved ? n->since + 61 : -1;
        for (size_t i = 0; i < boats_out_.size(); ++i) {
            const double t = since - 2.6 * static_cast<double>(i);
            if (t < 0 || t > 90) {
                if (boats_out_[i]) stage.remove(kBoatsRun, boats_out_[i], true), boats_out_[i] = {};
                continue;
            }
            const float side = i % 2 ? 1.0f : -1.0f, z = -40.0f + 14.0f * static_cast<float>(i % 7), far = static_cast<float>(4 * t + 0.55 * t * t);
            const vec3 place = to({side * (36 + far), -4 - 0.12f * far, z + 0.55f * far});
            const glm::mat4 boat = glm::translate(glm::mat4(1), place) * glm::mat4_cast(stands * glm::angleAxis(-side * 1.95f, vec3(0, 1, 0)));
            if (!boats_out_[i]) boats_out_[i] = stage.spawn(kBoatsRun, stage.mesh("boat"), boat, true);
            else stage.move(kBoatsRun, boats_out_[i], boat);
            engine_burns(fx, vec3(boat * glm::vec4(0, 0, 6, 1)), glm::quat_cast(boat), 0.8f, 0.9f, vec3(0.35f, 0.75f, 1.9f), eye, v.right, false, 0.4f);
            if (glm::fract(clock * 1.1f + 0.37f * static_cast<float>(i)) < 0.12f) effect_show(fx, {.look = Look::Dot, .place = place + vec3(0, 2, 0), .light = vec3(14, 11, 7), .size = 2.4f});
        }
    } else for (Handle& b : boats_out_) if (b) stage.remove(kBoatsRun, b, true), b = {};

    // book-begin: great-beam-shown
    if (giants[1] && giants_[1] && tear_look(falls).out >= 0.97f) {
        const GreatBeam& b = n->beam;
        const GreatNumbers& g = v.great;
        const auto to = [&](const vec3& p) { return vec3(at[1] * glm::vec4(p, 1)); };
        const glm::quat stands = glm::quat_cast(at[1]);
        for (const float side : {-1.0f, 1.0f}) engine_burns(fx, to({side * 13, 0.5f, 329}), stands, 6.0f, 0.5f, 1.4f * kItsLight, eye, v.right, false, 1.0f);
        // Its thrusters: at bow and stern, on all four sides. Each burns as hard as it helps with what is to be done now, so one sees it begin to turn, and brake before it is there.
        for (const float z : {-205.0f, 285.0f})
            for (const vec3& out : {vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0)}) {
                const vec3 at_ = vec3(out.x * 44, out.y * 34 + 4, z), arm = glm::cross(at_, -out) / 285.0f;
                const float work = glm::clamp(1.25f * glm::dot(arm, n->turns) + 0.8f * glm::dot(-out, n->pushes), 0.0f, 1.0f) - 0.04f;
                if (work <= 0) continue;
                for (const float beside : {-9.0f, 9.0f}) {
                    const vec3 nozzle = to(at_ + vec3(0, 0, beside)), way_out = glm::normalize(vec3(at[1] * glm::vec4(out, 0)));
                    const float flickers = 0.9f + 0.1f * std::sin(43 * clock + beside + z);
                    // Cold gas, not fire: a short cone that widens at once and is gone (Philipp: "The thruster effects are too strong [...] They shoot out like pillars").
                    effect_show(fx, {.look = Look::Flame, .place = nozzle, .other = nozzle + way_out * (8 + 24 * work * flickers), .light = (0.12f + 0.55f * work) * kItsLight, .size = 2.0f + 2.2f * work});
                    if (chance_share(chance_) < static_cast<double>(v.dt) * 26 * static_cast<double>(work)) effect_add(fx, {.look = Look::Smoke, .place = nozzle + 5.0f * way_out, .speed = vec3(giants[1]->speed) + (52.0f + 40.0f * work) * way_out + 9.0f * any_way(), .light = {0.30f, 0.34f, 0.40f}, .size = 3.0f, .grows = 30, .life = 0.9f, .hides = 0.11f * work});
                }
                wanted.push_back({.place = to(at_ + 22.0f * out), .radius = 4, .light = work * kItsLight * 4000.0f});
            }
        const bool can = b.state != GreatBeam::State::Broken;
        const float t = static_cast<float>(b.since), loads = b.state == GreatBeam::State::Warns ? 0.45f * t / g.warns : b.state == GreatBeam::State::Glows ? 0.45f + 0.55f * t / g.glows : b.state == GreatBeam::State::Burns ? 1.0f : 0.0f;
        const vec3 mouth = to({0, 0, -112}), way = vec3(b.way), hot = glm::mix(kEmber, kRed, glm::smoothstep(0.55f, 1.0f, loads));        // what it takes glows like coal, and turns red before it burns
        // Its shield: two generators feed it, and one sees how. With one of them it flickers, without both there is nothing before the mouth.
        int feeds = 0;
        for (const uint32_t id : n->shielders) {
            const Ship* s = world_find(v.now, id);
            if (!s || s->hull <= 0) continue;
            ++feeds;
            const vec3 core = to(vec3(s->mount) + vec3(0, 7.4f, 0));
            wanted.push_back({.place = core + 9.0f * glm::normalize(vec3(at[1][1])), .radius = 2.5f, .light = kItsLight * 5200.0f});
            effect_show(fx, {.look = Look::Dot, .place = core, .light = 0.9f * kItsLight, .size = 13});
            effect_show(fx, {.look = Look::Beam, .place = core, .other = mouth, .light = (0.55f + 0.25f * std::sin(23 * clock + static_cast<float>(id))) * kItsLight, .size = 0.9f});
        }
        if (feeds > 0 && (feeds > 1 || glm::fract(5.3f * clock) + 0.4f * glm::fract(17.1f * clock) > 0.55f)) {
            effect_show(fx, {.look = Look::Dot, .place = mouth - 6.0f * vec3(at[1][2]), .light = 0.16f * kItsLight, .size = 26});
            effect_show(fx, {.look = Look::Disc, .place = mouth - 6.0f * vec3(at[1][2]), .light = 0.030f * kItsLight, .size = 17});
        }
        // Its power runs along the inner sides of the prongs to the mouth, faster and faster.
        // Even when it rests it glows a little, or nobody would see what he flies at: along the prongs, over its back, and before each generator.
        for (const float side : {-1.0f, 1.0f}) {
            for (const float z : {-300.0f, -210.0f, -130.0f}) wanted.push_back({.place = to({side * 8, 3, z}), .radius = 2, .light = (can ? 1.0f : 0.25f) * kItsLight * 2600.0f});
            wanted.push_back({.place = to({side * 31, 46, -176}), .radius = 1.5f, .light = kItsLight * 2200.0f + vec3(260)});
            wanted.push_back({.place = to({side * 96, 26, 60}), .radius = 3, .light = kItsLight * 5200.0f});
        }
        for (const float z : {-20.0f, 110.0f, 240.0f}) wanted.push_back({.place = to({0, 74, z}), .radius = 3, .light = kItsLight * 4200.0f + vec3(300)});
        if (can && loads > 0)
            for (int i = 0; i < 6; ++i) {
                const float z = -330.0f + 215.0f * glm::fract(static_cast<float>(i) / 6 + great_runs_);
                for (const float side : {-1.0f, 1.0f}) wanted.push_back({.place = to({side * 13, 0, z}), .radius = 2, .light = loads * loads * hot * 9000.0f});
            }
        great_runs_ = glm::fract(great_runs_ + v.dt * (0.25f + 1.6f * loads));
        wanted.push_back({.place = mouth, .radius = 6, .light = (can ? 0.03f + loads * loads : 0.0f) * hot * 60000.0f});
        if (can && loads > 0) {
            const float grows = 3 + 11 * loads * loads;
            effect_show(fx, {.look = Look::Flash, .place = mouth, .light = 6.0f * loads * glm::mix(hot, kHottest, 0.6f * loads), .size = grows});
            effect_show(fx, {.look = Look::Dot, .place = mouth, .light = 0.5f * loads * hot, .size = 5 * grows});
            if (loads > 0.5f) effect_show(fx, {.look = Look::Glare, .place = mouth, .light = 1.6f * loads * hot, .size = 0.20f + 0.35f * loads});
        }
        // Before it burns one sees where: a thread, thin enough to look through.
        if (b.state == GreatBeam::State::Glows) effect_show(fx, {.look = Look::Beam, .place = mouth, .other = mouth + way * g.reach, .light = (0.25f + 0.55f * loads) * hot, .size = 0.7f});
        if (b.state == GreatBeam::State::Burns && b.length > 0) {
            const float on = std::min(1.0f, 8 * t) * glm::clamp(5 * std::max(g.burns - t, b.through > 0 ? static_cast<float>(kShootsOn - b.through) : 0.0f), 0.0f, 1.0f), beats = 0.88f + 0.12f * std::sin(71 * clock);
            const vec3 end = mouth + way * static_cast<float>(b.length), white = kHottest;
            for (const auto& [wide, bright, light] : {std::tuple{0.34f, 15.0f, white}, {0.95f, 7.0f, kRed}, {2.6f, 0.85f, kRed}, {7.0f, 0.10f, kRed}})
                effect_show(fx, {.look = Look::Beam, .place = mouth, .other = end, .light = on * beats * bright * light, .size = wide * g.radius});
            // Lamps along it, close to the eye: it lights whatever it passes.
            const float close = glm::clamp(glm::dot(eye - mouth, way), 0.0f, static_cast<float>(b.length));
            for (const float off : {-420.0f, -140.0f, 140.0f, 420.0f})
                if (const float along = close + off; along > 0 && along < static_cast<float>(b.length)) wanted.push_back({.place = mouth + way * along, .radius = 9, .light = on * kRed * 150000.0f});
            if (b.through <= 0 && b.length < static_cast<double>(g.reach) - 1) {
                effect_show(fx, {.look = Look::Flash, .place = end, .light = on * 11.0f * white, .size = 46});
                effect_show(fx, {.look = Look::Glare, .place = end, .light = on * 2.2f * white, .size = 0.5f});
                wanted.push_back({.place = end - 26.0f * way, .radius = 10, .light = on * vec3(1, 0.16f, 0.09f) * 420000.0f});
                sparks(stage, dvec3(end) + v.origin, dvec3(-40.0f * way), {30, 18, 12}, 14, 130, v);
                if (chance_share(chance_) < 0.35) effect_add(fx, {.look = Look::Fire, .place = end + 5.0f * any_way(), .speed = -45.0f * way + 24.0f * any_way(), .light = vec3(9, 6.0f, 4.6f), .size = 5, .grows = 15, .life = 0.7f});
            }
            const float near_ = std::min(glm::distance(eye, mouth + way * close), glm::distance(eye, end));
            shakes = std::max(shakes, 0.55f * on * (1 - glm::smoothstep(150.0f, 3200.0f, near_)));
        }
        if (!can) {                                             // its wound: it stays dark there, and burns
            float& wait = burns_[kSpots];
            wanted.push_back({.place = mouth, .radius = 6, .light = (0.7f + 0.3f * std::sin(13 * clock)) * vec3(1, 0.4f, 0.14f) * 16000.0f});
            if ((wait -= v.dt) <= 0) wait = 0.08f, effect_add(fx, {.look = Look::Fire, .place = mouth + 8.0f * any_way(), .speed = vec3(giants[1]->speed) + 12.0f * any_way(), .light = vec3(7, 5, 4), .size = 7, .grows = 12, .life = 1.4f});
        }
        // What one hears of it: a hum that climbs for as long as it loads, and then all of it.
        if (b.state != great_was_) {
            if (b.state == GreatBeam::State::Warns) sound_play(sounds, "great_loads", {.own = true}, 0.55f);
            if (b.state == GreatBeam::State::Burns) sound_play(sounds, "great", {.own = true}, 0.95f);
            if (b.state == GreatBeam::State::Broken) sound_play(sounds, "power_down", {.own = true}, 0.9f, 0.6f);
            great_was_ = b.state;
        }
    } else great_was_ = GreatBeam::State::Rests;
    // book-end: great-beam-shown
}
