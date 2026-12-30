#include "game/nest.h"

#include "game/sim/weapons.h"
#include "game/journey.h"
#include "game/sim/ways.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

constexpr float kNestMade = 0.8f;        // their ships at home: those who hold them together live there

constexpr double kFirstAfter = 5, kNextAfter = 9;           // seconds

glm::dquat facing_to(const glm::dvec3& way) { return glm::quatLookAt(way, std::abs(way.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)); }

// Standing on a wall whose way out is `up`.
glm::dquat standing(const glm::dvec3& up)
{
    const glm::dvec3 side = glm::normalize(glm::cross(up, std::abs(up.z) < 0.9 ? glm::dvec3(0, 0, 1) : glm::dvec3(1, 0, 0)));
    return glm::normalize(glm::quat_cast(glm::dmat3(side, up, glm::cross(side, up))));
}

// As many of these numbers as are wanted, in any order.
std::vector<uint32_t> some_of(size_t many, size_t wanted, uint64_t& chance)
{
    std::vector<uint32_t> all(many);
    std::iota(all.begin(), all.end(), 0u);
    for (size_t i = 0; i < std::min(wanted, many); ++i) std::swap(all[i], all[i + chance_next(chance) % (many - i)]);
    all.resize(std::min(wanted, many));
    return all;
}

void raider(Journey& j, ShipKind kind, const glm::dvec3& at, const glm::dvec3& way, double speed, float skill)
{
    Ship& ship = world_add(j.fight.world, j.fight.tuning, kind, kTheirs, at, facing_to(way));
    ship.speed = way * speed, ship.throttle = 1, ship.made = kNestMade, j.fight.purse = kPurseBy[1];
    fight_joins(j.fight, ship.id, skill, 0);
}

// Out of its cave; but if somebody is before that or in it, out of the next one. If he is inside already, they come in after him, and the heavy one waits outside: it is too wide.
void wave_flies_out(Journey& j, const Den& den, const Nest::Wave& wave)
{
    const Station& s = *j.fight.grid.station;
    const glm::dvec3 me = world_find(j.fight.world, j.fight.player)->place;
    const bool inside = way_inside(s, me);
    size_t which = wave.mouth % den.mouths.size();
    for (size_t i = 0; i < den.mouths.size() && glm::distance(s.place + s.stands * den.mouths[which].at, me) < 330; ++i) which = (which + 1) % den.mouths.size();
    const glm::dvec3 from = s.place + s.stands * den.mouths[which].at, out = s.stands * den.mouths[which].out, side = glm::normalize(glm::cross(out, glm::dvec3(0.1, 1, 0.2)));
    // Whose ship stands on a deck of the hall in which somebody is already takes off from there. Decks get empty from the last one on (nest_shown.cpp).
    std::vector<const Den::Park*> decks;
    for (const Den::Park& p : den.parks) if (!p.heavy) decks.push_back(&p);
    size_t left = 0;
    for (size_t i = static_cast<size_t>(j.nest.wave); i < j.nest.sends.size(); ++i) left += static_cast<size_t>(j.nest.sends[i].light);
    for (int i = 0; i < wave.light + wave.heavy; ++i) {
        const bool heavy = i >= wave.light;
        if (const size_t deck = left + static_cast<size_t>(i); inside && !heavy && deck < decks.size() && glm::distance(s.place + s.stands * decks[deck]->at, me) > 70) {
            const float a = decks[deck]->turned;
            raider(j, ShipKind::Light, s.place + s.stands * (decks[deck]->at + glm::dvec3(0, 3, 0)), s.stands * glm::dvec3(std::sin(a), 0, std::cos(a)), 25, wave.skill);
            continue;
        }
        raider(j, heavy ? ShipKind::Heavy : ShipKind::Light, from + out * (45.0 * (wave.heavy + wave.light - 1 - i) - 30) + side * (i % 2 ? 14.0 : -14.0), inside && !heavy ? -out : out, 130, wave.skill);
    }
}

// Those who have been called fall out of fast flight behind whoever is there.
void help_comes(Journey& j, const Nest::Wave& who, std::vector<Event>& events)
{
    const glm::dvec3 middle = j.fight.grid.station->place, me = world_find(j.fight.world, j.fight.player)->place;
    const glm::dvec3 away = glm::normalize(me - middle + glm::dvec3(0, 1, 0)), side = glm::normalize(glm::cross(away, glm::dvec3(0.1, 1, 0.2)));
    for (int i = 0; i < who.light + who.heavy; ++i) {
        const glm::dvec3 at = middle + away * 2900.0 + side * (110.0 * i - 110) + glm::dvec3(0, 40 * (i % 2), 0), to = glm::normalize(me - at);
        raider(j, i >= who.light ? ShipKind::Heavy : ShipKind::Light, at, to, 300, who.skill);
        j.fight.world.ships.back().comes = kFallsOutFor;
        events.push_back({.what = Event::What::Arrival, .ship = j.fight.world.ships.back().id, .from = at, .at = at, .normal = glm::vec3(to), .strength = 18});
    }
}

// Turrets, reactor and dish are there from the moment on in which somebody arrives.
void sets_up(Journey& j, const Den& den)
{
    Fight& f = j.fight;
    const Station& s = *f.grid.station;
    j.nest = nest_thrown(den, j.chance);
    Nest& n = j.nest;
    const auto stands = [&](ShipKind kind, const glm::dvec3& at, const glm::dquat& facing) -> Ship& { return world_add(f.world, f.tuning, kind, kTheirs, s.place + s.stands * at, facing); };
    // Until now `turrets`, `reactor` and `dish` were places of the den, counted from 0.
    for (uint32_t& t : n.turrets) {
        const Den::Spot& spot = den.turrets[t];
        t = stands(ShipKind::Turret, spot.at, facing_to(s.stands * spot.out)).id;
        if (j.caught > 0) fight_joins(f, t, 0.5f, 0);
    }
    n.reactor = stands(ShipKind::Reactor, den.cores[n.reactor], glm::normalize(glm::quat_cast(s.stands))).id;
    world_find(f.world, n.reactor)->shield = 0;
    n.dish = stands(ShipKind::Dish, den.dishes[n.dish].at, standing(s.stands * den.dishes[n.dish].out)).id;
    world_find(f.world, n.dish)->shield = 0;
}

}   // namespace

int nest_left(const Nest& n)
{
    int left = 0;
    for (size_t i = static_cast<size_t>(n.wave); i < n.sends.size(); ++i) left += n.sends[i].light + n.sends[i].heavy;
    return left;
}

// book-begin: nest-thrown
Nest nest_thrown(const Den& den, uint64_t& chance)
{
    Nest n;
    n.there = true;
    // Many who fly badly, or few who fly well; in two to four waves, each by a cave of its own.
    const double many = chance_share(chance);
    const int raiders = 4 + static_cast<int>(many * 3), heavy = chance_share(chance) < 0.35 ? 0 : raiders < 5 && chance_share(chance) < 0.5 ? 2 : 1;
    const auto waves = static_cast<size_t>(std::clamp(2 + static_cast<int>(chance_share(chance) * 3), 2, 4));
    n.sends.resize(waves);
    for (int i = 0; i < raiders; ++i) ++n.sends[static_cast<size_t>(i) < waves ? static_cast<size_t>(i) : chance_next(chance) % waves].light;
    for (int i = 0; i < heavy; ++i) ++n.sends[waves - 1 - static_cast<size_t>(i) % waves].heavy;      // the heavy ones take longest to get going
    for (size_t i = 0; i < waves; ++i) {
        n.sends[i].skill = static_cast<float>(0.62 - 0.14 * many + 0.04 * static_cast<double>(i) + chance_in(chance, -0.05, 0.05));
        n.sends[i].mouth = static_cast<uint32_t>(chance_next(chance) % den.mouths.size());
    }
    n.turrets = some_of(den.turrets.size(), 5 + chance_next(chance) % 4, chance);
    n.reactor = static_cast<uint32_t>(chance_next(chance) % den.cores.size()), n.dish = static_cast<uint32_t>(chance_next(chance) % den.dishes.size());
    n.calls_after = chance_in(chance, 65, 120), n.answers_after = chance_in(chance, 14, 24);
    const double who = chance_share(chance);                // three beginners, two who know what they do, or one large one
    n.helpers = who < 0.45 ? Nest::Wave{3, 0, 0.42f, 0} : who < 0.8 ? Nest::Wave{2, 0, 0.56f, 0} : Nest::Wave{0, 1, 0.55f, 0};
    return n;
}
// book-end: nest-thrown

// book-begin: nest
AmbushSays nest_step(Journey& j, std::vector<Event>& events)
{
    Nest& n = j.nest;
    Ship* me = world_find(j.fight.world, j.fight.player);
    const Place* nest = j.here && j.system.places[*j.here].raiders && j.fight.grid.station ? &j.system.places[*j.here] : nullptr;
    if (!nest || !nest->den || !me) return n = {}, AmbushSays::Nothing;             // whoever comes back finds others there
    if (!n.there) sets_up(j, *nest->den), me = world_find(j.fight.world, j.fight.player);
    n.since += kStep;
    const auto goes_on = [&](Nest::State state) { n.state = state, n.since = 0; };

    // Without the reactor it is dark: turrets rest, their shields are gone, and whoever flies in there sees less.
    if (n.dark_for > 0) n.dark_for += kStep;
    else if (!world_find(j.fight.world, n.reactor)) {
        n.dark_for = kStep;
        std::erase_if(j.fight.pilots, [&](const Pilot& p) { return std::ranges::find(n.turrets, p.ship) != n.turrets.end(); });
        for (const uint32_t t : n.turrets) if (Ship* turret = world_find(j.fight.world, t)) turret->shield = 0;
        for (Pilot& p : j.fight.pilots) if (const Ship* s = world_find(j.fight.world, p.ship); s && s->side == kTheirs) p.skill *= 0.85f;
        return AmbushSays::NestDark;
    }
    if (n.call != Nest::Call::Cut && n.call != Nest::Call::Came && !world_find(j.fight.world, n.dish)) return n.call = Nest::Call::Cut, AmbushSays::NestCut;

    switch (n.state) {
    case Nest::State::Quiet:
        if (j.caught <= 0 || glm::distance(me->place, nest->place) > kNestSees) return AmbushSays::Nothing;
        goes_on(Nest::State::Alarm), n.come_in = kFirstAfter;
        return AmbushSays::NestSees;
    case Nest::State::Alarm:
        if (n.call == Nest::Call::No && n.since > n.calls_after) return n.call = Nest::Call::Sent, AmbushSays::NestCalls;
        if (n.call == Nest::Call::Sent && n.since > n.calls_after + n.answers_after) return n.call = Nest::Call::Came, help_comes(j, n.helpers, events), AmbushSays::NestHelp;
        if (n.come_in > 0) {
            if ((n.come_in -= kStep) <= 0) wave_flies_out(j, *nest->den, n.sends[static_cast<size_t>(n.wave++)]);
            return AmbushSays::Nothing;
        }
        if (fight_enemies(j.fight) > 0) return AmbushSays::Nothing;
        if (static_cast<size_t>(n.wave) < n.sends.size()) return n.come_in = kNextAfter, AmbushSays::NestMore;
        if (n.call == Nest::Call::Sent) return AmbushSays::Nothing;                 // somebody is on his way
        goes_on(Nest::State::Empty);
        return AmbushSays::NestEmpty;
    case Nest::State::Empty: {
        const Station& s = *j.fight.grid.station;
        if (glm::distance(me->place, s.place + s.stands * nest->den->stores) > kNestTakes) return AmbushSays::Nothing;
        const ShipNumbers& full = j.fight.tuning.ships[static_cast<size_t>(me->kind)];
        me->missiles = missiles_full(j.fight.tuning, *me, j.purse.racks), me->flares = static_cast<uint32_t>(full.flares), me->hull = 1;
        goes_on(Nest::State::Done);
        return AmbushSays::Salvaged;
    }
    case Nest::State::Done: break;
    }
    return AmbushSays::Nothing;
}
// book-end: nest
