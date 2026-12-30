#include "game/pilots/pilot.h"

#include "game/sim/ability.h"
#include "game/sim/burst.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/ways.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kPicksEngines = 0.75f;          // skill
constexpr double kDrawsWithin = 2000;         // metres to an enemy: his weapons are out before he is there

using glm::dvec3;

double seconds(const World& world) { return static_cast<double>(world.step) * kStep; }
dvec3 direction(const dvec3& v, const dvec3& otherwise)
{
    const double length = glm::length(v);
    return length > 1e-6 ? v / length : otherwise;
}
// Some direction that is square to this one, `turn` (0..1) of the way round.
dvec3 square_to(const dvec3& d, double turn)
{
    const dvec3 a = glm::normalize(glm::cross(d, std::abs(d.y) < 0.9 ? dvec3(0, 1, 0) : dvec3(1, 0, 0))), b = glm::cross(d, a);
    const double angle = turn * 2 * glm::pi<double>();
    return a * std::cos(angle) + b * std::sin(angle);
}

// How much farther away than from a fighter one has to stay from somebody: a corvette begins long before its middle.
double bulk_of(const Ship& ship, const Tuning& tuning) { return capital(ship.kind) ? static_cast<double>(ship_reach(ship, tuning)) : 0; }

// ---- Rocks ----------------------------------------------------------------------------------

// How far it is in that direction until a rock comes too close. All in 32 bits: `length` itself comes back if none does, and a longer number
// would be larger than its own rounded self every other time.
float free_for(const Ship& me, const RockGrid& rocks, const ShipNumbers& n, const dvec3& d, float length, bool inside)
{
    return ray_to_rock(rocks, me.place, d, length, n.length / 2 + (inside ? 3.0f : 12.0f));
}

// book-begin: way
// The direction closest to the wanted one in which nothing is in the way: that one, or else one of eight around it, further and further aside.
dvec3 way_round(const Ship& me, const RockGrid& rocks, const ShipNumbers& n, const dvec3& wanted, float length, bool inside)
{
    float farthest = free_for(me, rocks, n, wanted, length, inside);
    if (farthest >= length) return wanted;
    dvec3 best = wanted;
    for (const double aside : {6.0, 12.0, 25.0, 40.0, 60.0, 85.0, 120.0}) {
        const double along = std::cos(glm::radians(aside)), across = std::sin(glm::radians(aside));
        dvec3 found = {};
        double closest = -2;
        for (int k = 0; k < 8; ++k) {
            const dvec3 d = wanted * along + square_to(wanted, k / 8.0) * across;
            const float free = free_for(me, rocks, n, d, length, inside);
            if (free > farthest) farthest = free, best = d;
            // Among those that are free, the one that he flies to already.
            if (const double turn = glm::dot(d, direction(me.speed, nose_of(me))); free >= length && turn > closest) closest = turn, found = d;
        }
        if (closest > -2) return found;
    }
    return best;
}
// book-end: way

// ---- Hands --------------------------------------------------------------------------------------

// Turns the nose there, and leans into the turn as an aeroplane does.
void steer(ShipInput& in, const Ship& me, const dvec3& to)
{
    const dvec3 d = glm::inverse(me.facing) * to;        // ahead is -z
    const double aside = std::hypot(d.x, d.y), angle = std::atan2(aside, -d.z);
    const double hard = std::min(1.0, angle * 3);
    const double x = aside > 1e-6 ? d.x / aside : 0, y = aside > 1e-6 ? d.y / aside : 1;
    in.turn = {hard * y, -hard * x, -hard * x};
}

void fly_at(ShipInput& in, const Ship& me, double speed, const ShipNumbers& n)
{
    in.thrust.z = std::clamp((static_cast<float>(speed) / n.speed - me.throttle) * 20, -1.0f, 1.0f);
}

// The missile that will reach him first, and in how many seconds.
struct Danger {
    const Missile* missile = nullptr;
    double after = 1e9;
};
Danger danger_of(const World& world, const Ship& me)
{
    Danger d;
    for (const Missile& m : world.missiles) {
        if (m.target != me.id) continue;
        const dvec3 off = me.place - m.place;
        const double distance = glm::length(off), closing = glm::dot(m.speed - me.speed, off) / std::max(distance, 1.0);
        if (closing > 1 && distance / closing < d.after) d = {&m, distance / closing};
    }
    return d;
}

// The place behind a rock, seen from somebody. It moves as he does.
dvec3 behind(const Rock& rock, const ShipNumbers& n, const dvec3& from)
{
    return rock.place + direction(rock.place - from, dvec3(0, 1, 0)) * (static_cast<double>(rock.size) + n.length + 25);
}

void breaks_off(Pilot& p, const World& world, const Ship& me, const RockGrid& rocks, const Tuning& tuning)
{
    const double now = seconds(world);
    const Ship* from = world_find(world, p.whom);
    const dvec3 away = from ? direction(me.place - from->place, nose_of(me)) : nose_of(me);
    p.aim = Pilot::Aim::BreakOff;
    p.until = now + tuning.pilot.rest * chance_in(p.chance, 0.7, 1.3);
    p.rested = now;
    p.way_until = 0, p.behind = -1;
    // Past the other one and aside, not back the way he came: that would be a target that stands still.
    p.refuge = me.place + direction(nose_of(me) + square_to(away, chance_share(p.chance)) * 1.2 + away * 0.3, away) * 1500.0;
    if (p.inside && rocks.station) return void(p.refuge = way_aside(*rocks.station, me.place, from ? from->place : me.place, 110, 420, p.chance));      // round some corner
    p.offers = from && from->side != me.side && me.side != 0 ? now + static_cast<double>(tuning.fight.offers) : 0;
    if (me.kind == ShipKind::Lancer) {                  // straight on, and far
        p.refuge = me.place + direction(direction(me.speed, nose_of(me)) + square_to(nose_of(me), chance_share(p.chance)) * 0.25, away) * (kLancerFrom + 700);
        p.until = now + 9, p.offers = now + 2.5;
        return;
    }
    if (me.kind == ShipKind::Gnat) return void(p.until = now + chance_in(p.chance, 0.8, 1.8));
    if (me.kind == ShipKind::Bulwark) return void(p.until = now + chance_in(p.chance, 0.6, 1.2));
    // Now and then behind a large rock: the closest one, and rather one ahead than one for which he has to turn. Not always: whoever hunts them wants to see them.
    const bool hides = chance_share(p.chance) < static_cast<double>(tuning.pilot.hides);
    thread_local std::vector<uint32_t> beside;
    beside.clear();
    if (hides) rocks.rocks_beside(me.place, me.place, 2500, beside);
    double best = 1e300;
    for (const uint32_t i : beside) {
        const Rock& rock = rocks.rocks[i];
        const dvec3 off = rock.place - me.place;
        const double distance = glm::length(off) - static_cast<double>(rock.size), cost = distance * (1.6 - glm::dot(direction(off, nose_of(me)), nose_of(me)));
        if (rock.size < 25 || distance < 60 || cost > best) continue;
        best = cost;
        p.behind = i;
        p.refuge = behind(rock, tuning.ships[static_cast<size_t>(me.kind)], from ? from->place : me.place);
    }
    // Long enough to get there, if it is not too far.
    if (best < 1e300) p.until = std::max(p.until, now + std::min(glm::length(p.refuge - me.place) / 250 + 1, 2.2 * static_cast<double>(tuning.pilot.rest)));
}

}   // namespace

bool attacks(const Pilot& pilot) { return pilot.aim == Pilot::Aim::Attack || pilot.aim == Pilot::Aim::Help; }

void pilot_forgets(Pilot& pilot, const World& world)
{
    // Whoever has gone dark is lost to everybody but his own side.
    const Ship *whom = world_find(world, pilot.whom), *me = whom ? world_find(world, pilot.ship) : nullptr;
    if (pilot.whom && (!whom || (me && hidden(*whom) && whom->side != me->side))) {
        pilot.whom = 0;
        if (attacks(pilot)) pilot.aim = Pilot::Aim::Position, pilot.until = 0;
    }
}

ShipInput pilot_fly(Pilot& p, const World& world, const RockGrid& rocks, const Tuning& tuning)
{
    ShipInput in;
    const Ship* found = world_find(world, p.ship);
    if (!found) return in;
    const Ship& me = *found;
    const Ship* target = world_find(world, p.whom);
    const ShipNumbers& n = tuning.ships[static_cast<size_t>(me.kind)];
    const PilotNumbers& numbers = tuning.pilot;
    const double now = seconds(world), clumsy = 1 - static_cast<double>(p.skill);
    using Aim = Pilot::Aim;

    // ---- What his eyes and hands do, whether he shoots or not
    if (now >= p.wobble_until) {
        const dvec3 any = chance_ball(p.chance);
        p.wobble_to = {any.x, any.y};
        p.wobble_until = now + chance_in(p.chance, 0.25, 0.7);
    }
    p.wobble += (p.wobble_to - p.wobble) * (kStep / 0.25);
    const double late = static_cast<double>(numbers.late) * clumsy + 0.05;
    if (target) p.seen_speed += (target->speed - p.seen_speed) * (1 - std::exp(-kStep / late));

    // ---- His weapons are out as long as somebody he may shoot at is close.
    in.armed = std::ranges::any_of(world.ships, [&](const Ship& s) {
        const bool enemy = s.side != me.side && (!on_rails(s.kind) || s.id == p.whom);
        const dvec3 off = s.place - me.place;
        return enemy && glm::dot(off, off) < kDrawsWithin * kDrawsWithin;
    });

    // ---- What is he up to?
    const Danger danger = danger_of(world, me);
    if (danger.missile && p.aim != Aim::Dodge) {
        // Each missile meets him at another moment of his attention. The right one is 0.6 to 1.7 s before the hit.
        uint64_t luck = danger.missile->id * 0x9e3779b97f4a7c15ull ^ me.id;
        const double notices = 1.1 + (chance_share(luck) - 0.5) * (1.2 + 3 * clumsy);
        if (me.flares > 0 && me.flare_wait <= 0 && danger.after < notices + 0.4 && chance_share(luck) < 0.5) {
            in.flare = true;
        } else if (danger.after < notices) {
            p.aim = Aim::Dodge, p.until = now + 1.3, p.rested = now;
            p.refuge = square_to(direction(danger.missile->speed, nose_of(me)), chance_share(luck));      // a direction here, not a place
            p.way_until = 0;
        }
    }
    // Under fire and without a shield, somebody with experience blinds the guns that follow him by themselves; within a second or so.
    if (!danger.missile && p.skill >= kThrowsFlares && me.unhurt < 0.2f && me.shield < 0.3f && me.flares > 0 && me.flare_wait <= 0 && chance_share(p.chance) < 0.01) in.flare = true;
    if (p.aim == Aim::Dodge && now >= p.until) breaks_off(p, world, me, rocks, tuning), p.until = now + 1;
    if (attacks(p) && target) {
        const dvec3 off = target->place - me.place;
        const double distance = glm::length(off), closing = glm::dot(me.speed - target->speed, off) / std::max(distance, 1.0);
        // Under fire without a shield he leaves, within a second or so. Not before he has shot himself, and not
        // when he has nothing left to lose: or some never shoot, and others never fall.
        // A Lancer who has not got him before his nose by now goes out again for a new run.
        const bool missed = me.kind == ShipKind::Lancer && distance < 0.4 * kLancerFrom && glm::dot(nose_of(me), direction(off, nose_of(me))) < 0.8;
        const bool beaten = p.has_shot && me.unhurt < 0.2f && me.shield < 0.25f && me.hull > 0.35f && chance_share(p.chance) < 0.01;
        if (distance > static_cast<double>(numbers.reach)) p.until = std::max(p.until, now + 0.7 * static_cast<double>(numbers.run));      // it begins when he is there
        if (!p.has_shot) p.until = std::max(p.until, now + 2);                                    // and is not over before he has shot
        const double close = me.kind == ShipKind::Gnat ? 0.4 * static_cast<double>(tuning.pilot.close) : static_cast<double>(tuning.pilot.close);
        if (me.kind == ShipKind::Bulwark && now >= p.until && p.has_shot) p.until = now + 0.5 * static_cast<double>(numbers.run);      // he stays, until somebody is too close
        if (now >= p.until || distance < close + bulk_of(*target, tuning) + std::max(closing, 0.0) * (capital(target->kind) ? 0.9 : 0.45) || beaten || missed) breaks_off(p, world, me, rocks, tuning);
    }
    if (!attacks(p)) p.lit = 0;
    if (p.aim == Aim::BreakOff && now >= p.until) p.aim = Aim::Position, p.until = now + chance_in(p.chance, 0, 1.5);

    // ---- Where to, and how fast?
    const dvec3 nose = nose_of(me);
    dvec3 wanted = nose + square_to(nose, 0) * 0.2;        // with nobody left he flies in circles
    double speed = 0.75 * n.speed, way_to_go = 1e9;
    bool hurries = false;
    if (attacks(p) && target) {
        const dvec3 off = target->place - me.place;
        const double distance = glm::length(off);
        wanted = direction(lead_place(me, *target, static_cast<double>(shells_of(tuning, me).speed)) - me.place, nose);
        if (me.kind == ShipKind::Lancer) {
            // First he turns, and then he comes as fast as he can, and does not wait for anybody.
            const bool lined_up = glm::dot(nose, wanted) > 0.97;
            speed = lined_up ? static_cast<double>(n.speed) : 0.6 * n.speed, hurries = lined_up, way_to_go = lined_up ? 1e9 : distance;
        } else if (me.kind == ShipKind::Bulwark) {
            speed = std::clamp((distance - 420 - bulk_of(*target, tuning)) * 0.4, 0.0, static_cast<double>(n.speed)), way_to_go = distance;
            hurries = distance > 1.4 * numbers.reach;
        } else {
        // Not faster than needed to stay behind somebody, or he is past him at once.
        const double its_speed = glm::dot(target->speed, off / std::max(distance, 1.0));
        speed = std::clamp(its_speed + (distance - (me.kind == ShipKind::Gnat ? 120 : 250) - bulk_of(*target, tuning)) * 0.6, 0.4 * n.speed, static_cast<double>(n.speed));
        hurries = distance > (me.kind == ShipKind::Gnat ? 450.0 : 0.9 * static_cast<double>(numbers.reach)), way_to_go = distance;
        }
    } else if (p.aim == Aim::Dodge) {
        wanted = p.refuge, speed = n.speed, hurries = true;
    } else if (p.aim == Aim::BreakOff && now < p.offers) {
        wanted = direction(me.speed, nose), speed = 0.9 * n.speed, way_to_go = 600;       // straight on, his engines towards whoever he has attacked
    } else if (p.aim == Aim::BreakOff) {
        if (p.behind >= 0 && target) p.refuge = behind(rocks.rocks[static_cast<size_t>(p.behind)], n, target->place);
        const dvec3 off = p.refuge - me.place;
        // Never straight: he winds about his way.
        const double turn = now * 0.45 + static_cast<double>(me.id % 7) / 7;
        wanted = direction(direction(off, nose) + square_to(direction(off, nose), turn - std::floor(turn)) * 0.45, nose);
        speed = std::clamp(glm::length(off), 0.3 * n.speed, static_cast<double>(n.speed));
        hurries = glm::length(off) > 500, way_to_go = glm::length(off);
    } else if (target && target->side != me.side && me.side != 0 && glm::length(target->speed) > 40) {
        // His turn comes soon: he gets before him, off to one side, where he is seen, and attacks from there.
        const double turn = static_cast<double>(me.id % 5) / 5 + 0.1;
        const dvec3 ahead = nose_of(*target), place = target->place + ahead * 950.0 + square_to(ahead, turn) * 520.0, off = place - me.place;
        wanted = direction(off, nose), hurries = glm::length(off) > 500, way_to_go = glm::length(off);
        speed = std::clamp(glm::dot(target->speed, wanted) + glm::length(off) * 0.5, 0.5 * n.speed, static_cast<double>(n.speed));
    } else if (target) {
        // Around him, at some distance.
        const dvec3 off = me.place - target->place;
        const double distance = glm::length(off), wants = target->side == me.side ? 250 : 900;
        const dvec3 out = direction(off, -nose), round = direction(glm::cross(dvec3(0.2, 1, 0.1), out), nose);
        wanted = direction(round + out * std::clamp((wants - distance) / wants, -3.0, 1.0), nose);
        hurries = distance > 2.5 * wants;
        speed = n.speed;
    }

    // book-begin: among-walls
    // ---- Among walls. Whoever he wants may be behind one: then he does not fly at him, but along the caves (sim/ways.h). The heavy ones are too wide for that.
    const Station* caves = rocks.station && rocks.station->ways && glm::distance(me.place, rocks.station->place) < static_cast<double>(rocks.station->shape->reach) + 400 ? &*rocks.station : nullptr;
    if (!caves || is_heavy(me.kind)) p.inside = p.his_inside = p.round = false;
    else if (now >= p.via_until) {
        p.via_until = now + chance_in(p.chance, 0.18, 0.28);
        p.inside = way_inside(*caves, me.place), p.his_inside = target && way_inside(*caves, target->place);
        p.round = false;
        if ((p.inside || p.his_inside) && p.aim != Aim::Dodge && (target || p.aim == Aim::BreakOff)) {
            const Route way = way_to(*caves, me.place, p.aim == Aim::BreakOff ? p.refuge : target->place, 0.5 * static_cast<double>(n.length));
            p.round = way.found && !way.straight, p.via = way.next, p.via_long = way.length;
        }
    }
    if (p.round) {
        way_to_go = glm::length(p.via - me.place), wanted = direction(p.via - me.place, nose), speed = n.speed, hurries = false;
        if (p.aim == Aim::Position && p.via_long < 260) speed = 0.12 * n.speed;             // not his turn: he waits round the corner
    } else if (p.inside && p.aim == Aim::BreakOff) wanted = direction(p.refuge - me.place, nose);
    if (p.inside) {
        // As fast as there is room, and slower while he turns.
        const double room = std::max(station_distance(*caves, me.place), 0.0);
        speed = std::min(speed, (42 + 1.9 * room) * std::clamp(glm::dot(nose, wanted) * 1.2, 0.35, 1.0)), hurries = false;
    }
    // book-end: among-walls

    // ---- Not into a rock. He looks around fifteen times a second.
    const double fast = std::max(glm::length(me.speed), 60.0);
    if (now >= p.way_until) {
        double distance = fast * 2.2, least = 120;
        if (attacks(p) && target) {
            // Whoever is before his guns keeps his nose there as long as he can: he goes round what is close, not what will be.
            const dvec3 off = target->place - me.place;
            const float line = static_cast<float>(glm::length(off));
            distance = std::min(distance, glm::length(off));
            if (line < numbers.reach && ray_to_rock(rocks, me.place, direction(off, nose), line) >= line) distance = std::min(distance, fast * 1.1), least = 50;
        }
        if (p.inside) distance = std::min({distance, fast * 1.3, std::max(way_to_go, 30.0)}), least = 30;
        p.way = way_round(me, rocks, n, wanted, static_cast<float>(std::max(distance, least)), p.inside);
        p.way_until = now + chance_in(p.chance, 0.05, 0.08);
        const float room = std::min(static_cast<float>(way_to_go), 1.5f * n.boost);
        p.way_is_long = hurries && free_for(me, rocks, n, p.way, room, p.inside) >= room;
        if (p.way == wanted) p.way = {};                  // nothing in it: he follows what he wants in every step
    }
    const bool goes_round = p.way != dvec3(0);
    steer(in, me, goes_round ? p.way : wanted);
    // Whoever has burst away is followed the same way. Only then: raiders who burst into every fight left a person 20 seconds less of it, and fewer shots that hit (check_hand).
    in.burst = n.burst > 0 && target && (p.hunts || (target->charges < tuning.burst.charges && (me.side != 0 || target->side == me.side))) &&      // a friend keeps up with friends, and leaves nobody alone for a raider
               !p.inside && !goes_round && me.charges >= 1 && glm::distance(me.place, target->place) > burst_reach(me, n) + 700 && glm::dot(nose, wanted) > 0.985;
    in.boost = (p.aim == Aim::Dodge && !p.inside) || (p.way_is_long && glm::dot(nose, goes_round ? p.way : wanted) > 0.9);
    fly_at(in, me, goes_round ? std::min(speed, 0.7 * n.speed) : speed, n);

    // Whatever he is about to touch, he slides away from.
    const dvec3 ahead = direction(me.speed, nose);
    uint32_t which = 0;
    const float soon = static_cast<float>(fast * 1.2);
    dvec3 push = {};
    if (const float free = ray_to_rock(rocks, me.place, ahead, soon, n.length / 2 + (p.inside ? 2.0f : 6.0f), &which); free < soon) {
        const dvec3 off = is_station(which) ? normal_of(rocks, which, me.place + ahead * static_cast<double>(free)) : me.place - rocks.rocks[which].place;
        push = direction(off - ahead * glm::dot(off, ahead), square_to(ahead, 0));
        in.boost = false;
        if (static_cast<double>(free) < fast * 0.7) in.thrust.z = -1;
    }
    for (const Ship& other : world.ships) {
        if (other.id == me.id) continue;
        const dvec3 off = me.place - other.place, passing = me.speed - other.speed;
        const double t = std::clamp(-glm::dot(off, passing) / std::max(glm::dot(passing, passing), 1.0), 0.0, 1.0);
        const dvec3 then = off + passing * t;
        if (!other.rides && glm::length(then) < static_cast<double>(n.length) + 14 + bulk_of(other, tuning)) push += direction(then, square_to(ahead, 0.25));
    }
    if (push != dvec3(0)) {
        const dvec3 own = glm::inverse(me.facing) * direction(push, nose);
        in.thrust.x = static_cast<float>(own.x), in.thrust.y = static_cast<float>(own.y);
    }

    // ---- Triggers
    if (attacks(p) && target) {
        // book-begin: aim
        // He aims at where the other would be if he had gone on as he believes, and his hand wobbles.
        Ship believed = *target;
        believed.speed = p.seen_speed;
        believed.place -= (target->speed - p.seen_speed) * late;
        // The best of them do not shoot at a ship but at its engines, one after the other.
        if (const ShipParts& parts = tuning.hulls.parts[static_cast<size_t>(target->kind)]; p.skill > kPicksEngines && target->shield < 0.15f)
            for (size_t i = 0; i < parts.size(); ++i)
                if (parts[i].kind == PartKind::Engine && target->parts[i] > 0) { believed.place += part_place(*target, parts[i]) - target->place; break; }
        const dvec3 gun_at = lead_place(me, believed, static_cast<double>(shells_of(tuning, me).speed));
        const double distance = glm::length(believed.place - me.place);
        // The laser needs no lead, the gun does: whichever does more, now.
        const bool for_hull = target->shield < 0.15f;
        const dvec3 at = for_hull ? gun_at : believed.place;
        const double misses = glm::radians(static_cast<double>(numbers.wobble)) * clumsy * distance;
        const dvec3 to = direction(at - me.place, nose), up = square_to(to, 0), side = glm::cross(to, up);
        in.aim = aim_at(me, at + (up * p.wobble.x + side * p.wobble.y) * misses);
        // book-end: aim
        const bool in_front = glm::dot(nose, to) > std::cos(glm::radians(static_cast<double>(kAimCone)));
        const float line = static_cast<float>(glm::length(target->place - me.place));
        if (me.kind == ShipKind::Lancer) {                  // everybody sees that he is about to: his lamp goes on long before he is close enough
            in.glows = in_front && distance < kLancerFrom + 900;
            p.lit = in.glows ? p.lit + kStep : 0;
        }
        if (in_front && (me.kind != ShipKind::Lancer || p.lit >= kLancerShows) && distance < static_cast<double>(numbers.reach) && ray_to_rock(rocks, me.place, direction(target->place - me.place, nose), line) >= line) {
            in.first = !for_hull || me.heat < 0.6f;
            in.second = for_hull || distance < 0.6 * static_cast<double>(numbers.reach);
        }
        p.has_shot |= in.first || in.second;
        const auto after_him = std::ranges::count_if(world.missiles, [&](const Missile& m) { return m.target == target->id; });
        in.missile = me.lock >= missile_of(tuning, me).lock && distance > 450 && after_him < static_cast<int>(tuning.fight.missiles) && chance_share(p.chance) < kStep / static_cast<double>(numbers.missile_every);
    }
    return in;
}
