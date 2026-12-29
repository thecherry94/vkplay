#include "game/sim/drive.h"

#include "game/sim/burst.h"
#include "game/sim/flight.h"
#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kGrows = 1.2;          // the speed grows by no more than e to this in a second: one sees oneself leaving
constexpr double kThrown = 2.4;         // and to this if the drive is charged
constexpr double kTurns = 0.5;          // of the ship's usual turning
constexpr double kLed = 50e3;           // metres above a ground
constexpr double kPassesPlaces = 1300;  // metres
// A place that one leaves behind holds one back less than one that lies ahead: who sets off wants to be off.
double leaves(double ahead, double metres) { return 1 + (metres < 1e5 ? 1.2 * std::max(0.0, -ahead) : 0.0); }

// As far as the nearest thing that lies ahead: a ground, a place. Something behind counts the less the more it lies behind.
double free_ahead(const System& s, const glm::dvec3& at, const glm::dvec3& nose)
{
    double way = 1e300;
    const auto counts = [&](const glm::dvec3& middle, double radius) {
        const glm::dvec3 off = middle - at;
        const double away = glm::length(off), ahead = glm::dot(off, nose) / std::max(away, 1.0);
        way = std::min(way, (away - radius) * (1 + 30 * std::max(0.0, 0.1 - ahead)));
    };
    for (const Body& b : s.bodies) counts(b.place, b.radius);
    for (const Place& p : s.places)
        if (p.held) counts(p.place, 0);
    return way;
}

// Metres to the nearest place, and which one that is.
std::pair<double, size_t> nearest_place(const System& s, const glm::dvec3& at, std::optional<size_t> goal = {})
{
    std::pair<double, size_t> near = {1e300, 0};
    for (size_t i = 0; i < s.places.size(); ++i)
        if (const double d = glm::distance(at, s.places[i].place); (s.places[i].held || goal == i) && d < near.first) near = {d, i};
    return near;
}

// Turns the nose to a place that it nearly looks at, by no more than so many degrees a second.
void holds_course(Ship& ship, const glm::dvec3& place)
{
    const glm::dvec3 nose = nose_of(ship), to = glm::normalize(place - ship.place), about = glm::cross(nose, to);
    const double sine = glm::length(about), angle = std::atan2(sine, glm::dot(nose, to));
    if (sine < 1e-9 || angle > glm::radians(kHoldsCourse)) return;
    ship.facing = glm::normalize(glm::angleAxis(std::min(angle, glm::radians(12.0) * kStep), about / sine) * ship.facing);
}

void lets_go(Drive& drive, Ship& ship)
{
    ship.speed = nose_of(ship) * std::min(drive.speed, kComesOutWith);
    ship.rest = {};
    const std::optional<size_t> goal = drive.goal;
    const double limit = drive.limit;
    const bool weak = drive.weak;
    drive = {}, drive.goal = goal, drive.limit = limit, drive.weak = weak;
}

}   // namespace

std::optional<size_t> flies_at(const Ship& ship, const System& s)
{
    std::optional<size_t> best;
    double most = std::cos(glm::radians(kFliesAt));
    for (size_t i = 0; i < s.places.size(); ++i) {
        if (!s.places[i].signal || s.places[i].gone) continue;
        if (const double d = glm::dot(glm::normalize(s.places[i].place - ship.place), nose_of(ship)); d > most) most = d, best = i;
    }
    return best;
}

DriveSays drive_pressed(Drive& drive, Ship& ship, const System& system)
{
    if (drive.state == Drive::State::On) return lets_go(drive, ship), DriveSays::LetsGo;
    if (drive.state == Drive::State::Loads) return drive.state = Drive::State::Off, drive.loaded = 0, DriveSays::Stops;
    if (drive.out_for > 0) return DriveSays::Out;
    if (nearest_place(system, ship.place).first < kNoDriveWithin) return DriveSays::TooClose;
    return drive.state = Drive::State::Loads, drive.loaded = 0, DriveSays::Loads;
}

void drive_hit(Drive& drive)
{
    if (drive.state == Drive::State::Loads) drive.loaded = std::max(0.0, drive.loaded - 1);
}

// book-begin: drive-step
DriveSays drive_step(Drive& drive, Ship& ship, const ShipInput& input, const System& system, const Tuning& tuning, bool& flies)
{
    flies = false;
    if (drive.state == Drive::State::Off) return DriveSays::Nothing;
    if (drive.state == Drive::State::Loads) {
        if ((drive.loaded += kStep * static_cast<double>(power_does(ship, power::kLoads))) < kDriveLoads) return DriveSays::Nothing;
        const std::optional<size_t> goal = drive.goal, awaited = drive.awaited;
        drive = {.state = Drive::State::On, .cruise = drive.cruise, .speed = std::max(glm::length(ship.speed), kComesOutWith), .goal = goal, .awaited = awaited, .limit = drive.limit, .weak = drive.weak};
        return DriveSays::Goes;
    }

    flies = true;
    drive.on_for += kStep;
    // The nose, as always but slower; whatever flight_step does to its place and speed is replaced.
    ShipInput steers;
    steers.turn = input.turn * static_cast<float>(kTurns), steers.turn.z = input.turn.z;
    const glm::dvec3 place = ship.place, rest = ship.rest;
    burst_ends(ship);
    flight_step(ship, steers, tuning.ships[static_cast<size_t>(ship.kind)]);
    ship.place = place, ship.rest = rest;
    // Whoever has chosen something else as his goal and flies at a signal means the signal.
    const std::optional<size_t> at = flies_at(ship, system), means = at ? at : drive.goal;
    if (glm::length(glm::vec2(input.turn)) < 0.10f) {
        if (drive.nearby) holds_course(ship, drive.nearby->at);
        else if (means) holds_course(ship, system.places[*means].place);
    }

    const Near ground = nearest_ground(system, ship.place);
    const auto [to_place, which] = nearest_place(system, ship.place, means);
    DriveSays says = DriveSays::Nothing;
    if (ground.above < kPassesClose * system.bodies[ground.body].radius) {
        if (drive.charged <= 0) says = DriveSays::Charged;
        drive.charged = kChargedFor;
    } else drive.charged = std::max(0.0, drive.charged - kStep);

    double way = drive.charged > 0 ? free_ahead(system, ship.place, nose_of(ship)) : std::min(ground.above, to_place * leaves(glm::dot(glm::normalize(system.places[which].place - ship.place), nose_of(ship)), to_place));
    if (means) way = std::min(way, glm::distance(ship.place, system.places[*means].place));
    if (drive.nearby) way = std::min(way, glm::distance(ship.place, drive.nearby->at));
    if (drive.awaited) way = std::min(way, std::max(glm::distance(ship.place, system.places[*drive.awaited].place) - kWaitsAt, 0.0));
    drive.speed = std::clamp(way * (drive.charged > 0 ? kShareCharged : drive.cruise ? kShareCruise : drive.weak ? kWeakShare * kShare : kShare), kComesOutWith, drive.speed * std::exp((drive.charged > 0 ? kThrown : kGrows) * kStep));
    if (drive.cruise) drive.speed = std::min(drive.speed, drive.weak ? kWeakCruise : kCruiseMost);
    drive.speed = std::min(drive.speed, std::max(drive.limit, kComesOutWith));
    ship.speed = nose_of(ship) * drive.speed;
    ship.throttle = 1;
    go_on(ship.place, ship.rest, ship.speed * kStep);

    if (drive.nearby && glm::distance(ship.place, drive.nearby->at) < drive.nearby->lets_go + 0.25 * drive.speed) return lets_go(drive, ship), DriveSays::LetsGo;
    // It lets go at a place that one is coming to, but not at the one that one has just left. Whoever has a goal flies past others, unless he would hit what stands there.
    if (nearest_ground(system, ship.place).above < kStaysAbove) return lets_go(drive, ship), DriveSays::Ground;
    if (const glm::dvec3 off = system.places[which].place - ship.place; glm::length(off) < (!drive.nearby && (!means || *means == which) ? kLetsGo : kPassesPlaces) && glm::dot(off, ship.speed) > 0) return lets_go(drive, ship), DriveSays::Arrives;
    return says;
}
// book-end: drive-step

double drive_time(double metres, bool charged)
{
    // Out and back in, each a way that grows by the same share every second, from kLetsGo to the middle.
    const double share = charged ? kShareCharged : kShare;
    return metres <= 2 * kLetsGo ? metres / kComesOutWith : 2 / share * std::log(metres / (2 * kLetsGo));
}

void keeps_off_the_ground(Ship& ship, const System& system)
{
    const Near near = nearest_ground(system, ship.place);
    if (near.above >= kLed) return;
    const glm::dvec3 up = glm::normalize(ship.place - system.bodies[near.body].place);
    const double sinks = -glm::dot(ship.speed, up), least = 60 * (1 - near.above / kLed);       // the lower, the more firmly
    if (sinks > -least) ship.speed += up * (sinks + least);
}
