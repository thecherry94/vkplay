#include "game/life/docking.h"

#include "game/sim/weapons.h"
#include "game/sim/burst.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <format>

using glm::dvec3;

namespace {

// In the hall of the harbour (tools/space/harbour.py): over the pad for guests, on the way there, before the mouth, and far out.
constexpr dvec3 kHall[] = {{0, 4, 1290}, {0, -4, 570}, {0, -14, 430}, {0, -112, 250}};
constexpr dvec3 kPad = {0, -125.5, 250};
constexpr TradeNumbers kFliesIn = {"", 15, 130, 15, 0, 0};
constexpr double kMoored = 500, kMooredAbove = 350;       // metres before the dock of a small station, and above it: within a quarter of an hour nobody comes closer than 140 metres there, and right before the docks tankers fly
constexpr double kCastsOff = 7;                 // seconds
constexpr double kSettles = 3.2, kTurnsRound = 9;       // seconds

glm::dquat looking(const dvec3& way) { return glm::quatLookAt(glm::normalize(way), std::abs(glm::normalize(way).y) < 0.98 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)); }

// The line to a berth that the ship he flies now fits into; without points: there is none.
Docking way_in(const Journey& j, uint32_t post)
{
    const Post& p = j.traffic.life->posts[post];
    const Ship* me = world_find(j.fight.world, j.fight.player);
    Docking d{.state = Docking::State::ByHand, .post = post, .large = me && capital(me->kind)};
    const SmallStation* hall = harbour_of(j.system, j.traffic.place);
    if (p.kind == Post::Kind::Port && hall) {
        const Station h = station_at(hall->place, hall->looks);
        const dvec3 at = hall->place - j.system.places[j.traffic.place].place;
        if (d.large) {                                  // along the quay, and out again ahead
            for (const double far : {1100.0, 500.0, 200.0, 0.0}) d.way.push_back(at + h.stands * (kQuayAt + dvec3(-far, 0, kQuayClear)));
            d.way.push_back(at + h.stands * kQuayAt);
            d.dock = Docking::kQuay, d.out = -h.stands[0];
            return d;
        }
        for (const dvec3& w : kHall) d.way.push_back(at + h.stands * w);
        d.way.push_back(at + h.stands * kPad), d.out = h.stands[2];
        return d;
    }
    if (p.guest < 0) return d;
    const Dock& dock = p.docks[static_cast<size_t>(p.guest)];
    d.dock = p.guest, d.out = dock.out;
    if (d.large) for (const double far : {1900.0, 1200.0, 800.0, kMoored + 25, kMoored}) d.way.push_back(dock.at + dvec3(0, kMooredAbove, 0) + dock.out * far);
    else for (const double far : {900.0, 260.0, 60.0, 8.0, 0.0}) d.way.push_back(dock.at + dock.out * far);
    return d;
}

}   // namespace

void docking_lies(Journey& j, uint32_t post)
{
    Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me || !j.traffic.life) return;
    j.docking = way_in(j, post);
    if (j.docking.way.empty()) return void(j.docking = {});
    j.docking.state = Docking::State::Docked, j.docking.since = 0;
    me->place = j.system.places[j.traffic.place].place + j.docking.way.back(), me->facing = looking(-j.docking.out), me->speed = {}, me->rest = {}, me->spin = {}, me->throttle = 0, me->armed = 0;
    riders_stow(j.fight.world, j.fight.player);
}

// book-begin: boards
std::string docking_boards(Journey& j, bool corvette)
{
    Purse& p = j.purse;
    if (p.flies == corvette) return "You are in it.";
    if (corvette && !p.corvette) return "It is not yours.";
    if (j.docking.state != Docking::State::Docked || j.traffic.life->posts[j.docking.post].kind != Post::Kind::Port || !harbour_of(j.system, j.traffic.place)) return "Your other ship lies at the large station.";
    // What he carries comes along, if there is room for it.
    p.flies = corvette;
    if (hold_used(p) > hold_room(p) + 1e-9) return p.flies = !corvette, std::format("There is no room for {:.0f} t in it. Sell some of that first.", hold_used(p));
    std::swap(p.fuel, p.fuel_other);
    fight_boards(j.fight, corvette ? ShipKind::Petrel : kOwn[p.fighter].kind);
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.arms = arms_of(p), me.missiles = missiles_full(j.fight.tuning, me, p.racks);
    docking_lies(j, j.docking.post);
    return {};
}
std::string docking_takes(Journey& j, size_t which)
{
    Purse& p = j.purse;
    if (p.flies || !workshop_here(j)) return "Your ships are in the hall below the pads of Kestrel.";
    if (which >= kOwnShips || !owns(p, which)) return "It is not yours.";
    if (which == p.fighter) return "You are in it.";
    if (hold_used(p) > hold_of(p, which) + 1e-9) return std::format("There is no room for {:.0f} t in it. Sell some of that first.", hold_used(p));
    fighter_takes(p, which);
    fight_boards(j.fight, kOwn[which].kind);
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.arms = p.arms, me.missiles = missiles_full(j.fight.tuning, me, p.racks);
    const double since = j.docking.since;
    docking_lies(j, j.docking.post);
    j.docking.since = since;
    return {};
}
// book-end: boards

const SmallStation* harbour_of(const System& system, size_t place)
{
    const auto found = std::ranges::find_if(system.posts, [&](const SmallStation& s) { return s.near == place && s.kind == "harbour"; });
    return found == system.posts.end() ? nullptr : &*found;
}

const SmallStation* quay_of(const System& system, size_t place)
{
    const auto found = std::ranges::find_if(system.posts, [&](const SmallStation& s) { return s.near == place && s.kind == "quay"; });
    return found == system.posts.end() ? nullptr : &*found;
}

double docking_score(const Docking& d) { return d.all > 1 ? d.good / d.all : 0; }

// book-begin: docking
std::string docking_asks(Journey& j, uint32_t post)
{
    const Post& p = j.traffic.life->posts[post];
    if (feels(j.contact.standing[p.owner]) == Feels::Hostile) return "Not here, and not today. Turn around.";
    if (fight_enemies(j.fight) > 0) return "Not with a fight at your back. Come again when it is over.";
    if (const Ship* me = world_find(j.fight.world, j.fight.player); me && me->armed > 0) return "Not with your weapons out. Put them away and ask again.";
    Docking d = way_in(j, post);
    if (d.way.empty()) return "There is no berth for guests here.";
    j.docking = std::move(d);
    return {};
}
// book-end: docking

void docking_automatic(Journey& j)
{
    Docking& d = j.docking;
    if (d.state != Docking::State::ByHand) return;
    const Ship& me = *world_find(j.fight.world, j.fight.player);
    const dvec3 own = me.place - j.system.places[j.traffic.place].place, ahead = glm::length(me.speed) > 5 ? glm::normalize(me.speed) : nose_of(me);
    // To the beginning of the line, or into it where he is already, if he is close enough to it.
    size_t next = 0;
    while (next + 2 < d.way.size() && glm::dot(own - d.way[next], d.out) < 30 && glm::length(own - d.way[next] - glm::dot(own - d.way[next], d.out) * d.out) < 90) ++next;
    std::vector<dvec3> over = {own, own + ahead * 160.0, d.way[next]};
    course_goes_round(j.traffic.life->posts, over);
    over.insert(over.end(), d.way.begin() + static_cast<ptrdiff_t>(next) + 1, d.way.end() - 1);
    d.course = course_along(over);
    d.state = Docking::State::Automatic, d.since = 0, d.turned = me.facing;
}

void docking_ends(Journey& j)
{
    if (!j.traffic.life || j.docking.state == Docking::State::None) return;
    if (j.docking.state == Docking::State::Docked && j.docking.dock == Docking::kQuay) return void((j.docking.state = Docking::State::CastsOff, j.docking.since = 0));       // sideways first
    if (j.docking.state == Docking::State::Docked)
        if (Ship* me = world_find(j.fight.world, j.fight.player)) {
            // A push off the pad; from there on it is his.
            const std::vector<dvec3>& way = j.docking.way;
            const dvec3 leads = j.docking.dock == Docking::kPad ? glm::normalize(way[way.size() - 3] - way[way.size() - 2]) : j.docking.out;       // from the bottom of the hall up to its mouth
            // A large one lies in free space there, and has turned round meanwhile.
            if (j.docking.large) me->facing = looking(j.docking.out), me->speed = j.docking.out * 20.0;
            else me->place = j.system.places[j.traffic.place].place + way[way.size() - 2], me->facing = looking(leads);
            if (j.docking.large) { me->throttle = 0.2f, me->rest = {}, me->spin = {}, riders_stow(j.fight.world, j.fight.player); return void(j.docking = {}); }
            me->speed = leads * 25.0, me->throttle = 0.15f, me->rest = {}, me->spin = {};
        }
    j.docking = {};
}

bool docking_step(Journey& j)
{
    Docking& d = j.docking;
    Ship* me = world_find(j.fight.world, j.fight.player);
    if (d.state == Docking::State::None) return false;
    if (!me || !j.traffic.life || j.here != j.traffic.place || j.carried.tube >= 0) return docking_ends(j), false;
    const dvec3 middle = j.system.places[j.traffic.place].place, own = me->place - middle;
    d.since += kStep;
    const auto rests = [&](const dvec3& at, const glm::dquat& facing, const dvec3& speed) {
        me->place = middle + at, me->facing = facing, me->speed = speed, me->rest = {}, me->spin = {}, me->boosts = false, burst_ends(*me);
        me->hull = std::max(me->hull, std::min(1.0f, me->hull + static_cast<float>(kStep) * 0.12f)), me->shield = std::min(1.0f, me->shield + static_cast<float>(kStep) * 0.2f);
        parts_mend(*me, static_cast<float>(kStep) * 0.12f, 1);
        riders_stow(j.fight.world, j.fight.player);
    };
    switch (d.state) {
    case Docking::State::None: break;
    case Docking::State::ByHand: {
        // Where on the line he is, how far beside it, and how fast he may be there.
        double left = 0, best = 1e300;
        for (size_t i = d.way.size() - 2; i > 0; --i) {
            const dvec3 a = d.way[i - 1], way = d.way[i] - a;
            const double length = glm::length(way), t = std::clamp(glm::dot(own - a, way) / (length * length), 0.0, 1.0), beside = glm::distance(own, a + way * t);
            if (beside < best) best = beside, d.left = left + (1 - t) * length;
            left += length;
        }
        d.beside = best, d.limit = static_cast<float>(std::clamp(14 + 0.26 * d.left, 14.0, 180.0));
        if (glm::distance(own, d.way[0]) > 12000) return docking_ends(j), false;
        const double speed = glm::length(me->speed);
        if (d.left < 700 && d.left > 25) {               // what he does before that is his own business
            d.all += kStep;
            d.good += kStep * (0.6 * std::clamp(1.3 - d.beside / (d.large ? 45 : 22), 0.0, 1.0) + 0.4 * std::clamp(1 - (speed - static_cast<double>(d.limit) * 1.1) / 40, 0.0, 1.0));
        }
        if (glm::distance(own, d.way[d.way.size() - 2]) < (d.large ? 60 : 16) && speed < 26) d.state = Docking::State::Settles, d.since = 0, d.from = own, d.turned = me->facing;
        break;
    }
    case Docking::State::Automatic: {
        const Flown f = course_at(d.course, kFliesIn, d.since);
        // His nose comes round within the first two seconds.
        rests(f.at, glm::normalize(glm::slerp(d.turned, f.facing, glm::smoothstep(0.0, 2.5, d.since))), f.speed), me->throttle = std::max(f.work, 0.0f);
        if (d.since >= course_seconds(d.course, kFliesIn)) d.state = Docking::State::Settles, d.since = 0, d.from = f.at, d.turned = me->facing;
        break;
    }
    case Docking::State::Settles: {
        const double part = glm::smoothstep(0.0, d.large ? 2.5 * kSettles : kSettles, d.since);
        rests(glm::mix(d.from, d.way.back(), part), glm::normalize(glm::slerp(d.turned, looking(-d.out), part)), {}), me->throttle = 0;
        if (d.since < (d.large ? 2.5 * kSettles : kSettles)) break;
        d.state = Docking::State::Docked, d.since = 0;
        const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(me->kind)];
        me->missiles = missiles_full(j.fight.tuning, *me, j.purse.racks), me->flares = static_cast<uint32_t>(n.flares);
        if (capital(me->kind)) fight_mounts(j.fight);
        return true;
    }
    case Docking::State::CastsOff: {
        const double part = glm::smoothstep(0.0, kCastsOff, d.since);
        const dvec3 clear = d.way[d.way.size() - 2], speed = (clear - d.way.back()) * (6 * d.since / kCastsOff * (1 - std::min(1.0, d.since / kCastsOff)) / kCastsOff);
        rests(glm::mix(d.way.back(), clear, part), looking(-d.out), speed), me->throttle = 0;
        if (d.since < kCastsOff) break;
        me->speed = -d.out * 15.0, me->throttle = 0.2f, d = {};
        break;
    }
    case Docking::State::Docked: {
        // The pad turns the ship round, so that it looks at the way out.
        // At the quay it stays as it lies, and before a small station it takes a minute and a half for that.
        const double part = !d.large ? glm::smoothstep(1.0, kTurnsRound, d.since) : d.dock == Docking::kQuay ? 0.0 : glm::smoothstep(4.0, 10 * kTurnsRound, d.since);
        const dvec3 up = glm::normalize(d.way[d.way.size() - 2] - d.way.back());
        // In the hall below it stands as it came, whichever way the pad has turned it.
        const bool below = j.workshop.state == Workshop::State::There || j.workshop.state == Workshop::State::Rises;
        rests(d.way.back() + workshop_place(j.workshop, up), below ? looking(-d.out) : glm::normalize(looking(-d.out) * glm::angleAxis(3.14159265358979 * part, dvec3(0, 1, 0))), {}), me->throttle = 0;
        break;
    }
    }
    return false;
}
