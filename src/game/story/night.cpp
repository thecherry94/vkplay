#include "game/story/night.h"

#include "game/journey.h"
#include "game/sim/hull.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>
#include <utility>

using glm::dquat;
using glm::dvec3;
using Act = Night::Beat;

namespace {

constexpr dvec3 kHers = {0, 0, -1};                        // the way the Meridian goes
constexpr double kHerSpeed = 14;
constexpr dvec3 kFallsOut = {-740, 290, -1350}, kStays = {-560, 215, -2050};      // the black one: where it comes to rest from, and where it is then
constexpr dvec3 kOsprey = {-210, 20, -1010}, kAcross = {-1, 0, -0.22};       // she lies across its way, and shows it her side
constexpr float kItsParts = 0.55f;                         // how good its small guns, the mouth and the generators are for their kind: since it moves as something heavy does its guns know how fast they are, and hit
constexpr double kQuiet = 5;                              // seconds, for whoever begins with it
constexpr double kStands = 6.5;                            // seconds until all of the black one is out of its tear
// Its thrusters: how quickly it would swing to and fro about its place and its way without damping, in radians a second, the share of the damping that would let it stop without going too far, and the most they can do.
constexpr double kSwings = 0.30, kTurnSwings = 0.42, kDamped = 0.62, kPushMost = 11, kTurnMost = 2.2, kKicksBack = 7;       // m/s^2, degrees/s^2, m/s^2
// Seconds after which a beat ends in any case.
constexpr double kLongest[kNightBeats] = {38, 110, 20, 40, 75, 200, 200, 70, 90, 19};

Ship* find(Journey& j, uint32_t id) { return id ? world_find(j.fight.world, id) : nullptr; }
bool lives(const Journey& j, uint32_t id)
{
    const Ship* s = id ? world_find(j.fight.world, id) : nullptr;
    return s && s->hull > 0 && s->dying <= 0;
}
int small_ones(const World& world, uint8_t side) { return static_cast<int>(std::ranges::count_if(world.ships, [&](const Ship& s) { return s.side == side && flies(s.kind) && !capital(s.kind); })); }
dquat looks(const dvec3& way) { return glm::quatLookAt(glm::normalize(way), dvec3(0, 1, 0)); }

// So many raiders, out of fast flight, from beside the black one.
void wave_comes(Journey& j, const std::vector<ShipKind>& kinds, Rank rank, const dvec3& from, std::vector<Event>& events)
{
    Fight& f = j.fight;
    const Ship* me = world_find(f.world, f.player);
    const dvec3 to = me ? me->place : j.night.middle;
    for (const ShipKind kind : kinds) {
        if (small_ones(f.world, kTheirs) + small_ones(f.world, kOurs) >= kMostSmall) return;
        const dvec3 at = from + chance_ball(f.world.chance) * 260.0, way = glm::normalize(to - at);
        Ship& s = world_add(f.world, f.tuning, kind, kTheirs, at, looks(way));
        s.speed = way * 260.0, s.throttle = 1, s.made = kMadeBy[static_cast<size_t>(rank)], s.comes = kFallsOutFor;
        events.push_back({.what = Event::What::Arrival, .ship = s.id, .from = at, .at = at, .normal = glm::vec3(way), .strength = 18});
        fight_joins(f, s.id, kFliesBy[static_cast<size_t>(rank)], 0);
    }
    f.purse = kPurseBy[static_cast<size_t>(rank)];
}

void stranger_comes(Journey& j, std::vector<Event>& events)
{
    Night& n = j.night;
    World& w = j.fight.world;
    n.stranger = capital_add(w, j.fight.tuning, ShipKind::Stranger, kTheirs, n.middle + kFallsOut, looks(dvec3(1, 0, 0.25)));
    find(j, n.stranger)->shield = 0;                        // all it has goes into its beam
    const auto rides = [&](ShipKind kind, const dvec3& at) {
        Ship& s = world_add(w, j.fight.tuning, kind, kTheirs, {});
        s.rides = n.stranger, s.mount = at, s.shield = 0;
        return s.id;
    };
    n.mouth = rides(ShipKind::GreatMouth, {0, 0, -104});
    n.shielders = {rides(ShipKind::Shielder, {31, 20.6, -168}), rides(ShipKind::Shielder, {-31, 20.6, -168})};
    n.beam = {.mouth = n.mouth};
    riders_stow(w, n.stranger);
    for (Ship& s : w.ships) if (s.id == n.stranger || s.rides == n.stranger) s.comes = 6.5f;       // until it stands before its tear
    for (Ship& s : w.ships) if (s.rides == n.stranger) s.made = kItsParts;
    for (const Ship& s : std::vector<Ship>(w.ships)) if (s.rides == n.stranger && s.kind == ShipKind::Mounted) fight_joins(j.fight, s.id, s.mount.z < -200 ? 0.5f : 0.15f, 0);      // those on the prongs look after the mouth, the others are there for larger ones than him
    const dvec3 at = n.middle + kFallsOut;
    events.push_back({.what = Event::What::Arrival, .ship = n.stranger, .from = at, .at = at, .normal = {0, 0, 1}, .strength = 700});
}

dvec3 she_at(const Journey& j) { return j.night.middle + kHers * (kHerSpeed * j.night.all); }
// Nobody steers giants: they are where their way says. The black one turns its bow to whoever its beam is meant for.
void giants_move(Journey& j)
{
    Night& n = j.night;
    if (Ship* she = find(j, n.meridian); she && she->dying <= 0) she->place = n.middle + kHers * (kHerSpeed * n.all), she->speed = kHers * kHerSpeed, she->rest = {}, she->facing = looks(kHers), she->spin = {};
    if (Ship* it = find(j, n.stranger)) {
        // book-begin: thrusters
        // It weighs millions of tonnes and has thrusters, and one is to see both. Something on board knows where it is to be and which way it is to look, and says to the thrusters how much; they can only do so much. So it
        // sets off slowly, begins to brake too late, goes a little too far and comes back (Philipp, 2026-12-30: "looks like it is driving on rails [...] and not PID controlled by thrusters or whatever").
        const double t = n.beat == Act::FallsOut ? n.since : 1e9;
        const bool comes = t < kStands;                     // it falls out of fast flight, bow ahead (scenes/space/arrivals.h)
        const dvec3 hers = kHers * kHerSpeed, goal = n.middle + hers * n.all + (comes ? kFallsOut : kStays);
        auto& h = n.heavy;
        if (comes || h.place == dvec3(0)) h = {goal, hers, {}, comes ? it->facing : looks(she_at(j) - goal)}, n.turns = n.pushes = {};
        else {
            const Ship* whom = find(j, n.beam.state == GreatBeam::State::Rests || n.beam.state == GreatBeam::State::Broken ? n.meridian : n.beam.whom);
            const bool holds = !whom || n.beam.state == GreatBeam::State::Glows || n.beam.state == GreatBeam::State::Burns;       // it keeps its line while it burns
            const dvec3 looks_to = holds && glm::length(n.beam.way) > 0.5 ? n.beam.way : whom ? glm::normalize(whom->place - h.place) : h.facing * dvec3(0, 0, -1);
            const auto most = [](const dvec3& v, double limit) { const double l = glm::length(v); return l > limit ? v * (limit / l) : v; };
            dvec3 pushed = most((goal - h.place) * (kSwings * kSwings) - (h.speed - hers) * (2 * kDamped * kSwings), kPushMost);
            dquat off = glm::inverse(h.facing) * looks(looks_to);
            if (off.w < 0) off = -off;
            const double half = std::acos(std::clamp(off.w, -1.0, 1.0)), s = std::sin(half);
            const dvec3 lacks = s > 1e-9 ? dvec3(off.x, off.y, off.z) * (2 * half / s) : dvec3(0);
            const dvec3 turned = most(lacks * (kTurnSwings * kTurnSwings) - h.spin * (2 * kDamped * kTurnSwings), glm::radians(kTurnMost));
            n.pushes = glm::vec3(glm::inverse(h.facing) * pushed / kPushMost), n.turns = glm::vec3(turned / glm::radians(kTurnMost));
            if (n.beam.state == GreatBeam::State::Burns) pushed -= n.beam.way * kKicksBack;                       // its own beam throws it back
            h.speed += pushed * kStep, h.place += h.speed * kStep, h.spin += turned * kStep;
            if (const double angle = glm::length(h.spin) * kStep; angle > 1e-12) h.facing = glm::normalize(h.facing * glm::angleAxis(angle, glm::normalize(h.spin)));
        }
        it->place = h.place, it->speed = h.speed, it->facing = h.facing, it->spin = glm::vec3(h.spin), it->rest = {};
        // book-end: thrusters
        for (Ship& s : j.fight.world.ships) {
            if (s.rides != it->id) continue;
            s.place = it->place + it->facing * s.mount;
            if (s.kind == ShipKind::GreatMouth) s.facing = it->facing;
        }
    }
    if (Ship* o = find(j, n.osprey); o && o->dying <= 0) o->place = n.middle + kHers * (kHerSpeed * n.all) + kOsprey, o->speed = kHers * kHerSpeed, o->rest = {}, o->facing = looks(kAcross), o->spin = {};
}

void begins(Journey& j, Act beat, std::vector<Event>& events)
{
    Night& n = j.night;
    n.beat = beat, n.since = 0;
    const dvec3 now = n.middle + kHers * (kHerSpeed * n.all);
    switch (beat) {
    case Act::Strays: wave_comes(j, {ShipKind::Light, ShipKind::Light}, Rank::Novices, now + dvec3(500, 200, -3600), events); break;
    case Act::FallsOut: stranger_comes(j, events); break;
    case Act::FirstBeam: (void)great_aims(n.beam, j.fight.world, n.osprey); break;
    case Act::Giants: n.next_wave = 1; break;
    case Act::Boats: if (Ship* me = find(j, j.fight.player)) me->spared = true; break;
    case Act::WayHome: n.next_wave = 9; if (Ship* me = find(j, j.fight.player)) me->spared = true; break;
    default: break;
    }
}

}   // namespace

std::vector<uint32_t> night_goals(const Night& n, const World& world)
{
    std::vector<uint32_t> out;
    if (n.beat == Act::Shields) for (const uint32_t b : n.shielders) if (const Ship* s = world_find(world, b); s && s->hull > 0) out.push_back(b);
    if (n.beat == Act::Mouth) if (const Ship* s = world_find(world, n.mouth); s && s->hull > 0) out.push_back(n.mouth);
    return out;
}

void night_begins(Journey& j, uint64_t seed, Act from)
{
    aside_put(j);
    Fight& f = j.fight;
    Night& n = j.night;
    n = {.on = true};
    j.here = {};
    f.grid = {}, f.chance = seed ^ 0x51f7u, f.world.chance = seed ^ 0x2545f491u, f.purse = kPurseBy[0];
    // High over Aster, where its day begins.
    const auto aster = std::ranges::find(j.system.bodies, "Aster", &Body::name);
    const dvec3 sun = aster != j.system.bodies.end() ? glm::normalize(-aster->place) : dvec3(1, 0, 0), aside = glm::normalize(glm::cross(sun, dvec3(0, 1, 0)));
    n.middle = aster != j.system.bodies.end() ? aster->place + glm::normalize(aside + 0.22 * sun + 0.12 * dvec3(0, 1, 0)) * (static_cast<double>(aster->radius) + 5.2e6) : dvec3(0);

    n.meridian = fight_capital(f, ShipKind::Meridian, kOurs, n.middle, looks(kHers), 0.5f);
    n.osprey = fight_capital(f, ShipKind::Goshawk, kOurs, n.middle + kOsprey, looks(kAcross), 0.5f);
    std::erase_if(f.pilots, [&](const Pilot& p) { return p.ship == n.meridian || p.ship == n.osprey; });        // nobody steers them
    fight_boards(f, ShipKind::Harrier);
    Ship& me = *world_find(f.world, f.player);
    me.place = n.middle + dvec3(330, 70, 640),               // behind and beside her: all of her lies before him
    me.facing = looks(kHers), me.speed = kHers * 60.0, me.throttle = 0.35f, me.hull = me.shield = 1, me.armed = 0, me.made = 1.3f;       // fresh from the yard
    me.arms = arms_built(ShipKind::Harrier), me.missiles = missiles_full(f.tuning, me, 0), me.flares = static_cast<uint32_t>(f.tuning.ships[static_cast<size_t>(ShipKind::Harrier)].flares), me.burst_more = 1, me.fitted = {};
    const dvec3 my = me.place;
    for (size_t i = 0; i < n.wing.size(); ++i) {
        Ship& w = world_add(f.world, f.tuning, ShipKind::Fighter, kOurs, my + dvec3(i ? 70 : -60, i ? 12 : -8, i ? 60 : 45), looks(kHers));
        w.speed = kHers * 60.0, n.wing[i] = w.id;
        fight_joins(f, w.id, f.tuning.pilot.friend_skill, f.player);
    }
    std::vector<Event> none;
    if (from > Act::Patrol) {                              // for looking: whatever was there by then
        n.all = 60;
        if (from >= Act::FallsOut) stranger_comes(j, none), find(j, n.stranger)->place = n.middle + kStays, find(j, n.stranger)->facing = looks(-kStays);
        if (from > Act::FirstBeam) std::erase_if(f.world.ships, [&](const Ship& s) { return s.id == n.osprey || s.rides == n.osprey; });
        if (from > Act::Shields) for (const uint32_t b : n.shielders) find(j, b)->hull = 0;
        if (from > Act::Mouth) find(j, n.mouth)->hull = 0, n.saved = true;
        if (Ship* me2 = find(j, f.player); me2) me2->place += kHers * (kHerSpeed * n.all);
        for (const uint32_t w : n.wing) find(j, w)->place += kHers * (kHerSpeed * n.all);
        if (from >= Act::Shields && from <= Act::Mouth) {                 // before its bow, a little aside
            const Ship& it = *find(j, n.stranger);
            const dvec3 at = it.place + kHers * (kHerSpeed * n.all) + it.facing * dvec3(430, 190, -880);
            Ship& me3 = *find(j, f.player);
            me3.place = at, me3.facing = looks(it.place + kHers * (kHerSpeed * n.all) + it.facing * dvec3(0, 0, -120) - at), me3.speed = me3.facing * dvec3(0, 0, -60);
        }
        std::erase_if(f.pilots, [&](const Pilot& p) { return !world_find(f.world, p.ship); });
        if (from == Act::FallsOut) std::erase_if(f.world.ships, [&](const Ship& s) { return s.id == n.stranger || s.rides == n.stranger; }), n.stranger = 0;
        begins(j, from, none);
        if (from == Act::FallsOut) {                       // a few quiet seconds to look around before it comes
            n.since = -kQuiet;
            for (Ship& s : f.world.ships) if (s.id == n.stranger || s.rides == n.stranger) s.comes += static_cast<float>(kQuiet);
        }
    }
    giants_move(j), riders_stow(f.world, n.meridian), riders_stow(f.world, n.osprey);
}

void night_leaves(Journey& j)
{
    j.night.on = false;
    aside_back(j);
}

// book-begin: beats
void night_step(Journey& j, const ShipInput& player, std::vector<Event>& events)
{
    Night& n = j.night;
    Fight& f = j.fight;
    if (n.ends) return;
    n.since += kStep, n.all += kStep;
    (void)std::exchange(j.hand, {});
    fight_step(f, n.beat == Act::Black || n.adrift > 0 ? ShipInput{} : input_cleaned(player), events);
    f.state = Fight::State::Runs, f.peace = true;
    great_step(n.beam, f.world, f.tuning, events);
    // A shield lies before the mouth, and two generators feed it: as long as one of them runs nothing gets through.
    const int guards = static_cast<int>(lives(j, n.shielders[0])) + static_cast<int>(lives(j, n.shielders[1]));
    if (Ship* m = find(j, n.mouth); m) m->shield = guards > 0 ? 1.0f : 0.0f, m->hull = guards > 0 ? 1.0f : m->hull;
    if (n.stranger) n.wound = static_cast<uint8_t>((lives(j, n.shielders[0]) ? 0 : 1) | (lives(j, n.shielders[1]) ? 0 : 2) | (lives(j, n.mouth) ? 0 : 4));
    giants_move(j);

    const bool late = n.since >= kLongest[static_cast<size_t>(n.beat)], she = lives(j, n.meridian);
    if (n.beat < Act::Black && !world_find(f.world, f.player)) return n.lost = n.beat < Act::WayHome, begins(j, Act::Black, events);

    // While they fight, it burns whenever it can, and raiders come three at a time.
    if (n.beat >= Act::Giants && n.beat <= Act::Mouth) {
        if (n.beam.state == GreatBeam::State::Rests && she && (n.beam.burnt < 2 ? n.beam.since > 14 : n.beam.since >= static_cast<double>(f.tuning.great.rests))) (void)great_aims(n.beam, f.world, n.meridian);
        n.next_wave -= kStep;
        if (n.next_wave <= 0 && small_ones(f.world, kTheirs) <= 1) {
            using enum ShipKind;
            const std::vector<ShipKind> kWaves[] = {{Light, Light, Light}, {Lancer, Light, Light}, {Gnat, Gnat, Gnat, Gnat}, {Light, Light, Lancer}};
            const Ship* it = find(j, n.stranger);
            wave_comes(j, kWaves[static_cast<size_t>(n.waves) % 4], Rank::Novices, (it ? it->place : n.middle) + dvec3(300, 260, 700), events);
            ++n.waves, n.next_wave = n.beat == Act::Giants ? 26 : 45;
        }
    }
    switch (n.beat) {
    case Act::Patrol: if (late) begins(j, Act::Strays, events); break;
    case Act::Strays: if (late || (n.since > 6 && small_ones(f.world, kTheirs) == 0)) begins(j, Act::FallsOut, events); break;
    case Act::FallsOut: if (late) begins(j, Act::FirstBeam, events); break;
    case Act::FirstBeam:
        if (Ship* o = find(j, n.osprey); o && late) o->hull = 0;
        if (late || (n.beam.burnt > 0 && !find(j, n.osprey))) begins(j, Act::Giants, events);
        break;
    case Act::Giants: if (late || (n.waves > 0 && n.since > 25 && small_ones(f.world, kTheirs) == 0)) begins(j, guards > 0 ? Act::Shields : Act::Mouth, events); break;
    case Act::Shields: if (guards == 0) begins(j, Act::Mouth, events); break;
    default: break;
    }
    if (n.beat >= Act::Giants && n.beat <= Act::Mouth) {
        // Her end, or the end of its beam: then her people get out while she burns.
        if (n.stranger && !lives(j, n.mouth)) n.saved = she, begins(j, Act::Boats, events);
        else if (!she) begins(j, Act::Boats, events);
        else if (n.beat != Act::Giants && n.since >= kLongest[static_cast<size_t>(n.beat)]) find(j, n.meridian)->hull = 0;       // `late` may be that of the beat before
    } else if (n.beat == Act::Boats && late) {
        if (Ship* s = find(j, n.meridian); s && s->dying <= 0) s->hull = 0;
        begins(j, Act::WayHome, events);
    } else if (n.beat == Act::WayHome) {
        if ((n.next_wave -= kStep) <= 0 && n.next_wave > -1) {
            using enum ShipKind;
            const Ship* me = world_find(f.world, f.player);
            wave_comes(j, {Lancer, Light, Light}, Rank::Aces, me->place - glm::normalize(me->facing * dvec3(0, 0, -1)) * 1900.0 + dvec3(0, 300, 0), events), n.next_wave = -10;
        }
        // Nobody gets home that night. When his ship has had enough its engines stop, and whoever hunted him takes him for dead and leaves.
        Ship* me = world_find(f.world, f.player);
        if (n.adrift <= 0 && n.since > 14 && (me->hull <= kSparedAt + 0.01f || n.since > 42)) {
            n.adrift = kStep;
            events.push_back({.what = Event::What::Explosion, .ship = me->id, .from = me->place, .at = me->place + me->facing * dvec3(0, 0.4, 13), .strength = 9});
            events.push_back({.what = Event::What::PartOut, .ship = me->id, .strength = 0});
        }
        if (n.adrift > 0) {
            n.adrift += kStep;
            me->hull = kSparedAt, me->shield = 0, me->throttle = 0, me->boosts = false, me->parts[0] = me->parts[1] = 0, me->spin = {0.10f, 0.06f, 0.17f};
            me->speed *= 1 - 0.15 * kStep;
            for (Ship& s : f.world.ships)
                if (s.side == kTheirs && flies(s.kind) && !giant(s.kind)) s.speed = glm::normalize(s.place - me->place + dvec3(0, 300, 0)) * (260.0 + 150 * n.adrift), s.facing = looks(s.speed), s.boosts = true;
            std::erase_if(f.pilots, [&](const Pilot& p) { const Ship* s = world_find(f.world, p.ship); return s && s->side == kTheirs && flies(s->kind); });
            if (n.adrift > 5) std::erase_if(f.world.ships, [&](const Ship& s) { return s.side == kTheirs && flies(s.kind) && !giant(s.kind); });
            if (n.adrift > 12) return begins(j, Act::Black, events);
        }
    } else if (n.beat == Act::Black && late) n.ends = true;
}
// book-end: beats

std::vector<std::string> night_epilogue(const Night& n)
{
    std::vector<std::string> out;
    out.push_back(n.saved ? "912 people got out of the Meridian." : "Nobody got out of the Meridian.");
    out.push_back(n.saved ? "They were told that a pilot had broken the beam. Nobody could tell them who." : n.wound ? "The black ship left with a scar. Nobody has seen it since." : "The black ship left as it had come. Nobody has seen it since.");
    out.push_back("You were found four days later, adrift, with eleven minutes of air.");
    return out;
}

int night_kept(const Night& n) { return 1 | n.wound << 1 | (n.saved ? 16 : 0); }

Saved career_begins(const Night& n)
{
    Saved s;
    s.credits = 140, s.owes = kFirstDebt, s.berth = "Tarn", s.night = night_kept(n);
    s.fighter = kFirstShip, s.arms = arms_built(kOwn[kFirstShip].kind), s.sparrow = false;
    return s;
}
