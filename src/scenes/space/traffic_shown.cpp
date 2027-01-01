// What of the life around a station is seen: the smaller stations with their light, the rings of the highway, and every craft that is under way, whether it is a real ship (game/life/traffic.h) or not.
#include "scenes/space/fight_shown.h"

#include "game/life/docking.h"
#include "game/life/traffic.h"
#include "scenes/space/place_loader.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <span>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr double kSeen = 24000;                 // metres: farther away nothing of a craft is drawn
constexpr vec3 kWarm = {1.0f, 0.62f, 0.30f}, kBlue = {0.35f, 0.65f, 1.3f}, kWhite = {1.0f, 0.92f, 0.80f}, kGreen = {0.35f, 1.0f, 0.45f};

struct Look3 {                                  // of a craft, in its own space: the ends of its engines, and how wide they are
    const char* mesh;
    std::array<vec3, 4> at;
    int count;
    float wide;
    vec3 light;
};
const Look3 kLooks[kTrades] = {
    {"boat", {{{-4.3f, -0.3f, 4.4f}, {4.3f, -0.3f, 4.4f}}}, 2, 0.7f, {0.5f, 0.8f, 1.5f}},
    {"courier", {{{-4.6f, 0.1f, 9.6f}, {4.6f, 0.1f, 9.6f}}}, 2, 0.9f, {0.4f, 0.8f, 1.9f}},
    {"hauler_craft", {{{-3.1f, 0.2f, 23.6f}, {3.1f, 0.2f, 23.6f}}}, 2, 1.4f, {1.7f, 0.95f, 0.45f}},
    {"freighter_craft", {{{-8, -4.4f, 74}, {8, -4.4f, 74}, {-8, 4.4f, 74}, {8, 4.4f, 74}}}, 4, 2.4f, {0.5f, 0.8f, 1.6f}},
    {"tanker", {{{-5.6f, -2.2f, 54.6f}, {5.6f, -2.2f, 54.6f}, {0, 3, 54.6f}}}, 3, 2.2f, {0.5f, 0.8f, 1.6f}},
    {"digger", {{{-3.4f, -0.4f, 14.4f}, {3.4f, -0.4f, 14.4f}}}, 2, 1.3f, {1.9f, 0.9f, 0.35f}},
    {"liner", {{{-21, -1.2f, 43}, {21, -1.2f, 43}, {0, 0, 74}}}, 3, 3.4f, {0.55f, 0.8f, 1.4f}},
    {"cutter", {{{-1.9f, -0.1f, 8.4f}, {1.9f, -0.1f, 8.4f}}}, 2, 0.8f, {0.3f, 0.6f, 2.0f}},
    {"ferry", {{{-6.2f, -1.6f, 28.4f}, {6.2f, -1.6f, 28.4f}}}, 2, 1.7f, {0.6f, 0.85f, 1.4f}},
    {"yacht", {{{-1.0f, -0.1f, 12.4f}, {1.0f, -0.1f, 12.4f}}}, 2, 0.8f, {0.65f, 0.95f, 1.6f}},
    {"osprey_armed", {{{-21.5f, 0, 69}, {21.5f, 0, 69}, {0, 0.4f, 62}}}, 3, 3.6f, {0.3f, 0.6f, 2.0f}},
};

struct StationLamp {
    const char* file;
    vec3 at;
    float radius;
    vec3 light;                                 // watts per steradian, by colour
};
const StationLamp kStationLamps[] = {
    {"wren", {0, 40, 60}, 4, kWhite * 9000.0f},      {"wren", {0, -40, -60}, 4, kWarm * 9000.0f},    {"wren", {60, 90, 0}, 4, kWhite * 8000.0f},      {"wren", {-60, -110, 0}, 4, kGreen * 6000.0f},
    {"dipper", {-95, 74, 0}, 9, vec3(1, 0.30f, 0.06f) * 26000.0f}, {"dipper", {0, 74, 0}, 9, vec3(1, 0.30f, 0.06f) * 26000.0f}, {"dipper", {95, 74, 0}, 9, vec3(1, 0.30f, 0.06f) * 26000.0f}, {"dipper", {0, -76, 60}, 4, kWarm * 11000.0f},
    {"plover", {0, 60, 60}, 5, kWhite * 9000.0f},    {"plover", {128, 34, 0}, 5, kGreen * 9000.0f},  {"plover", {-128, 34, 0}, 5, kGreen * 9000.0f},  {"plover", {0, -50, -60}, 5, kWarm * 8000.0f},
    {"siskin", {43, 60, 43}, 5, kWarm * 12000.0f},   {"siskin", {-43, 60, -43}, 5, kWarm * 12000.0f}, {"siskin", {43, -60, -43}, 5, kWarm * 9000.0f},  {"siskin", {-43, -60, 43}, 5, kWarm * 9000.0f},
    {"rook", {0, 90, 40}, 4, kBlue * 10000.0f},      {"rook", {70, 50, -50}, 4, kWhite * 8000.0f},   {"rook", {-70, 50, -50}, 4, kWhite * 8000.0f},   {"rook", {0, -60, 0}, 4, kBlue * 8000.0f},
    {"swift", {0, 170, 0}, 9, kWhite * 60000.0f},    {"swift", {0, -70, 60}, 4, kWarm * 8000.0f},   {"swift", {60, -100, -40}, 4, kWarm * 8000.0f},
    {"linnet", {0, 40, 60}, 5, vec3(0.9f, 0.75f, 0.85f) * 9000.0f}, {"linnet", {60, 40, -40}, 5, vec3(0.9f, 0.75f, 0.85f) * 9000.0f}, {"linnet", {0, -90, 60}, 5, kGreen * 1800.0f}, {"linnet", {-60, -90, -40}, 5, kWarm * 6000.0f},
    {"quay", {-86, 26, -51}, 1.5f, kWhite * 2600.0f}, {"quay", {-14, 26, -51}, 1.5f, kWhite * 2600.0f}, {"quay", {78, 26, -51}, 1.5f, kWhite * 2600.0f}, {"quay", {-57.4f, 31.2f, 115.0f}, 3, kWhite * 17000.0f}, {"quay", {57.4f, 31.2f, 115.0f}, 3, kWhite * 17000.0f},
    {"heron", {40, 62, -50}, 5, kWarm * 12000.0f},   {"heron", {-40, 62, 55}, 5, kWarm * 12000.0f},  {"heron", {40, 62, 135}, 5, kWarm * 9000.0f},    {"heron", {-40, 62, -190}, 5, kWarm * 9000.0f},
};

glm::mat4 along(const vec3& at, const vec3& ahead)      // looks along its own -Z
{
    const vec3 right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.95f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(at, 1));
}
constexpr double kTownTurns = 0.17;             // radians a second: the town in the harbour, 138 metres from its axis
constexpr size_t kRingEach = 8;                 // pieces of a tube

}   // namespace

// The way into a berth: rings of light, through which a brighter one runs towards the pad.
void FightShown::docking_shows(Stage& stage, const FightView& v)
{
    const Docking* d = v.docking;
    if (!d || (d->state != Docking::State::ByHand && d->state != Docking::State::Automatic) || d->way.size() < 3 || !v.system) return;
    const dvec3 middle = v.system->places[v.traffic->place].place;
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    double gone = 0;
    for (size_t i = 0; i + 2 < d->way.size(); ++i) {
        const dvec3 a = d->way[i], way = d->way[i + 1] - a;
        const double length = glm::length(way);
        for (double s = std::ceil(gone / 70) * 70 - gone; s < length; s += 70) {
            const glm::mat4 ring = along(vec3(middle + a + way * (s / length) - v.origin), vec3(way / length));
            const double turn = (gone + s) / 900 - now * 0.7, part = turn - std::floor(turn);
            const float away = static_cast<float>(glm::distance(middle + a + way * (s / length), v.eye)), bright = (0.5f + 3.0f * std::exp(-5.0f * static_cast<float>(1 - part))) * glm::smoothstep(8.0f, 40.0f, away);
            for (int k = 0; k < 8; ++k) {
                const float t = 0.7853982f * (static_cast<float>(k) + 0.5f);
                effect_show(stage.effects(), {.look = Look::Dot, .place = vec3(ring * glm::vec4(17 * std::cos(t), 13 * std::sin(t), 0, 1)), .light = bright * vec3(0.4f, 2.4f, 0.9f), .size = std::max(0.7f, 0.0016f * away)});
            }
        }
        gone += length;
    }
}

// The hall before Kestrel: its light, and the curtain of force before its mouth, which is 190 by 100 metres and 563 metres from the wall at its end (tools/space/harbour.py).
// book-begin: harbour-shown
void FightShown::harbour_shows(Stage& stage, const FightView& v, const Station& h, std::vector<FreeLamp>& wanted)
{
    const double away = glm::distance(h.place, v.eye);
    if (away > 12000) return;
    const glm::mat4 stands = station_matrix(h, v.origin, {1, 0});
    const auto at = [&](const vec3& p) { return vec3(stands * glm::vec4(p, 1)); };
    // book-begin: hall-light
    // What one sees shining has to light what lies beside it. Everything here stands where the model has a strip or a lamp; no ray finds those by itself, for they arrived with the station.
    const auto round = [&](float degrees, float r, float z) { return at({r * std::cos(glm::radians(degrees)), r * std::sin(glm::radians(degrees)), z}); };
    const auto lamp = [&](const vec3& place, float radius, const vec3& light) { wanted.push_back({.place = place, .radius = radius, .light = light}); };
    for (const float turn : {20.0f, 160.0f, 200.0f, 340.0f})
        for (int k = 0; k < 7; ++k) lamp(round(turn, 124, 200 + 54 * static_cast<float>(k)), 3, vec3(0.72f, 0.86f, 1.0f) * 330.0f);
    // Close over each pad a lamp of its own, so that ships stand in a pool of light and it is dark between them.
    int number = 0;
    for (const float z : {222.0f, 306.0f, 390.0f, 474.0f})
        for (const float turn : {320.0f, 0.0f, 40.0f, 140.0f, 180.0f, 220.0f}) lamp(round(turn, 114, z), 0.8f, (++number % 3 ? vec3(0.80f, 0.90f, 1.0f) : vec3(1, 0.74f, 0.46f)) * 1500.0f);
    lamp(round(270, 114, 250), 0.8f, vec3(0.80f, 0.90f, 1.0f) * 1500.0f);
    for (int k = 0; k < 6; ++k) lamp(round(30 + 60 * static_cast<float>(k), 92, 101), 7, kWarm * 420.0f);
    wanted.push_back({.place = at({0, 0, 30}), .radius = 8, .light = kWarm * 800.0f});
    // book-end: hall-light
    // And outside.
    for (const float x : {-1.0f, 1.0f}) {
        for (const float y : {-1.0f, 1.0f}) wanted.push_back({.place = at({x * 138, y * 138, 180}), .radius = 5, .light = vec3(0.9f, 0.75f, 0.85f) * 5200.0f});
        wanted.push_back({.place = at({x * 215, 90, 300}), .radius = 5, .light = kWhite * 9000.0f}), wanted.push_back({.place = at({x * 60, 70, 600}), .radius = 4, .light = kWhite * 5000.0f});
    }
    // book-begin: hall-haze
    // There is air in here, and dust in the air. The renderer's fog fills the drum and ends at the curtain, so each lamp has its beam, ships throw shadows into it, and what is far away lies behind more of it.
    constexpr float kEnds = 563, kDeep = -20;
    if (away < 6000 && town_) air_ = true,                              // town_: the drum has come as well, or haze would hang in space
        stage.air(at({0, 0, (kEnds + kDeep) / 2}), 141, vec3(stands * glm::vec4(0, 0, 1, 0)), (kEnds - kDeep) / 2, 0.0008f, 0.35f);
    // book-end: hall-haze
    if (town_) {
        const double turned = std::fmod((static_cast<double>(v.now.step) + v.part) * kStep * kTownTurns, 6.283185307179586);
        stage.move(kStationRun, town_, stands * glm::rotate(glm::mat4(1), static_cast<float>(turned), vec3(0, 0, 1)));
    }

    constexpr float kMouth = 563, kWide = 95, kHigh = 50;
    const float clock = static_cast<float>(std::fmod((static_cast<double>(v.now.step) + v.part) * kStep, 3600.0)) + 1;
    // Force is only seen from a distance. Before it cleared for whoever comes close, one flew through a white flash into the hall: the mean of the picture rose to 0.79, and fell to 0.22 within one frame.
    const dvec3 eye_in = glm::transpose(h.stands) * (v.eye - h.place);
    const float to_curtain = static_cast<float>(glm::length(dvec3(std::max(std::abs(eye_in.x) - kWide, 0.0), std::max(std::abs(eye_in.y) - kHigh, 0.0), eye_in.z - kMouth)));
    const vec3 normal = vec3(stands * glm::vec4(0, 0, 1, 0)), light = 0.6f * glm::smoothstep(-15.0f, 330.0f, to_curtain) * vec3(0.35f, 1.3f, 3.6f);
    const auto net = [&](const vec3& middle, float half_x, float half_y, float radius, const vec3& glows) {
        EffectPatch p;
        p.radius = radius, p.light = glows;
        for (uint32_t i = 0; i < kPatchSide * kPatchSide; ++i) {
            const float x = middle.x + half_x * (2 * static_cast<float>(i % kPatchSide) / (kPatchSide - 1) - 1), y = middle.y + half_y * (2 * static_cast<float>(i / kPatchSide) / (kPatchSide - 1) - 1);
            p.corners[i] = {.place = at({x, y, kMouth}), .normal = normal, .cell = {x, y}};
        }
        return p;
    };
    EffectPatch curtain = net({0, 0, 0}, kWide, kHigh, 7, light);
    curtain.curtain = clock;
    effect_show(stage.effects(), curtain);
    // Whoever flies through is seen as a ring that runs away from him.
    const auto passes = [&](uint32_t id, const dvec3& place) {
        const dvec3 own = glm::transpose(h.stands) * (place - h.place);
        const float z = static_cast<float>(own.z) - kMouth;
        const auto was = before_mouth_.find(id);
        if (was != before_mouth_.end() && (was->second < 0) != (z < 0) && std::abs(own.x) < kWide && std::abs(own.y) < kHigh) ripples_[id] = 0, ripple_at_[id] = vec3(own);
        before_mouth_[id] = z;
    };
    if (away < 5000) {
        for (const Ship& s : v.now.ships) if (flies(s.kind)) passes(s.id, s.place);
        if (v.traffic && v.traffic->life) {
            const Life& life = *v.traffic->life;
            const dvec3 middle = v.system->places[v.traffic->place].place;
            for (const Craft& c : life.craft)
                if (life.posts[c.from].kind == Post::Kind::Port || life.posts[c.to].kind == Post::Kind::Port) passes(1000000 + c.id, middle + craft_at(life, c, (static_cast<double>(v.now.step) - 2 + v.part) * kStep).at);
        }
    }
    int shown = 0;
    for (auto& [id, since] : ripples_) {
        since += v.dt;
        const float part = since / 1.5f;
        if (part >= 1 || ++shown > 10) continue;
        EffectPatch r = net(ripple_at_[id], 38, 38, 38, light * (0.9f * (1 - part) * (1 - part)));
        for (auto& c : r.corners) {                             // not beyond the frame
            const vec3 own = vec3(glm::inverse(stands) * glm::vec4(c.place, 1));
            c.place = at({std::clamp(own.x, -kWide, kWide), std::clamp(own.y, -kHigh, kHigh), kMouth + 0.3f});
        }
        r.ring = part;
        effect_show(stage.effects(), r);
    }
    std::erase_if(ripples_, [](const auto& r) { return r.second > 1.5f; });
}
// book-end: harbour-shown

// The smaller stations and the rings stand still: they come together with the place.
void FightShown::posts_come(Stage& stage, const RockGrid& things, const dvec3& origin)
{
    for (const Station& s : things.others)
        if (const Handle mesh = body ? body(s.file) : Handle{}) posts_.push_back(stage.spawn(kPostsRun, mesh, station_matrix(s, origin, {1, 0}), true));
    for (const Station& s : things.others)
        if (const Handle mesh = body ? body(s.file + "_town") : Handle{}; mesh && !town_) town_ = stage.spawn(kStationRun, mesh, station_matrix(s, origin, {1, 0}), true);
    if (!things.lives || !things.station) return;
    for (const Tube& t : things.lives->highway.tubes)
        for (size_t i = 0; i < t.at.size(); i += kRingEach) {
            const double at = t.piece * static_cast<double>(i);
            highway_.push_back(stage.spawn(kHighwayRun, stage.mesh("tube_ring"), along(vec3(things.station->place + tube_at(t, at) - origin), vec3(tube_ahead(t, at))), true));
        }
}

void FightShown::posts_go(Stage& stage)
{
    for (const Handle h : posts_) stage.remove(kPostsRun, h, true);
    for (const Handle h : highway_) stage.remove(kHighwayRun, h, true);
    if (town_) stage.remove(kStationRun, town_, true);
    posts_.clear(), highway_.clear(), town_ = {};
}

// book-begin: traffic-shown
void FightShown::traffic_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted)
{
    std::set<uint32_t> there;
    Effects& fx = stage.effects();
    bool quay_seen = false;
    if (v.traffic && v.traffic->life && v.station && v.system && v.station->file == "kestrel") {
        const Life& life = *v.traffic->life;
        const dvec3 middle = v.system->places[v.traffic->place].place;
        // The same moment for which the ships among them are drawn: the world has been moved on from what the list said a step ago.
        const double now = (static_cast<double>(v.now.step) - 2 + v.part) * kStep;
        struct Near {
            double away;
            vec3 at;
            FreeLamp lamp;
        };
        std::vector<Near> lamps;
        for (const Craft& c : life.craft) {
            const Flown f = craft_at(life, c, now);
            const dvec3 place = middle + f.at;
            const double away = glm::distance(place, v.eye);
            if (away > kSeen) continue;
            const Look3& look = kLooks[static_cast<size_t>(c.trade)];
            // Into the lane and out of it: a craft that is at a gate is somewhere else.
            const bool under_way = c.order != Craft::Order::Waits && c.leaves < c.arrives;
            if (f.docked && !f.in_lane && life.posts[under_way ? c.from : c.to].kind == Post::Kind::Gate) continue;
            const vec3 at = vec3(place - v.origin);
            const glm::quat facing = glm::quat(f.facing);
            const glm::mat4 is = glm::translate(glm::mat4(1), at) * glm::mat4_cast(facing);
            there.insert(c.id);
            LaneThing& thing = craft_[c.id];
            if (!thing.is) thing.run = kTrafficRun + static_cast<uint32_t>(c.trade), thing.is = stage.spawn(thing.run, stage.mesh(c.trade == Trade::Frigate && c.owner == Owner::Port ? "goshawk_armed" : look.mesh), is, true);
            else stage.move(thing.run, thing.is, is);
            // The lane has hold of it: the faster, the longer the line of light behind it.
            if (f.in_lane) if (const auto fast = static_cast<float>(glm::length(f.speed)); fast > 250) effect_show(fx, {.look = Look::Beam, .place = at, .other = at - vec3(glm::normalize(f.speed)) * std::min(0.12f * fast, 5000.0f), .light = vec3(0.6f, 1.4f, 3.4f), .size = 2.4f + 0.0006f * static_cast<float>(away)});
            const float work = std::max(f.work, 0.0f), far_off = static_cast<float>(away);
            if (f.carried) effect_show(fx, {.look = Look::Beam, .place = at, .other = at + facing * vec3(0, 0, 260), .light = 0.8f * look.light, .size = 1.2f + 0.0006f * far_off});
            if (work > 0)
                for (int i = 0; i < look.count; ++i) {
                    const vec3 from = vec3(is * glm::vec4(look.at[static_cast<size_t>(i)], 1));
                    if (away < 2500) engine_burns(fx, from, facing, look.wide, work, look.light, vec3(v.eye - v.origin), v.right);
                    else if (away < 7000) effect_show(fx, {.look = Look::Flame, .place = from, .other = from + facing * vec3(0, 0, look.wide * (4 + 11 * work)), .light = (0.8f + 2.2f * work) * look.light, .size = look.wide});
                    else if (i == 0) effect_show(fx, {.look = Look::Dot, .place = at, .light = (0.5f + 0.8f * work) * look.light, .size = 0.0011f * far_off});
                }
            // Red on the left, green on the right, and a white one that blinks: so one sees which way somebody flies.
            const float half = 0.5f * kTradeNumbers[static_cast<size_t>(c.trade)].length;
            if (away < 5000) {
                const float wide = std::max(0.12f * half, 3.0f), big = std::max(0.5f, 0.0009f * far_off);
                effect_show(fx, {.look = Look::Dot, .place = vec3(is * glm::vec4(-wide, 0, 0, 1)), .light = {2.2f, 0.15f, 0.1f}, .size = big});
                effect_show(fx, {.look = Look::Dot, .place = vec3(is * glm::vec4(wide, 0, 0, 1)), .light = {0.1f, 1.8f, 0.4f}, .size = big});
            }
            if (std::fmod(now * 0.8 + c.id * 0.37, 1.0) < 0.07) effect_show(fx, {.look = Look::Dot, .place = vec3(is * glm::vec4(0, 0.16f * half + 1.5f, 0.3f * half, 1)), .light = vec3(9), .size = std::max(1.0f, 0.0012f * far_off)});
            // The Watch: two blue flashes, one after the other, on both sides in turns. That is seen before anything of the ship.
            if (c.owner == Owner::Watch) {
                const double beat = std::fmod(now * 1.1 + 0.13 * c.id, 1.0), flash = std::fmod(beat * 8, 1.0);
                if (std::fmod(beat, 0.5) < 0.25 && flash < 0.55) {
                    const float side = beat < 0.5 ? -1.0f : 1.0f, large = c.trade == Trade::Frigate ? 2.2f : 1;
                    const vec3 lamp = vec3(is * glm::vec4(side * 0.09f * half, 0.14f * half + 0.6f, 0, 1));
                    effect_show(fx, {.look = Look::Dot, .place = lamp, .light = vec3(0.4f, 1.6f, 13), .size = large * std::max(1.6f, 0.0022f * far_off)});
                    if (away < 900) lamps.push_back({away, lamp, {.place = lamp + vec3(facing * vec3(0, 2, 0)), .radius = 0.4f, .light = large * vec3(200, 700, 3200)}});
                }
            }
            if (away < 1800 && work > 0) {
                const vec3 behind = vec3(is * glm::vec4(0, look.at[0].y, look.at[0].z + 2 * look.wide, 1));
                lamps.push_back({away, behind, {.place = behind, .radius = look.wide, .light = 130.0f * look.wide * look.wide * work * look.light}});
            }
        }
        std::ranges::sort(lamps, {}, &Near::away);
        for (size_t i = 0; i < std::min<size_t>(lamps.size(), 14); ++i) wanted.push_back(lamps[i].lamp);

        docking_shows(stage, v);
        for (const SmallStation& p : v.system->posts) {
            if (p.near != v.traffic->place || glm::distance(p.place, v.eye) > 9000) continue;
            if (p.kind == "harbour") {
                harbour_shows(stage, v, station_at(p.place, p.looks), wanted);
                continue;
            }
            const glm::mat4 stands = station_matrix(station_at(p.place, p.looks), v.origin, {1, 0});
            if (p.kind == "quay") {                         // whoever lies there looks along the quay
                const auto run = kTrafficRun + static_cast<uint32_t>(Trade::Frigate);
                const glm::mat4 at = stands * glm::rotate(glm::mat4(1), -1.5707963f, vec3(0, 1, 0));
                if (v.petrel_lies && !lies_) lies_ = stage.spawn(run, stage.mesh("petrel_armed"), at, true);
                else if (v.petrel_lies) stage.move(run, lies_, at);
                quay_seen = v.petrel_lies;
            }
            for (const StationLamp& l : kStationLamps) if (p.file == l.file) wanted.push_back({.place = vec3(stands * glm::vec4(l.at, 1)), .radius = l.radius, .light = l.light});
        }

        // The highway: a light runs from ring to ring as fast as one is carried, and threads of it lie in the air between them.
        for (size_t way = 0; way < 2; ++way) {
            const Tube& t = life.highway.tubes[way];
            const vec3 light = way == 0 ? vec3(0.45f, 1.5f, 3.2f) : vec3(0.35f, 2.4f, 1.5f);
            for (size_t i = 0; i < t.at.size(); i += kRingEach) {
                const dvec3 at = middle + t.at[i];
                const double away = glm::distance(at, v.eye);
                if (away > 9000) continue;
                const double s = t.piece * static_cast<double>(i);
                const glm::mat4 ring = along(vec3(at - v.origin), vec3(tube_ahead(t, s)));
                const double turn = s / 5600 - now * kTubeSpeed / 5600;
                const float bright = 0.35f + 2.2f * std::exp(-4.0f * static_cast<float>(1 - (turn - std::floor(turn)))), near = static_cast<float>(1 - glm::smoothstep(5000.0, 9000.0, away));
                const int dots = away < 3500 ? 8 : 4;
                for (int k = 0; k < dots; ++k) {
                    const float a = 6.2831853f * (static_cast<float>(k) + 0.5f) / static_cast<float>(dots);
                    effect_show(fx, {.look = Look::Dot, .place = vec3(ring * glm::vec4(92 * std::cos(a), 92 * std::sin(a), 0, 1)), .light = near * bright * light, .size = std::max(4.5f, 0.0014f * static_cast<float>(away))});
                }
                if (away > 3500) continue;
                uint64_t own = i * 977 + way * 31 + 5;
                for (int k = 0; k < 5; ++k) {
                    const double shift = chance_share(own), a = 6.2831853 * chance_share(own), r = 40 + 45 * chance_share(own), run = now * 1.6 + shift, p = s + (run - std::floor(run)) * t.piece * kRingEach;
                    dvec3 right, up;
                    tube_sides(t, p, right, up);
                    const vec3 from = vec3(middle + tube_at(t, p) + right * (r * std::cos(a)) + up * (r * std::sin(a)) - v.origin);
                    effect_show(fx, {.look = Look::Beam, .place = from, .other = from + 130.0f * vec3(tube_ahead(t, p)), .light = 0.16f * light, .size = 0.7f});
                }
                // Its skin: some lines that go on from ring to ring.
                for (int k = 0; k < 6; ++k) {
                    const double a = 1.0471976 * k + 0.3;
                    vec3 from = {};
                    for (int piece = 0; piece <= 4; ++piece) {
                        const double p = s + piece * t.piece * kRingEach / 4;
                        dvec3 right, up;
                        tube_sides(t, p, right, up);
                        const vec3 to = vec3(middle + tube_at(t, p) + right * (92 * std::cos(a)) + up * (92 * std::sin(a)) - v.origin);
                        if (piece > 0) effect_show(fx, {.look = Look::Beam, .place = from, .other = to, .light = 0.07f * near * light, .size = 0.9f});
                        from = to;
                    }
                }
                if (away < 900) wanted.push_back({.place = vec3(ring * glm::vec4(0, 84, 0, 1)), .radius = 4, .light = light * 1500.0f});
            }
        }
    }
    if (lies_ && !quay_seen) stage.remove(kTrafficRun + static_cast<uint32_t>(Trade::Frigate), lies_, true), lies_ = {};
    std::erase_if(craft_, [&](const auto& h) { return !there.contains(h.first) && (stage.remove(h.second.run, h.second.is, true), true); });
}
// book-end: traffic-shown
