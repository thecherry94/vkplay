// The fast lanes as one sees them: rings at both ends, others who come and go, and from inside rings that fly past, companions, and whoever comes the other way. All of it follows from the clock.
#include "scenes/space/fight_shown.h"

#include "game/life/traffic.h"
#include "game/sim/lane.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr vec3 kOut = {0.5f, 1.3f, 3.4f}, kIn = {3.2f, 1.7f, 0.5f};                     // a colour for each way: blue there, amber back

glm::mat4 along(const vec3& at, const vec3& ahead)      // looks along its own -Z
{
    const vec3 right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(-ahead, 0), glm::vec4(at, 1));
}
float fract(double x) { return static_cast<float>(x - std::floor(x)); }

}   // namespace

// book-begin: lanes-shown
void FightShown::lanes_show(Stage& stage, const FightView& v, const vec3& ours, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const double now = (static_cast<double>(v.now.step) + v.part) * kStep;
    // Each ring and each ship has a number of its own, and keeps its thing as long as it is there. Were they counted anew in each picture, all things would change places whenever one of them goes, and for one
    // picture some would be seen where another one has just been.
    lane_now_.clear();
    const auto put = [&](int which, uint32_t run, const char* mesh, const glm::mat4& at) {
        LaneThing& thing = lane_things_[which];
        if (!thing.is) thing = {run, stage.spawn(run, stage.mesh(mesh), at, true)};
        else stage.move(run, thing.is, at);
        lane_now_.insert(which);
    };
    const auto ring = [&](int which, const glm::mat4& at, const vec3& light, float bright) {
        put(which, kRingsRun, "lane_ring", at);
        for (int k = 0; k < 9; ++k) {
            const float a = 6.2831853f * (static_cast<float>(k) + 0.5f) / 9;
            effect_show(fx, {.look = Look::Dot, .place = vec3(at * glm::vec4(77 * std::cos(a), 77 * std::sin(a), 0, 1)), .light = bright * light, .size = 5});
        }
    };
    const auto ship = [&](int which, bool large, const glm::mat4& at, float work) {
        // Another kind of ship is another thing.
        put(which * 2 + large, large ? kLaneHaulersRun : kLaneBoatsRun, large ? "hauler" : "boat", at);
        const float wide = large ? 4.2f : 4.3f, back = large ? 21.0f : 4.4f;
        for (const float x : {-wide, wide}) {
            const vec3 from = vec3(at * glm::vec4(x, large ? 0.0f : -0.3f, back, 1)), to = vec3(at * glm::vec4(x, large ? 0.0f : -0.3f, back + 5 + 22 * work, 1));
            effect_show(fx, {.look = Look::Flame, .place = from, .other = to, .light = (0.8f + 2.2f * work) * (large ? vec3(1.7f, 0.95f, 0.45f) : vec3(0.5f, 0.8f, 1.5f)), .size = large ? 1.5f : 0.7f});
        }
    };

    // A light runs along the rings in the way one flies.
    const auto runs = [&](int k, bool first) { return 0.5f + 2.6f * std::exp(-3.5f * fract(now * 0.7 - (first ? 1 : -1) * static_cast<double>(k) / 5)); };

    const bool rides = v.ride && v.ride->track;
    if (rides) ride_ = *v.ride, ride_since_ = v.ride->since - (1 - v.part) * kStep;
    else if (ride_.track) ride_since_ += static_cast<double>(v.dt);             // it is over, but those who flew ahead are still there
    if (ride_.track && (ride_since_ > kLaneTakes + 9 || (!rides && ride_since_ < kLaneTakes - 0.1))) ride_.track.reset();       // also when it was broken, or he has left it
    if (rides) {
        const Track& t = *ride_.track;
        const vec3 ahead = vec3(t.ahead), right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
        const vec3 middle = ours - right * static_cast<float>(ride_.aside.x) - up * static_cast<float>(ride_.aside.y);
        // The rings of this track are those that stand there, each where he sees it: from outside, on the way and at the end they are the same ones.
        for (int k = 0; k < kRings; ++k) {
            const auto z = static_cast<float>(ring_seen(ride_, ride_since_, k));
            if (z > 30000 || z < -9000) continue;
            ring(1000 * static_cast<int>(2 * t.lane + t.back) + k, along(middle + z * ahead, ahead), t.back ? kIn : kOut, runs(k, true));
            if (std::abs(z) < 700) wanted.push_back({.place = middle + z * ahead + 60.0f * up, .radius = 4, .light = std::exp(-z * z / 40000) * vec3(0.45f, 0.75f, 1.3f) * 6000.0f});
        }
        // Those who come the other way are lines of light.
        const auto since = static_cast<float>(ride_since_), full = std::clamp(std::min(since - 2.5f, static_cast<float>(kLaneTakes) - 2.5f - since) / 2.5f, 0.0f, 1.0f);
        const vec3 other = middle - static_cast<float>(kTracksApart) * right;
        for (int i = 0; i < 4 && full > 0; ++i) {
            const double turn = now * 0.8 + i * 0.25 + 0.07 * std::sin(i * 5.0);
            uint64_t own = static_cast<uint64_t>(turn) * 31 + static_cast<uint64_t>(i) * 977 + 3;
            if (chance_share(own) < 0.5) continue;
            const float z = 5200 * (1 - fract(turn)) - 1200;
            const vec3 at = other + z * ahead + 40.0f * vec3(chance_ball(own));
            effect_show(fx, {.look = Look::Beam, .place = at, .other = at + 420.0f * ahead, .light = full * vec3(3.4f, 1.9f, 0.7f), .size = 2.6f});
            effect_show(fx, {.look = Look::Dot, .place = at, .light = full * vec3(14, 10, 6), .size = 9});
        }
    }
    if (ride_.track) {
        // Whoever goes the same way at the same time: they have flown in some seconds before, one comes up to them, and at the end they are the first to be out.
        const Track& t = *ride_.track;
        const vec3 ahead = vec3(t.ahead), right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(right, ahead);
        uint64_t chance = ride_.which;
        const int others = 2 + static_cast<int>(chance_next(chance) % 2);
        const double out = std::max(ride_since_ - kLaneTakes, 0.0);
        for (int i = 0; i < others; ++i) {
            const auto k = static_cast<float>(i);
            const float side = i % 2 ? 1.0f : -1.0f;
            const double before = 0.07 + 0.055 * i + 3.2 * std::exp(-ride_since_ / 1.4) + (1.1 + 0.5 * i) * std::exp(-std::max(kLaneTakes - ride_since_, 0.0) / 1.5);
            const bool large = chance_share(chance) < 0.6;
            const vec3 sways = (34 * side + 5 * std::sin(0.7f * static_cast<float>(now) + 2 * k)) * right + (12 - 17 * k + 4 * std::sin(0.9f * static_cast<float>(now) + k)) * up;
            const auto off = static_cast<float>(out);
            const vec3 leaves = 9 * off * off * (side * right + (0.5f - 0.4f * k) * up);                    // each to where he has something to do
            const vec3 middle = rides ? ours - right * static_cast<float>(ride_.aside.x) - up * static_cast<float>(ride_.aside.y) + static_cast<float>(seen_ahead(ride_, ride_since_, before)) * ahead
                                      : vec3(t.begin + t.ahead * lane_way(t, ride_since_ + before) - v.origin);
            const vec3 looks = glm::normalize(320.0f * ahead + 18 * off * (side * right + (0.5f - 0.4f * k) * up));
            ship(100000 + i, large, along(middle + sways + leaves, looks) * glm::scale(glm::mat4(1), vec3(std::clamp(9 - off, 0.02f, 1.0f))), rides ? 1.0f : 0.5f);
        }
    }

    for (size_t i = 0; v.system && i < v.system->lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(*v.system, i, back);
            const bool ridden = rides && ride_.track->lane == i && ride_.track->back == back;
            for (const bool first : {true, false}) {
                const dvec3 end = first ? t.begin : t.end;
                if (glm::distance(end, v.eye) > 60000) continue;
                const vec3 at = vec3(end - v.origin), ahead = vec3(t.ahead), into = first ? ahead : -ahead;       // into the lane, away from the place
                for (int k = 0; k < kRings / 2 && !ridden; ++k) {
                    const double far_in = ring_place(t, k);
                    if (far_in > 40000) break;
                    ring(1000 * static_cast<int>(2 * i + back) + (first ? k : kRings - 1 - k), along(at + static_cast<float>(far_in) * into, ahead), t.back ? kIn : kOut, runs(first ? k : kRings - 1 - k, true));
                }
                wanted.push_back({.place = at - 30.0f * into, .radius = 5, .light = (t.back ? vec3(1.3f, 0.75f, 0.3f) : vec3(0.4f, 0.75f, 1.4f)) * 5000.0f});
                if (v.traffic && v.traffic->life && glm::distance(end, v.system->places[v.traffic->place].place) < 2 * kGateAway) continue;       // there everybody is somebody (traffic_shown.cpp)
                // Traders: slowly up to the first ring, and gone; or out of nowhere, and slower and slower.
                for (int k = 0; k < 3; ++k) {
                    const double turn = now / 33 + k / 3.0 + (first ? 0 : 0.17) + (back ? 0.4 : 0);
                    uint64_t own = static_cast<uint64_t>(turn) * 53 + static_cast<uint64_t>(k) * 7 + (first ? 1 : 2) + (back ? 100 : 0);
                    const float part = fract(turn), x = first ? part : 1 - part, gone = std::max(x - 0.72f, 0.0f) / 0.28f;
                    const float z = x < 0.72f ? -1500 + 1500 * x / 0.72f : 583 * gone + 60000 * gone * gone * gone * gone;
                    if (z > 45000) continue;
                    const vec3 aside = 30.0f * vec3(chance_ball(own)), way = z < 0 ? aside + 0.0002f * z * z * vec3(0, first ? 0.55f : -0.55f, 0) : aside;
                    const vec3 where = at + z * into + way;
                    ship(200000 + 1000 * static_cast<int>(2 * i + back) + 100 * first + k, chance_share(own) < 0.5, along(where, ahead) * glm::scale(glm::mat4(1), vec3(std::clamp(40 * std::min(part, 1 - part), 0.02f, 1.0f))), first ? 0.45f + gone : 0.4f);
                    if (z > 400) effect_show(fx, {.look = Look::Beam, .place = where, .other = where - std::min(z, 6000.0f) * 0.3f * into, .light = (t.back ? kIn : kOut), .size = 2.2f});
                }
            }
        }
    // Rings in the open, for whoever has fallen out. The first one is the way in; before raiders are gone no light runs along them.
    if (v.node && !rides) {
        const vec3 at = vec3(v.node->begin - v.origin), ahead = vec3(v.node->ahead);
        for (int k = 0; k < 5; ++k) {
            const auto far_in = static_cast<float>(ring_place(*v.node, k));
            if (far_in > 40000) break;
            ring(300000 + k, along(at + far_in * ahead, ahead), v.node->back ? kIn : kOut, v.node_dark ? 0.06f : runs(k, true));
        }
        if (!v.node_dark) wanted.push_back({.place = at - 30.0f * ahead, .radius = 5, .light = (v.node->back ? vec3(1.3f, 0.75f, 0.3f) : vec3(0.4f, 0.75f, 1.4f)) * 5000.0f});
    }
    lanes_drop(stage);
}
// book-end: lanes-shown

// Whatever is there and has not been asked for in this picture goes.
void FightShown::lanes_drop(Stage& stage)
{
    std::erase_if(lane_things_, [&](const auto& t) { return !lane_now_.contains(t.first) && (stage.remove(t.second.run, t.second.is, true), true); });
}
