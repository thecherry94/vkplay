#include "game/life/highway.h"

#include <algorithm>
#include <cmath>
#include <numbers>

using glm::dvec2;
using glm::dvec3;

namespace {

constexpr double kGentle = 4400;                // metres

// All of a closed curve through some places, in even steps.
Tube evenly(const std::vector<dvec3>& through)
{
    const size_t n = through.size();
    std::vector<dvec3> fine;
    for (size_t i = 0; i < n; ++i) {
        const dvec3 &a = through[(i + n - 1) % n], &b = through[i], &c = through[(i + 1) % n], &d = through[(i + 2) % n];
        // Centripetal: no loops, however uneven the distances are.
        const double ab = std::sqrt(glm::distance(a, b)), bc = std::sqrt(glm::distance(b, c)), cd = std::sqrt(glm::distance(c, d));
        const dvec3 m1 = (c - b + bc * ((b - a) / ab - (c - a) / (ab + bc))), m2 = (c - b + bc * ((d - c) / cd - (d - b) / (bc + cd)));
        for (int k = 0; k < 200; ++k) {
            const double t = k / 200.0, t2 = t * t, t3 = t2 * t;
            fine.push_back((2 * t3 - 3 * t2 + 1) * b + (t3 - 2 * t2 + t) * m1 + (3 * t2 - 2 * t3) * c + (t3 - t2) * m2);
        }
    }
    double all = 0;
    for (size_t i = 0; i < fine.size(); ++i) all += glm::distance(fine[i], fine[(i + 1) % fine.size()]);
    Tube out;
    const auto pieces = static_cast<size_t>(std::max(8.0, std::round(all / kTubePiece)));
    out.piece = all / static_cast<double>(pieces);
    double gone = 0;
    size_t i = 0;
    for (size_t k = 0; k < pieces; ++k) {
        const double want = out.piece * static_cast<double>(k);
        double step = glm::distance(fine[i], fine[(i + 1) % fine.size()]);
        while (gone + step < want && i + 1 < fine.size()) gone += step, ++i, step = glm::distance(fine[i], fine[(i + 1) % fine.size()]);
        out.at.push_back(glm::mix(fine[i], fine[(i + 1) % fine.size()], std::clamp((want - gone) / std::max(step, 1e-9), 0.0, 1.0)));
    }
    return out;
}

// Every place becomes the mean of those before and behind it: at this speed nobody likes a corner.
Tube gentler(const Tube& t, double metres)
{
    const auto n = static_cast<ptrdiff_t>(t.at.size()), wide = static_cast<ptrdiff_t>(metres / t.piece);
    std::vector<dvec3> out;
    for (ptrdiff_t i = 0; i < n; i += 5) {
        dvec3 sum = {};
        double all = 0;
        for (ptrdiff_t k = -wide; k <= wide; ++k) {
            const double weight = 1 + std::cos(std::numbers::pi * static_cast<double>(k) / static_cast<double>(wide + 1));
            sum += weight * t.at[static_cast<size_t>(((i + k) % n + n) % n)], all += weight;
        }
        out.push_back(sum / all);
    }
    return evenly(out);
}

double round_and_round(const Tube& t, double metres)
{
    const double all = t.length(), m = std::fmod(metres, all);
    return m < 0 ? m + all : m;
}

}   // namespace

Tube round_about(const dvec3& middle, double radius, double tilt)
{
    std::vector<dvec3> through;
    for (int i = 0; i < 16; ++i) {
        const double a = std::numbers::pi / 8 * i;
        through.push_back(middle + radius * dvec3(std::cos(a), tilt * std::sin(a + 0.6), std::sin(a)));
    }
    return evenly(through);
}

// book-begin: highway
Tube round_past(std::span<const Passed> posts, double beside, double high)
{
    dvec3 middle = {};
    for (const Passed& p : posts) middle += p.at / static_cast<double>(posts.size());
    std::vector<Passed> order(posts.begin(), posts.end());
    std::ranges::sort(order, {}, [&](const Passed& p) { return std::atan2(p.at.z - middle.z, p.at.x - middle.x); });
    std::vector<dvec3> through;
    for (const Passed& p : order) through.push_back(p.at + glm::normalize(dvec3(p.at.x - middle.x, 0.0, p.at.z - middle.z) + dvec3(1e-6, 0, 0)) * (beside < 0 ? beside - p.keeps_away : beside + p.keeps_away) + dvec3(0, high, 0));
    Tube out = gentler(evenly(through), kGentle);
    // On its way from one to the next it may come too close to a third: then it is bent away from that, and drawn anew.
    const double room = 0.8 * std::abs(beside);
    for (int round = 0; round < 30; ++round) {
        bool clear = true;
        for (const Passed& p : posts) {
            const TubeNear near = tube_near(out, p.at);
            if (near.away >= p.keeps_away + room) continue;
            clear = false;
            const dvec3 there = tube_at(out, near.along), off = near.away > 1 ? (there - p.at) / near.away : dvec3(0, 1, 0);
            const auto closest = std::ranges::min_element(through, {}, [&](const dvec3& t) { return glm::distance(t, there); });
            *closest += off * (p.keeps_away + room + 60 - near.away);
        }
        if (clear) break;
        out = gentler(evenly(through), kGentle);
    }
    return out;
}

Highway highway_past(std::span<const Passed> posts)
{
    if (posts.size() < 3) return {};
    dvec3 middle = {};
    for (const Passed& p : posts) middle += p.at / static_cast<double>(posts.size());
    // It passes each of them on the inside of the ring, near enough to look at it and far enough for whoever comes out of its docks.
    Highway out;
    out.tubes[0] = round_past(posts, -900, 0);
    // The other way lies beside it, on the inside.
    const Tube& one = out.tubes[0];
    std::vector<dvec3> back;
    for (size_t i = 0; i < one.at.size(); i += 8) {
        dvec3 right, up;
        tube_sides(one, one.piece * static_cast<double>(i), right, up);
        const dvec3 in = glm::dot(right, middle - one.at[i]) > 0 ? right : -right;
        back.push_back(one.at[i] + in * kTubesApart);
    }
    std::ranges::reverse(back);
    out.tubes[1] = gentler(evenly(back), 2200);
    return out;
}
// book-end: highway

dvec3 tube_at(const Tube& t, double metres)
{
    const double at = round_and_round(t, metres) / t.piece;
    const auto i = std::min(static_cast<size_t>(at), t.at.size() - 1);
    return glm::mix(t.at[i], t.at[(i + 1) % t.at.size()], at - static_cast<double>(i));
}

dvec3 tube_ahead(const Tube& t, double metres) { return glm::normalize(tube_at(t, metres + 0.8 * t.piece) - tube_at(t, metres - 0.8 * t.piece)); }

TubeNear tube_near(const Tube& t, const dvec3& p)
{
    TubeNear best = {0, 1e300};
    for (size_t i = 0; i < t.at.size(); ++i) {
        const dvec3 &a = t.at[i], way = t.at[(i + 1) % t.at.size()] - a;
        const double part = std::clamp(glm::dot(p - a, way) / std::max(glm::dot(way, way), 1e-9), 0.0, 1.0), away = glm::distance(p, a + way * part);
        if (away < best.away) best = {(static_cast<double>(i) + part) * t.piece, away};
    }
    return best;
}

void tube_sides(const Tube& t, double metres, dvec3& right, dvec3& up)
{
    const dvec3 ahead = tube_ahead(t, metres);
    right = glm::normalize(glm::cross(ahead, std::abs(ahead.y) < 0.95 ? dvec3(0, 1, 0) : dvec3(1, 0, 0))), up = glm::cross(right, ahead);
}

// book-begin: carried
bool tube_enters(Carried& c, const Highway& h, const dvec3& around, const Ship& ship)
{
    c.not_again = std::max(0.0, c.not_again - kStep);
    if (!h.there() || c.tube >= 0 || c.not_again > 0) return false;
    const dvec3 at = ship.place - around, nose = ship.facing * dvec3(0, 0, -1);
    for (int i = 0; i < 2; ++i) {
        const Tube& t = h.tubes[static_cast<size_t>(i)];
        const TubeNear near = tube_near(t, at);
        // Whoever flies against the traffic, or across, is let through.
        if (near.away > 0.85 * kTubeRadius || glm::dot(nose, tube_ahead(t, near.along)) < 0.35) continue;
        dvec3 right, up;
        tube_sides(t, near.along, right, up);
        const dvec3 off = at - tube_at(t, near.along);
        c = {.tube = i, .along = near.along, .speed = std::max(glm::dot(ship.speed, tube_ahead(t, near.along)), 0.0), .aside = {glm::dot(off, right), glm::dot(off, up)}, .sways = {glm::dot(ship.speed, right), glm::dot(ship.speed, up)}};
        return true;
    }
    return false;
}

bool tube_step(Carried& c, const Highway& h, const dvec3& around, Ship& ship, const ShipInput& input)
{
    const Tube& t = h.tubes[static_cast<size_t>(c.tube)];
    c.since += kStep;
    c.speed += (kTubeSpeed - c.speed) * (1 - std::exp(-kStep / 0.9));
    c.along = round_and_round(t, c.along + c.speed * kStep);
    // The hand pushes the ship aside; let go, and it swims back to the middle. Held for more than a second it carries the ship out through the side.
    const dvec2 hand = {-static_cast<double>(input.turn.y), static_cast<double>(input.turn.x)};
    constexpr double kSpring = 1.5;
    c.sways += (kSpring * kSpring * (hand * 215.0 - c.aside) - 2 * kSpring * c.sways) * kStep;
    c.aside += c.sways * kStep;
    dvec3 right, up;
    tube_sides(t, c.along, right, up);
    const dvec3 ahead = tube_ahead(t, c.along), way = ahead + 0.35 * (hand.x * right + hand.y * up);
    ship.facing = glm::normalize(glm::slerp(ship.facing, glm::quatLookAt(glm::normalize(way), glm::normalize(up + 0.5 * hand.x * right)), 1 - std::exp(-kStep / 0.22)));
    ship.spin = {}, ship.rest = {}, ship.throttle = 1, ship.boosts = false;
    ship.place = around + tube_at(t, c.along) + right * c.aside.x + up * c.aside.y;
    ship.speed = ahead * c.speed + right * c.sways.x + up * c.sways.y;
    const bool out = glm::length(c.aside) > kTubeRadius && c.since > 0.4;
    if (!out && !(input.thrust.z < -0.5f && c.since > 0.6)) return true;
    // He keeps some of the speed, and goes where he looks.
    ship.speed = glm::normalize(ship.speed + 0.3 * c.speed * (hand.x * right + hand.y * up)) * std::min(c.speed, kTubeLeaves);
    c = {.not_again = 2.5};
    return false;
}
// book-end: carried
