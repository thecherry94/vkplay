#include "scenes/space/mine_shown.h"

#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using glm::dvec3;
using glm::vec3;

glm::mat4 hauler_at(int which, float part)
{
    // Each has a gap of its own between the spokes of the crown, so no two of them ever meet.
    const float gap = 0.3f + 1.0471976f * (static_cast<float>(which) + 0.5f);
    const vec3 out = {std::cos(gap), std::sin(gap), 0}, side = {-out.y, out.x, 0};
    const vec3 a = 150.0f * out + vec3(0, 0, 352), b = 105.0f * out + vec3(0, 0, 700), c = 380.0f * out + vec3(0, 0, 900), d = 2300.0f * out + 700.0f * side + vec3(0, 0, 1700);
    const float in = std::clamp(part / 0.44f, 0.0f, 1.0f), away = std::clamp((part - 0.56f) / 0.44f, 0.0f, 1.0f), turn = glm::smoothstep(0.43f, 0.57f, part);
    const float x = part < 0.5f ? 1 - in : away, t = x * x, u = 1 - t;                 // slower and slower, down to the ground
    const vec3 at = u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d;
    const vec3 outwards = glm::normalize(u * u * (b - a) + 2 * u * t * (c - b) + t * t * (d - c));
    const vec3 up = glm::normalize(out - outwards * glm::dot(out, outwards)), ahead = glm::normalize(glm::angleAxis(3.14159265f * turn, up) * -outwards), right = glm::cross(ahead, up);
    const float there = std::max(0.02f, std::min(1.0f, 25 * std::min(part, 1 - part)));      // it comes out of nowhere where nobody can see it
    return glm::mat4(glm::vec4(right * there, 0), glm::vec4(up * there, 0), glm::vec4(-ahead * there, 0), glm::vec4(at, 1));
}

MineTeam mine_team(int which, double seconds)
{
    // Below the spokes of the crown, so never in the way of a barge; and not where the conveyors are.
    const float angle = 0.3f + 1.0471976f * static_cast<float>(which + 1);
    const auto slow = [&](double period, double shift) { return static_cast<float>(std::sin(6.283185307 * (seconds / period + shift + 0.27 * which))); };
    const auto at = [](float a, float r, float z) { return vec3(r * std::cos(a), r * std::sin(a), z); };
    const vec3 ship = at(angle + 0.05f * slow(41, 0), 88 + 4 * slow(29, 0.4), 345 + 5 * slow(37, 0.1));
    const vec3 aims = at(angle + 0.20f * slow(53, 0.6), 205, 262 + 13 * slow(23, 0));                     // to and fro along the wall, a little higher and lower each time
    const vec3 catcher = at(angle + 0.04f * slow(47, 0.7), 128 + 3 * slow(31, 0.2), 412 + 4 * slow(43, 0));
    const auto looks = [](const vec3& from, const vec3& to) {
        const vec3 ahead = glm::normalize(to - from), right = glm::normalize(glm::cross(ahead, vec3(0, 0, 1))), up = glm::cross(right, ahead);
        return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(from, 1));
    };
    MineTeam team = {.miner = looks(ship, aims), .catcher = looks(catcher, at(angle, 165, 300)), .aims = aims};
    team.lamp = vec3(team.miner * glm::vec4(0, 0, -19.4f, 1)), team.mouth = vec3(team.catcher * glm::vec4(0, 0, -11, 1));
    return team;
}

// book-begin: teams
void FightShown::teams_work(Stage& stage, const FightView& v, const glm::mat4& mine, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto place = [&](const vec3& p) { return vec3(mine * glm::vec4(p, 1)); };
    const auto put = [&](std::vector<Handle>& all, size_t which, uint32_t run, const std::string& mesh, const glm::mat4& at) {
        if (which == all.size()) all.push_back(stage.spawn(run, stage.mesh(mesh), at, true));
        else stage.move(run, all[which], at);
    };
    // Where the light of a team meets the wall at some time: the rules know how far it is.
    const auto meets = [&](const MineTeam& t) {
        const dvec3 from = v.station->place + v.station->stands * dvec3(t.lamp), to = glm::normalize(v.station->stands * dvec3(t.aims - t.lamp));
        return t.lamp + static_cast<float>(ray_to_station(*v.station, from, to, 250, 0)) * glm::normalize(t.aims - t.lamp);
    };
    for (int i = 0; i < kMineTeams; ++i) {
        const MineTeam team = mine_team(i, now);
        put(miners_, static_cast<size_t>(i), kMinersRun, "miner", mine * team.miner);
        put(catchers_, static_cast<size_t>(i), kCatchersRun, "catcher", mine * team.catcher);
        const vec3 hit = meets(team), lamp = place(team.lamp), there = place(hit), back = glm::normalize(lamp - there);
        const float bright = 0.85f + 0.15f * static_cast<float>(std::sin(now * 61 + i) * std::sin(now * 37));
        effect_show(fx, {.look = Look::Beam, .place = lamp, .other = there, .light = bright * vec3(2.4f, 0.9f, 4.6f), .size = 0.55f});
        effect_show(fx, {.look = Look::Beam, .place = lamp, .other = there, .light = bright * vec3(5, 4, 7), .size = 0.16f});
        effect_show(fx, {.look = Look::Dot, .place = there + 1.5f * back, .light = bright * vec3(16, 9, 4), .size = 5});
        wanted.push_back({.place = there + 7.0f * back, .radius = 2, .light = bright * vec3(1, 0.56f, 0.30f) * 5500.0f});
        for (const float x : {-8.6f, 8.6f})                     // what boils off pushes the ship back, and it holds against that
            for (const float y : {-5.4f, 5.4f}) effect_show(fx, {.look = Look::Flame, .place = place(vec3(team.miner * glm::vec4(x, y, 9, 1))), .other = place(vec3(team.miner * glm::vec4(x, y, 13 + 2 * bright, 1))), .light = vec3(0.7f, 1.0f, 1.8f), .size = 1.0f});
        if (chance_share(chance_) < 10 * static_cast<double>(v.dt)) sparks(stage, dvec3(there) + v.origin, dvec3(back) * 14.0, {18, 8, 4}, 4, 20, v);
        if (chance_share(chance_) < 1.6 * static_cast<double>(v.dt))
            effect_add(fx, {.look = Look::Smoke, .place = there + 3.0f * back, .speed = 7.0f * back + 2.5f * any_way(), .light = {0.33f, 0.24f, 0.17f}, .size = 4, .grows = 4, .life = 7, .hides = 0.4f});

        // Pieces fly from where the light was when they broke off to the mouth. Each follows from its number and the clock, and nothing falls: there is no down.
        for (int k = 0; k < kChunksOfTeam; ++k) {
            const double life = 11, turn = now / life + (k + 0.21 * i) / kChunksOfTeam;
            uint64_t chance = static_cast<uint64_t>(turn) * 7919 + static_cast<uint64_t>(i * kChunksOfTeam + k) * 104729 + 1;
            const float part = static_cast<float>(turn - std::floor(turn));
            const vec3 from = meets(mine_team(i, now - part * life)), aside = vec3(chance_ball(chance)), axis = glm::normalize(vec3(chance_ball(chance)) + vec3(0.01f, 0, 0));
            const float share = static_cast<float>(chance_share(chance)), size = 0.5f + 1.9f * share * share * share;
            const vec3 at = glm::mix(from, team.mouth, part * (1.25f - 0.25f * part)) + std::sin(3.14159265f * part) * 13.0f * aside;
            const float shown = std::clamp(std::min(12 * part, 14 * (1 - part)), 0.02f, 1.0f);
            const glm::mat4 turned = glm::mat4_cast(glm::angleAxis(static_cast<float>(now) * (0.4f + share), axis));
            put(chunks_, static_cast<size_t>(i * kChunksOfTeam + k), kChunksRun, "rock_" + std::to_string((3 * k + i) % 20), glm::translate(glm::mat4(1), place(at)) * turned * glm::scale(glm::mat4(1), vec3(size * shown)));
        }
    }
}
// book-end: teams

void FightShown::mine_lives(Stage& stage, const FightView& v, const glm::mat4& mine, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    const auto fract = [](double x) { return static_cast<float>(x - std::floor(x)); };
    const auto place = [&](const vec3& p) { return vec3(mine * glm::vec4(p, 1)); };
    const auto shines = [&](const vec3& at, const vec3& light, float size) { effect_show(fx, {.look = Look::Dot, .place = at, .light = light, .size = size}); };
    const auto flicker = [&](double fast, double shift) { return static_cast<float>(0.8 + 0.13 * std::sin(now * fast + shift) + 0.07 * std::sin(now * fast * 2.7 + 3 * shift)); };
    const vec3 up = vec3(mine[2]);

    // The floodlights of the crown light the pit, and from its ground it glows. Their pictures are in the file; what comes and goes is not in the list of lamps, so a few large ones stand for all of it.
    for (int i = 0; i < 3; ++i) {
        const float a = 2.0943951f * static_cast<float>(i) + 0.8f;
        wanted.push_back({.place = place({110 * std::cos(a), 110 * std::sin(a), 400}), .radius = 5, .light = vec3(1, 0.66f, 0.34f) * 14000.0f});
    }
    const float glow = flicker(3.1, 0);
    wanted.push_back({.place = place({0, 45, kPitFloor + 42}), .radius = 6, .light = glow * vec3(1, 0.30f, 0.07f) * 15000.0f});
    shines(place({0, 0, kPitFloor + 14}), glow * vec3(3.2f, 0.9f, 0.18f), 60);
    if (chance_share(chance_) < 9 * static_cast<double>(v.dt)) {
        const dvec3 at = dvec3(place({24 * any_way().x, 24 * any_way().y, kPitFloor + 8})) + v.origin;
        sparks(stage, at, dvec3(up) * 26.0, {18, 7, 1.6f}, 5, 26, v);
        if (chance_share(chance_) < 0.25)
            effect_add(fx, {.look = Look::Smoke, .place = vec3(at - v.origin), .speed = 9.0f * up + 3.0f * any_way(), .light = {0.34f, 0.23f, 0.15f}, .size = 7, .grows = 5, .life = 7, .hides = 0.35f});
    }

    for (size_t i = 0; i < kGasBurns.size(); ++i) {
        const float burns = flicker(9 + static_cast<double>(i), 1.7 * static_cast<double>(i));
        const vec3 at = place(kGasBurns[i]);
        effect_show(fx, {.look = Look::Flame, .place = at, .other = at + up * (16 + 14 * burns), .light = burns * vec3(7, 2.6f, 0.6f), .size = 3.4f});
        if (i % 2) wanted.push_back({.place = at + 12.0f * up, .radius = 4, .light = burns * vec3(1, 0.45f, 0.12f) * 5000.0f});
    }
    teams_work(stage, v, mine, wanted);
    const float blink = std::exp(-5 * fract(now / 1.6));
    for (const vec3& p : kMineBlinks) shines(place(p), blink * vec3(14, 1.4f, 0.7f), 5);

    for (int i = 0; i < kHaulers; ++i) {
        const float part = fract(now / 150 + static_cast<double>(i) / kHaulers);
        const glm::mat4 at = mine * hauler_at(i, part);
        const auto which = static_cast<size_t>(i);
        if (which == boats_.size()) boats_.push_back(stage.spawn(kHaulersRun, stage.mesh("hauler"), at, true));
        else stage.move(kHaulersRun, boats_[which], at);
        const auto on_it = [&](const vec3& p) { return vec3(at * glm::vec4(p, 1)); };
        const float work = part < 0.40f ? 0.4f : part < 0.60f ? 0.1f : 1.0f;            // loaded it has to push
        for (const float x : {-4.2f, 4.2f}) effect_show(fx, {.look = Look::Flame, .place = on_it({x, 0, 21}), .other = on_it({x, 0, 23 + 22 * work}), .light = (0.8f + 2 * work) * vec3(1.7f, 0.95f, 0.45f), .size = 1.5f});
        if (fract(now / 1.1 + 0.31 * i) < 0.08f) shines(on_it({0, 4.6f, -15}), vec3(18, 9, 1.5f), 3);
    }
}
