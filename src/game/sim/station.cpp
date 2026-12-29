#include "game/sim/station.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace {

using glm::dvec2, glm::dvec3;

constexpr double kPi = 3.14159265358979323846;

// By their series, with nothing but sums and products. For -pi to pi.
constexpr dvec2 cos_sin(double x)
{
    double c = 0, s = 0, term = 1;
    for (int n = 0; n < 30; ++n) {
        (n % 2 ? s : c) += n % 4 < 2 ? term : -term;
        term *= x / (n + 1);
    }
    return {c, s};
}
template <size_t N>
constexpr std::array<dvec2, N> directions(double first)       // N of them, evenly round the axis
{
    std::array<dvec2, N> d{};
    for (size_t i = 0; i < N; ++i) {
        const double a = first + 2 * kPi * static_cast<double>(i) / N;
        d[i] = cos_sin(a > kPi ? a - 2 * kPi : a);
    }
    return d;
}

// ---- Simple shapes, seen from their middle ----------------------------------------------------
double box(const dvec2& at, const dvec2& half)
{
    const dvec2 d = glm::abs(at) - half;
    return glm::length(glm::max(d, 0.0)) + std::min(std::max(d.x, d.y), 0.0);
}
double box(const dvec3& at, const dvec3& half)
{
    const dvec3 d = glm::abs(at) - half;
    return glm::length(glm::max(d, 0.0)) + std::min(std::max({d.x, d.y, d.z}), 0.0);
}
// From `low` to `high` along each axis.
template <typename V> double block(const V& at, const V& low, const V& high) { return box(at - (low + high) * 0.5, (high - low) * 0.5); }
double rod(const dvec3& at, const dvec3& a, const dvec3& b, double radius)
{
    const dvec3 way = b - a;
    return glm::length(at - a - way * std::clamp(glm::dot(at - a, way) / glm::dot(way, way), 0.0, 1.0)) - radius;
}

// Seen from a direction square to the axis: along the way round, along the axis, outwards.
dvec3 seen_from(const dvec2& out, const dvec3& p) { return {p.y * out.x - p.x * out.y, p.z, p.x * out.x + p.y * out.y}; }

// ---- Its parts, in its own space: the axis is z ---------------------------------------------------
constexpr double kSectors = 48, kLong = 573 * kPi / kSectors - 5;      // half of what is free of a sector

// book-begin: sector
// What stands on one of the 48 sectors of the ring. `p`: along the ring, along the axis, outwards from its floor.
double on_sector(size_t sector, const dvec3& p)
{
    enum { Houses, Tanks, Garden, Radiators, Antennas, Yard, Deck, Site };
    static constexpr int kKinds[16] = {Houses, Tanks, Garden, Radiators, Antennas, Houses, Yard, Deck, Houses, Tanks, Houses, Radiators, Antennas, Garden, Tanks, Deck};
    switch (sector >= 33 && sector <= 35 ? Site : kKinds[sector % 16]) {
    case Site: {                                                 // not finished: a crane
        const double x = sector == 34 ? -10 : 9;
        return std::min(block(p, dvec3(-16, 7, 0), dvec3(9, 17, 9)), block(p, dvec3(x - 2.2, -2.2, 0), dvec3(x + 2.2, 2.2, 59)));
    }
    case Garden:                                                 // under its ribs
        return block(p, dvec3(-0.8 * kLong, -18.8, 0), dvec3(0.8 * kLong, 18.8, 19));
    case Yard:                                                   // goods, in two rows
        return std::min(block(p, dvec3(-kLong, -22, 0), dvec3(kLong, 22, 2)), block(dvec3(p.x, std::abs(p.y), p.z), dvec3(-30.5, 2.3, 0), dvec3(30.5, 16.8, 15.7)));
    case Tanks:
        return block(p, dvec3(-kLong, -22.8, 0), dvec3(kLong, 22.8, 21));
    case Radiators:                                              // radiators, too close to each other for any ship
        return block(p, dvec3(-0.81 * kLong - 1, -18, 0), dvec3(0.81 * kLong + 1, 18, 78));
    case Antennas: {
        double d = block(p, dvec3(-0.6 * kLong, -16, 0), dvec3(0.6 * kLong, 16, 11));
        for (const double k : {-0.42, 0.042, 0.42}) d = std::min(d, glm::length(p - dvec3(k * kLong, 0, 23)) - 11);
        return d;
    }
    case Deck: {                                                 // a deck for small craft
        double d = block(p, dvec3(-0.95 * kLong, -30, 0), dvec3(0.95 * kLong, 30, 12.6));
        for (const double s : {-0.84, 0.84}) d = std::min(d, block(p, dvec3(s * kLong - 5, -20, 9), dvec3(s * kLong + 5, 20, 27)));
        return d;
    }
    default:                                                     // houses
        return std::min(block(p, dvec3(-0.8 * kLong, -19, 0), dvec3(0.8 * kLong, 19, 20)), block(p, dvec3(-0.52 * kLong, -13, 17), dvec3(0.52 * kLong, 13, 33)));
    }
}
// book-end: sector

double to_ring(const dvec3& p, double r)
{
    // All of it, with what stands on it, lies in here. Whoever is far away need not know more.
    const double z = std::abs(p.z), around = block(dvec2(r, z), dvec2(545, -40), dvec2(678, 40));
    if (around > 30) return around;
    // Its own body: what lies behind six planes.
    double d = std::max({z - 39, 546 - r, r - 600, ((548 - r) * 12 + (z - 18) * 8) / 14.422205101855956 - 2, ((556 - r) * 6 + (z - 30) * 30) / 30.594117081556711 - 2.5, ((r - 597) * 14 + (z - 22) * 11) / 17.804493814764857 - 2});
    // The two sectors that are closest; a third is at least 37 metres away.
    static constexpr std::array<dvec2, 48> kMiddles = directions<48>(kPi / kSectors);
    std::array<std::pair<double, size_t>, 2> best = {{{-1e300, 0}, {-1e300, 0}}};
    for (size_t i = 0; i < kMiddles.size(); ++i) {
        const double along = p.x * kMiddles[i].x + p.y * kMiddles[i].y;
        if (along > best[0].first) best[1] = best[0], best[0] = {along, i};
        else if (along > best[1].first) best[1] = {along, i};
    }
    for (const auto& [along, i] : best) d = std::min(d, on_sector(i, seen_from(kMiddles[i], p) - dvec3(0, 0, 597)));
    return std::min(d, 37.0);
}

double to_hub(const dvec3& p, double r)
{
    const double around = block(dvec2(r, p.z), dvec2(-1, -508), dvec2(207, 330));
    if (around > 30) return around;
    // Drums, one after the other: from, to, inner and outer radius. The hall has walls and a floor.
    static constexpr double kDrums[][4] = {{-250, -239, -999, 53}, {-239, -228, -999, 60}, {-228, -216, -999, 67}, {-216, -203, -999, 75}, {-205, -150, -999, 76.5}, {-150, -138, -999, 84}, {-138, -70, -999, 98.5}, {-70, -63, -999, 110}, {-63, 47, -999, 124.5}, {47, 54, -999, 116}, {54, 60, -999, 110},
        {60, 128, -999, 106.5}, {128, 136, -999, 112}, {136, 250, 72.5, 110.5}, {172, 206, 100, 114.5}, {-507, -420, -999, 35}, {-487, -437, -999, 41}};
    double d = 1e300;
    for (const auto& [from, to, inner, outer] : kDrums) d = std::min(d, block(dvec2(r, p.z), dvec2(inner, from), dvec2(outer, to)));
    d = std::min(d, block(p, dvec3(-17.5, -17.5, -421), dvec3(17.5, 17.5, -249)));                 // the lattice that holds the reactor

    static constexpr std::array<dvec2, 6> kSix = directions<6>(kPi / 6);
    for (const dvec2& out : kSix) {
        const dvec3 q = seen_from(out, p);
        d = std::min(d, block(q, dvec3(-13, -39, 100), dvec3(13, 29, 134)));                         // houses around its widest part
        d = std::min(d, block(q, dvec3(-15, 164, 61), dvec3(15, 216, 74)));                          // berths, and the ships on them
    }
    // Somebody's freighter, moored between two spokes, and the ways to it.
    static constexpr std::array<dvec2, 1> kFreighter = directions<1>(33.75 * kPi / 180);
    const dvec3 moored = seen_from(kFreighter[0], p);
    d = std::min({d, block(moored, dvec3(-13, -205, 144), dvec3(13, -48, 172.5)), rod(moored, dvec3(0, -95, 96), dvec3(0, -65, 149), 3.5), rod(moored, dvec3(0, -145, 96), dvec3(0, -145, 154), 1.8)});
    static constexpr std::array<dvec2, 4> kFour = directions<4>(kPi / 4);
    for (const dvec2& out : kFour) {
        const dvec3 q = seen_from(out, p);
        d = std::min(d, rod(q, dvec3(0, 236, 101), dvec3(0, 328, 115), 5));                          // arms that show the way in
        d = std::min(d, block(q, dvec3(-1.6, -387, 16), dvec3(1.6, -293, 207)));                     // what cools the reactor
    }
    return d;
}

double to_spokes(const dvec3& p, double r)
{
    double d = box(dvec2(r - 330, p.z), dvec2(7.3));                                                // the ring of lattice
    if (std::abs(p.z) > 60) return std::min(d, std::abs(p.z) - 18);
    static constexpr std::array<dvec2, 6> kSpokes = directions<6>(kPi / kSectors);
    for (const dvec2& out : kSpokes) d = std::min(d, block(seen_from(out, p), dvec3(-17.8, -17.8, 90), dvec3(17.8, 17.8, 549)));
    return d;
}

dvec3 own_place(const Station& s, const dvec3& at)
{
    const dvec3 p = (at - s.place) * s.stands;                   // from the left: by the inverse, as its columns are square to each other
    return {p.x * s.turned.x + p.y * s.turned.y, p.y * s.turned.x - p.x * s.turned.y, p.z};
}
double own_distance(const dvec3& p)
{
    const double r = std::sqrt(p.x * p.x + p.y * p.y), around = block(dvec2(r, p.z), dvec2(-1, -508), dvec2(678, 334));
    if (around > 60) return around;
    return std::min({to_ring(p, r), to_hub(p, r), to_spokes(p, r)});
}

}   // namespace

Station station_at(const glm::dvec3& place, const glm::dvec3& looks, std::shared_ptr<const HullShape> shape, std::string file)
{
    const dvec3 z = glm::normalize(looks), x = glm::normalize(glm::cross(dvec3(0, 1, 0), z));
    return {.place = place, .stands = glm::dmat3(x, glm::cross(z, x), z), .shape = std::move(shape), .file = std::move(file), .ways = {}};
}

void station_turns(Station& station, uint64_t step)
{
    if (!station.shape) station.turned = station_turned(step);
}

glm::dvec2 station_turned(uint64_t step)
{
    const double a = 2 * kPi * static_cast<double>(step % kStationSteps) / static_cast<double>(kStationSteps);
    return cos_sin(a > kPi ? a - 2 * kPi : a);
}

double station_distance(const Station& station, const glm::dvec3& at)
{
    const dvec3 own = own_place(station, at);
    return station.shape ? hull_distance(*station.shape, own) : own_distance(own);
}

glm::dvec3 station_normal(const Station& station, const glm::dvec3& at)
{
    if (station.shape) {
        dvec3 slope;
        hull_distance(*station.shape, own_place(station, at), slope);
        const double steep = glm::length(slope);
        return steep > 1e-9 ? station.stands * (slope / steep) : station.stands[2];
    }
    constexpr double kStepAside = 1e-3;
    dvec3 n = {};
    for (int i = 0; i < 3; ++i) {
        dvec3 aside = {};
        aside[i] = kStepAside;
        n[i] = station_distance(station, at + aside) - station_distance(station, at - aside);
    }
    const double length = glm::length(n);
    return length > 1e-9 ? n / length : station.stands[2];
}

glm::dvec3 station_speed(const Station& station, const glm::dvec3& at)
{
    if (station.shape) return dvec3(0);
    return glm::cross(station.stands[2], at - station.place) * (2 * kPi * 120 / static_cast<double>(kStationSteps));
}

// book-begin: march
double ray_to_station(const Station& station, const glm::dvec3& from, const glm::dvec3& direction, double length, double radius)
{
    // Most rays come nowhere near it.
    const dvec3 off = station.place - from;
    const double nearest = std::clamp(glm::dot(off, direction), 0.0, length);
    if (glm::length(off - direction * nearest) > (station.shape ? static_cast<double>(station.shape->reach) : kStationReach) + radius) return length;

    // Nothing is closer than the distance says, so one may go that far, look again, and so on. Between measured cells it says a little too much here and there.
    const double trusted = station.shape ? 0.7 : 1;
    constexpr double kTouches = 1e-3;
    double t = 0;
    for (int looks = 0; looks < 2000 && t < length; ++looks) {
        const dvec3 at = from + direction * t;
        const double free = station_distance(station, at) - radius;
        if (free < kTouches && glm::dot(station_normal(station, at), direction) < 0) return t;
        t += std::max(free * trusted, 0.02);
    }
    return std::min(t, length);
}
// book-end: march
