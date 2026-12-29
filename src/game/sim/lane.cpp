#include "game/sim/lane.h"

#include "game/sim/burst.h"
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
    return x < kLaneTakes / 2 ? from_end(x) : t.length - from_end(kLaneTakes - x) + kLaneEntry * std::max(seconds - kLaneTakes, 0.0);
}
// The other way round: when somebody who keeps its time is there.
double lane_time(const Track& t, double way)
{
    const double k = grows_by(t.length), half = std::min(way, t.length - way);
    if (way > t.length) return kLaneTakes + (way - t.length) / kLaneEntry;
    const double s = half < 0 ? half / kLaneEntry : std::log(half * k / kLaneEntry + 1) / k;
    return way < t.length / 2 ? s : kLaneTakes - s;
}
double lane_speed(const Track& t, double seconds)
{
    const double x = std::clamp(seconds, 0.0, kLaneTakes);
    return kLaneEntry * std::exp(grows_by(t.length) * std::min(x, kLaneTakes - x));
}
// book-end: lane-way

bool track_entered(const Track& t, const glm::dvec3& before, const glm::dvec3& now)
{
    const double was = glm::dot(before - t.begin, t.ahead), is = glm::dot(now - t.begin, t.ahead);
    return was < 0 && is >= 0 && is - was <= 100 && glm::length(now - t.begin - is * t.ahead) < kRingRadius;
}

std::optional<Track> lane_entered(const System& s, const glm::dvec3& before, const glm::dvec3& now)
{
    for (size_t i = 0; i < s.lanes.size(); ++i)
        for (const bool back : {false, true})
            if (const Track t = track_of(s, i, back); track_entered(t, before, now)) return t;
    return {};
}

std::optional<Track> lane_from_node(const Track& whole, const glm::dvec3& at)
{
    const double s = std::round(glm::dot(at - whole.begin, whole.ahead) / kNodeEach) * kNodeEach;
    if (s <= 0 || s > whole.length - 200000) return {};
    Track t = whole;
    t.begin += t.ahead * s, t.length -= s;
    return t;
}

Ride ride_begin(const Track& t, const Ship& ship)
{
    const glm::dvec3 right = glm::normalize(glm::cross(t.ahead, std::abs(t.ahead.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0))), up = glm::cross(right, t.ahead), off = ship.place - t.begin;
    Ride r;
    r.track = t, r.aside = {glm::dot(off, right), glm::dot(off, up)}, r.sways = {glm::dot(ship.speed, right), glm::dot(ship.speed, up)}, r.lead = glm::dot(off, t.ahead), r.extra = glm::dot(ship.speed, t.ahead) - kLaneEntry;
    return r;
}

double ride_along(const Ride& r, double since)
{
    // What he was ahead and faster than the lane has gone after some seconds: from then on he keeps its time.
    const double t = std::max(since, 0.0);
    return lane_way(*r.track, since) + (r.lead + (r.extra + r.lead) * t) * std::exp(-t);
}

double ring_place(const Track& t, int ring) { return lane_way(t, ring * kRingEvery); }

// book-begin: ring-seen
double seen_ahead(const Ride& r, double since, double in)
{
    const double here = ride_along(r, since), truly = lane_way(*r.track, lane_time(*r.track, here) + in) - here;
    const double pass = kRingsPass + 5400 * (std::exp(-1.2 * std::max(since, 0.0)) + std::exp(-1.2 * std::max(kLaneTakes - since, 0.0)));
    // The smaller of the two, without a corner where one takes over from the other.
    const double a = std::abs(truly), b = std::abs(in * pass);
    if (a < 1e-9 || b < 1e-9) return 0;
    return std::copysign(std::pow(std::pow(a, -4) + std::pow(b, -4), -1.0 / 4), in);
}
double ring_seen(const Ride& r, double since, int ring)
{
    // By where he is, not by the clock: he passes it where it stands, also while he is late.
    return seen_ahead(r, since, ring * kRingEvery - lane_time(*r.track, ride_along(r, since)));
}
// book-end: ring-seen

bool ride_step(Ride& r, Ship& ship, const ShipInput& input)
{
    const Track& t = *r.track;
    r.since += kStep;
    const glm::dvec3 right = glm::normalize(glm::cross(t.ahead, std::abs(t.ahead.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0))), up = glm::cross(right, t.ahead);
    // The hand leans the ship, and it sways within the rings.
    const glm::dvec2 hand = {-static_cast<double>(input.turn.y), static_cast<double>(input.turn.x)};
    // Like something on a spring that comes to rest without swinging: it keeps the speed with which it came in.
    constexpr double kSpring = 2.4;
    r.sways += (kSpring * kSpring * (hand * 38.0 - r.aside) - 2 * kSpring * r.sways) * kStep;
    r.aside += r.sways * kStep;
    const glm::dvec3 nose = glm::normalize(t.ahead + 0.22 * (hand.x * right + hand.y * up));
    const glm::dquat wanted = glm::quatLookAt(nose, glm::normalize(up + 0.5 * hand.x * right));
    ship.facing = glm::normalize(glm::slerp(ship.facing, wanted, 1 - std::exp(-kStep / 0.25)));
    ship.spin = {}, ship.rest = {}, ship.throttle = 1, ship.boosts = false, burst_ends(ship);
    ship.place = t.begin + t.ahead * ride_along(r, r.since) + right * r.aside.x + up * r.aside.y;
    ship.speed = t.ahead * (lane_speed(t, r.since) + (r.extra - (r.extra + r.lead) * r.since) * std::exp(-r.since)) + right * r.sways.x + up * r.sways.y;
    return r.since < kLaneTakes;
}
