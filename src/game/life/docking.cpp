#include "game/life/docking.h"

#include "game/sim/weapons.h"
#include "game/sim/burst.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>

using glm::dvec3;

namespace {

// In the hall of the harbour (tools/space/harbour.py): over the pad for guests, on the way there, before the mouth, and far out.
constexpr dvec3 kHall[] = {{0, 4, 1290}, {0, -4, 570}, {0, -14, 430}, {0, -112, 250}};
constexpr dvec3 kPad = {0, -125.5, 250};
constexpr TradeNumbers kFliesIn = {"", 15, 130, 15, 0, 0};
constexpr double kSettles = 3.2, kTurnsRound = 9;       // seconds

glm::dquat looking(const dvec3& way) { return glm::quatLookAt(glm::normalize(way), std::abs(glm::normalize(way).y) < 0.98 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)); }

}   // namespace

double docking_score(const Docking& d) { return d.all > 1 ? d.good / d.all : 0; }

// book-begin: docking
std::string docking_asks(Journey& j, uint32_t post)
{
    const Post& p = j.traffic.life->posts[post];
    if (feels(j.contact.standing[p.owner]) == Feels::Hostile) return "Not here, and not today. Turn around.";
    if (fight_enemies(j.fight) > 0) return "Not with a fight at your back. Come again when it is over.";
    if (const Ship* me = world_find(j.fight.world, j.fight.player); me && me->armed > 0) return "Not with your weapons out. Put them away and ask again.";
    Docking d{.state = Docking::State::ByHand, .post = post};
    const Place& middle = j.system.places[j.traffic.place];
    const auto hall = std::ranges::find_if(j.system.posts, [&](const SmallStation& s) { return s.near == j.traffic.place && s.kind == "harbour"; });
    if (p.kind == Post::Kind::Port && hall != j.system.posts.end()) {
        const Station h = station_at(hall->place, hall->looks);
        for (const dvec3& w : kHall) d.way.push_back(hall->place - middle.place + h.stands * w);
        d.way.push_back(hall->place - middle.place + h.stands * kPad), d.out = h.stands[2];
    } else {
        if (p.guest < 0) return "There is no berth for guests here.";
        const Dock& dock = p.docks[static_cast<size_t>(p.guest)];
        d.dock = p.guest, d.out = dock.out;
        for (const double far : {900.0, 260.0, 60.0, 8.0, 0.0}) d.way.push_back(dock.at + dock.out * far);
    }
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
    if (j.docking.state == Docking::State::Docked)
        if (Ship* me = world_find(j.fight.world, j.fight.player)) {
            // A push off the pad; from there on it is his.
            const std::vector<dvec3>& way = j.docking.way;
            const dvec3 leads = j.docking.dock < 0 ? glm::normalize(way[way.size() - 3] - way[way.size() - 2]) : j.docking.out;       // from the bottom of the hall up to its mouth
            me->place = j.system.places[j.traffic.place].place + way[way.size() - 2], me->facing = looking(leads);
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
            d.good += kStep * (0.6 * std::clamp(1.3 - d.beside / 22, 0.0, 1.0) + 0.4 * std::clamp(1 - (speed - static_cast<double>(d.limit) * 1.1) / 40, 0.0, 1.0));
        }
        if (glm::distance(own, d.way[d.way.size() - 2]) < 16 && speed < 26) d.state = Docking::State::Settles, d.since = 0, d.from = own, d.turned = me->facing;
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
        const double part = glm::smoothstep(0.0, kSettles, d.since);
        rests(glm::mix(d.from, d.way.back(), part), glm::normalize(glm::slerp(d.turned, looking(-d.out), part)), {}), me->throttle = 0;
        if (d.since < kSettles) break;
        d.state = Docking::State::Docked, d.since = 0;
        const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(me->kind)];
        me->missiles = missiles_full(j.fight.tuning, *me, j.purse.racks), me->flares = static_cast<uint32_t>(n.flares);
        return true;
    }
    case Docking::State::Docked: {
        // The pad turns the ship round, so that it looks at the way out.
        const double part = glm::smoothstep(1.0, kTurnsRound, d.since);
        const dvec3 up = glm::normalize(d.way[d.way.size() - 2] - d.way.back());
        // In the hall below it stands as it came, whichever way the pad has turned it.
        const bool below = j.workshop.state == Workshop::State::There || j.workshop.state == Workshop::State::Rises;
        rests(d.way.back() + workshop_place(j.workshop, up), below ? looking(-d.out) : glm::normalize(looking(-d.out) * glm::angleAxis(3.14159265358979 * part, dvec3(0, 1, 0))), {}), me->throttle = 0;
        break;
    }
    }
    return false;
}
