#include "game/sim/lane.h"

#include <algorithm>
#include <cmath>

namespace {

// The way grows by the same share in every second until its middle, and from there on what is left shrinks alike. This is that share: it makes half of the way take half of the time.
double grows_by(double length)
{
    double low = 1e-3, high = 5;
    for (int i = 0; i < 60; ++i) {
        const double k = (low + high) / 2;
        (kLaneEntry / k * (std::exp(k * kLaneTakes / 2) - 1) < length / 2 ? low : high) = k;
    }
    return (low + high) / 2;
}

}   // namespace

Track track_of(const System& s, size_t lane, bool back)
{
    const Lane& l = s.lanes[lane];
    Track t = {.lane = lane, .back = back, .from = back ? l.b : l.a, .to = back ? l.a : l.b};
    const glm::dvec3 from = s.places[t.from].place, to = s.places[t.to].place;
    t.ahead = glm::normalize(to - from);
    // Everybody keeps to the right.
    const glm::dvec3 right = glm::normalize(glm::cross(t.ahead, std::abs(t.ahead.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)));
    t.begin = from + t.ahead * kGateAway + right * (kTracksApart / 2), t.end = to - t.ahead * kGateAway + right * (kTracksApart / 2);
    t.length = glm::distance(t.begin, t.end);
    return t;
}

// book-begin: lane-way
double lane_way(const Track& t, double seconds)
{
    const double k = grows_by(t.length), x = std::clamp(seconds, 0.0, kLaneTakes);
    const auto from_end = [&](double s) { return kLaneEntry / k * (std::exp(k * s) - 1); };
    return x < kLaneTakes / 2 ? from_end(x) : t.length - from_end(kLaneTakes - x);
}
double lane_speed(const Track& t, double seconds)
{
    const double x = std::clamp(seconds, 0.0, kLaneTakes);
    return kLaneEntry * std::exp(grows_by(t.length) * std::min(x, kLaneTakes - x));
}
// book-end: lane-way

std::optional<Track> lane_entered(const System& s, const glm::dvec3& before, const glm::dvec3& now)
{
    for (size_t i = 0; i < s.lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(s, i, back);
            const double was = glm::dot(before - t.begin, t.ahead), is = glm::dot(now - t.begin, t.ahead);
            if (!(was < 0 && is >= 0) || is - was > 100) continue;
            const glm::dvec3 off = now - t.begin;
            if (glm::length(off - is * t.ahead) < kRingRadius) return t;
        }
    return {};
}

bool ride_step(Ride& r, Ship& ship, const ShipInput& input)
{
    const Track& t = *r.track;
    r.since += kStep;
    const glm::dvec3 right = glm::normalize(glm::cross(t.ahead, std::abs(t.ahead.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0))), up = glm::cross(right, t.ahead);
    // The hand leans the ship, and it sways within the rings.
    const glm::dvec2 hand = {-static_cast<double>(input.turn.y), static_cast<double>(input.turn.x)};
    r.aside += (hand * 38.0 - r.aside) * (1 - std::exp(-kStep / 0.7));
    const glm::dvec3 nose = glm::normalize(t.ahead + 0.22 * (hand.x * right + hand.y * up));
    const glm::dquat wanted = glm::quatLookAt(nose, glm::normalize(up + 0.5 * hand.x * right));
    ship.facing = glm::normalize(glm::slerp(ship.facing, wanted, 1 - std::exp(-kStep / 0.25)));
    ship.spin = {}, ship.rest = {}, ship.throttle = 1, ship.boosts = false;
    ship.place = t.begin + t.ahead * lane_way(t, r.since) + right * r.aside.x + up * r.aside.y;
    ship.speed = t.ahead * lane_speed(t, r.since);
    return r.since < kLaneTakes;
}
