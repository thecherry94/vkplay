#include "game/sim/great.h"

#include "game/sim/hull.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/quaternion.hpp>

namespace {

const HullShape* shape_of(const Tuning& t, const Ship& s) { return t.hulls.of[static_cast<size_t>(s.kind)].get(); }

constexpr double kShootsAt = 42000, kDepth = 60000;      // metres a second, and metres: to the eye that has no end

double beside(const GreatBeam& b, const glm::dvec3& place, double length)
{
    const double along = std::clamp(glm::dot(place - b.from, b.way), 0.0, length);
    return glm::distance(place, b.from + b.way * along);
}

// Metres until the beam enters this ship; 1e300: it does not. In steps as long as its hull is away.
double enters(const GreatBeam& b, const Tuning& t, const Ship& s)
{
    const HullShape* shape = shape_of(t, s);
    const double reach = static_cast<double>(t.great.reach), wide = static_cast<double>(t.great.radius);
    if (!shape || beside(b, s.place, reach) > static_cast<double>(t.ships[static_cast<size_t>(s.kind)].length)) return 1e300;
    const glm::dquat back = glm::inverse(stands(s));
    const double middle = glm::dot(s.place - b.from, b.way), half = static_cast<double>(t.ships[static_cast<size_t>(s.kind)].length);
    double at = std::max(0.0, middle - half);
    for (int step = 0; step < 400 && at < std::min(reach, middle + half); ++step) {
        const double far = hull_distance(*shape, back * (b.from + b.way * at - s.place)) - wide;
        if (far < 0.5) return at;
        at += std::max(far * 0.8, 1.0);
    }
    return 1e300;
}

}   // namespace

bool great_aims(GreatBeam& b, const World& world, uint32_t whom)
{
    if (b.state != GreatBeam::State::Rests || !world_find(world, b.mouth) || !world_find(world, whom)) return false;
    b.state = GreatBeam::State::Warns, b.since = 0, b.whom = whom;
    return true;
}

double great_beside(const GreatBeam& b, const Tuning& t, const glm::dvec3& place)
{
    return b.state == GreatBeam::State::Glows || b.state == GreatBeam::State::Burns ? beside(b, place, static_cast<double>(t.great.reach)) : 1e300;
}

// book-begin: great
void great_step(GreatBeam& b, World& world, const Tuning& t, std::vector<Event>& events)
{
    using State = GreatBeam::State;
    b.since += kStep;
    const Ship* mouth = b.mouth ? world_find(world, b.mouth) : nullptr;
    if (!mouth || mouth->hull <= 0) {                       // what glows now bursts with it
        if (b.state == State::Broken || !b.mouth) return;
        b.state = State::Broken, b.since = 0, b.length = 0;
        return;
    }
    const auto goes = [&](State to) { b.state = to, b.since = 0; };
    const uint32_t on = mouth->rides;
    b.from = mouth->place;
    switch (b.state) {
    case State::Rests: case State::Broken: return;
    case State::Warns: {
        const Ship* whom = world_find(world, b.whom);
        if (!whom) return goes(State::Rests);
        b.way = glm::normalize(whom->place - mouth->place);
        if (b.since >= static_cast<double>(t.great.warns)) goes(State::Glows);      // from here on it does not follow him any more
        return;
    }
    case State::Glows:
        if (b.since >= static_cast<double>(t.great.glows)) goes(State::Burns), ++b.burnt, b.through = b.length = 0;
        return;
    case State::Burns: break;
    }
    if (b.since >= static_cast<double>(t.great.burns) && (b.through <= 0 || b.through >= kShootsOn)) return b.length = b.through = 0, goes(State::Rests);

    // It ends in the first large thing. Small ones do not stop it, and neither does what has just broken in it: Philipp, 2026-12-30: "it should overshoot the target destruction a little and zoom toward the infinity
    // of space before the laser stops".
    const double was = b.length;
    b.length = static_cast<double>(t.great.reach);
    Ship* met = nullptr;
    for (Ship& s : world.ships) {
        if (s.id == on || s.rides || !capital(s.kind) || s.dying > 0 || s.hull <= 0) continue;
        if (const double at = enters(b, t, s); at < b.length) b.length = at, met = &s;
    }
    if (b.through > 0 || (was > 0 && !met && was < b.length - 1)) b.through += kStep;
    if (b.through > 0 && !met) b.length = std::min(was + kShootsAt * kStep, kDepth);
    const auto costs = [&](Ship& s, float points) {
        const ShipNumbers& n = t.ships[static_cast<size_t>(s.kind)];
        const float left = points - s.shield * n.shield;
        s.shield = std::max(0.0f, s.shield - points / n.shield), s.unhurt = 0, s.hurt_by = on;
        if (left > 0) s.hull = std::max(0.0f, s.hull - left / n.hull);
    };
    const bool shows = std::floor(b.since * 12) != std::floor((b.since - kStep) * 12);
    if (met) {
        costs(*met, static_cast<float>(kStep) * (giant(met->kind) ? t.great.giant : t.great.large));
        const glm::dvec3 at = b.from + b.way * b.length;
        if (met->hull <= 0 && !giant(met->kind)) met->cut = true, met->cut_at = static_cast<float>((glm::inverse(stands(*met)) * (at - met->place)).z);      // two halves are left of it (wrecks.h)
        if (shows) events.push_back({.what = Event::What::HitHull, .ship = met->id, .other = on, .from = b.from, .at = at, .normal = glm::vec3(-b.way), .strength = 60});
    }
    for (Ship& s : world.ships) {
        if (s.id == on || s.rides || capital(s.kind) || !flies(s.kind)) continue;
        const double wide = static_cast<double>(t.great.radius) + 0.35 * static_cast<double>(t.ships[static_cast<size_t>(s.kind)].length);
        if (beside(b, s.place, b.length) < wide) costs(s, t.great.points * static_cast<float>(kStep));
    }
}
// book-end: great
