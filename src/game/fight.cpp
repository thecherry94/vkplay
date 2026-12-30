#include "game/fight.h"

#include "game/pilots/captain.h"
#include "game/pilots/gunner.h"
#include "game/sim/ability.h"
#include "game/sim/ways.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <istream>
#include <locale>
#include <ostream>
#include <sstream>
#include <string>

namespace {

// Which rocks may be too close to a new one: cubes so large that only the neighbours of its own matter.
class Placed {
public:
    bool room_for(const glm::dvec3& place, float size) const
    {
        const glm::ivec3 at = cube(place);
        for (int z = std::max(at.z - 1, 0); z <= std::min(at.z + 1, kCount.z - 1); ++z)
            for (int y = std::max(at.y - 1, 0); y <= std::min(at.y + 1, kCount.y - 1); ++y)
                for (int x = std::max(at.x - 1, 0); x <= std::min(at.x + 1, kCount.x - 1); ++x)
                    for (const Rock& other : cubes_[number({x, y, z})])
                        if (glm::length(other.place - place) < static_cast<double>(size) + other.size + kRockGap) return false;
        return true;
    }
    void add(const Rock& rock) { cubes_[number(cube(rock.place))].push_back(rock); }

private:
    static constexpr double kCube = 2 * 200 + kRockGap;
    static constexpr glm::ivec3 kCount = {48, 10, 48};
    static glm::ivec3 cube(const glm::dvec3& p) { return glm::min(glm::ivec3((p + kFieldHalf) / kCube), kCount - 1); }
    static size_t number(const glm::ivec3& c) { return static_cast<size_t>((c.z * kCount.y + c.y) * kCount.x + c.x); }
    std::vector<std::vector<Rock>> cubes_ = std::vector<std::vector<Rock>>(static_cast<size_t>(kCount.x * kCount.y * kCount.z));
};

bool stays_free(const glm::dvec3& place, float size)
{
    return glm::length(place - kStart) >= kStartFree + static_cast<double>(size) && glm::length(place - kStation) >= kStationFree + static_cast<double>(size);
}

}   // namespace

std::vector<glm::dvec3> field_clumps(uint64_t seed)
{
    uint64_t chance = seed ^ 0xc1u;
    const glm::dvec3 room = kFieldHalf - kClumpRadius;
    for (;;) {
        std::vector<glm::dvec3> clumps = {kNearestClump};
        for (int tries = 0; tries < 1000 && clumps.size() < static_cast<size_t>(kClumps); ++tries) {
            const double x = chance_in(chance, -room.x, room.x), y = chance_in(chance, -room.y, room.y), z = chance_in(chance, -room.z, room.z);
            const glm::dvec3 at = {x, y, z};
            const bool apart = std::all_of(clumps.begin(), clumps.end(), [&](const glm::dvec3& c) { return glm::length(at - c) > 2 * kClumpRadius + 200; });
            if (apart && glm::length(at - kStation) > kClumpRadius + kStationFree && glm::length(at - kStart) > kClumpRadius + kStartFree) clumps.push_back(at);
        }
        if (clumps.size() == static_cast<size_t>(kClumps)) return clumps;
    }
}

std::vector<Rock> rocks_scatter(uint64_t seed, uint32_t count)
{
    const std::vector<glm::dvec3> clumps = field_clumps(seed);
    uint64_t chance = seed;
    // One in three is small, down to a metre. Of the others half are smaller than 16 m, one in eight larger than 50, one in 24 larger than 100: those
    // are what one hides behind. The large ones first, as long as there is room.
    std::vector<float> sizes(count);
    for (float& size : sizes) {
        const double least = chance_share(chance) < 1.0 / 3 ? 1 : 8;
        size = static_cast<float>(least / (1 - chance_share(chance) * (1 - least / 200)));
    }
    std::sort(sizes.begin(), sizes.end(), std::greater<>());

    Placed placed;
    std::vector<Rock> rocks;
    rocks.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Rock rock;
        rock.size = sizes[i];
        for (int tries = 0;; ++tries) {
            // 17 of 20 belong to a clump, each clump in its turn, and are denser towards its middle.
            if (i % 20 < 17) {
                const glm::dvec3 in = chance_ball(chance);
                rock.place = clumps[(i / 20 * 17 + i % 20) % clumps.size()] + in * (std::sqrt(glm::length(in)) * kClumpRadius);
            } else {
                const double x = chance_in(chance, -1, 1), y = chance_in(chance, -1, 1), z = chance_in(chance, -1, 1);
                rock.place = glm::dvec3(x, y, z) * kFieldHalf;
            }
            if (stays_free(rock.place, rock.size) && placed.room_for(rock.place, rock.size)) break;
            if (tries >= 200) rock.size = std::max(2.0f, rock.size / 2), tries = 0;      // no room for one so large
        }
        rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
        // Evenly among all rotations: a point on the ball in four dimensions.
        glm::dvec4 q;
        double square = 0;
        do {
            for (int k = 0; k < 4; ++k) q[k] = chance_in(chance, -1, 1);
            square = glm::dot(q, q);
        } while (square > 1 || square < 0.01);
        rock.turned = glm::quat(glm::normalize(glm::dquat(q.w, q.x, q.y, q.z)));
        placed.add(rock);
        rocks.push_back(rock);
    }
    return rocks;
}

// ---- The fight ------------------------------------------------------------------------------

namespace {

double seconds(const World& world) { return static_cast<double>(world.step) * kStep; }

glm::dquat looking(const glm::dvec3& to)
{
    const glm::dvec3 up = std::abs(to.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0);
    return glm::normalize(glm::quatLookAt(to, up));
}

Pilot& pilot_for(Fight& fight, const Ship& ship, float skill)
{
    Pilot pilot;
    pilot.ship = ship.id;
    pilot.skill = skill;
    pilot.chance = chance_next(fight.chance);
    return fight.pilots.emplace_back(pilot);
}

// book-begin: wave
// A wave comes out of the direction in which the player looks, close to each other, at full speed, and straight at him: through a clump
// of rocks, if there is one in that direction.
void wave_comes(Fight& fight, std::vector<Event>& events)
{
    const Ship* player = world_find(fight.world, fight.player);
    if (!player) return;
    ++fight.wave;
    const glm::dvec3 from = player->place, nose = nose_of(*player);
    std::vector<uint32_t> beside;
    const auto room = [&](const glm::dvec3& at, float around) {
        fight.grid.rocks_beside(at, at, around, beside);
        return beside.empty() && !(fight.grid.station && station_distance(*fight.grid.station, at) < static_cast<double>(around));
    };
    // How much there is to hide behind where both will meet.
    const auto cover = [&](const glm::dvec3& at) {
        fight.grid.rocks_beside(at, at, 800, beside);
        return std::count_if(beside.begin(), beside.end(), [&](uint32_t i) { return fight.grid.rocks[i].size >= 25; });
    };
    glm::dvec3 middle = from + nose * 3000.0;
    std::ptrdiff_t most = -1;
    for (int tries = 0; tries < 60 || (most < 0 && tries < 1000); ++tries) {
        // Within 25 degrees: a ball of radius sin(25) around a point at distance 1. Where rocks leave some room, and there are many around.
        const glm::dvec3 to = glm::normalize(nose + chance_ball(fight.chance) * 0.38), at = from + to * chance_in(fight.chance, 2650, 3350);
        if (!room(at, 60)) continue;
        if (const std::ptrdiff_t rocks = cover((from + at) * 0.5) + cover(at); rocks > most) most = rocks, middle = at;
    }
    const int count = (fight.wave + 1) * fight.more;
    for (int i = 0; i < count; ++i) {
        const ShipKind kind = !fight.kinds.empty() ? fight.kinds[static_cast<size_t>(i) % fight.kinds.size()] : fight.wave == kWaves && i == 0 ? ShipKind::Heavy : ShipKind::Light;
        glm::dvec3 at = middle;
        for (int tries = 0; tries < 200; ++tries) {
            at = middle + chance_ball(fight.chance) * (tries < 100 ? 130.0 : 400.0);
            const bool apart = std::all_of(fight.world.ships.begin(), fight.world.ships.end(), [&](const Ship& s) { return glm::length(s.place - at) > 50; });
            if (apart && room(at, 25)) break;
        }
        const glm::dvec3 to = glm::normalize(from - at);
        Ship& ship = world_add(fight.world, fight.tuning, kind, kTheirs, at, looking(to));
        ship.speed = to * static_cast<double>(fight.tuning.ships[static_cast<size_t>(kind)].boost);
        ship.throttle = 1, ship.made = fight.made, ship.comes = kFallsOutFor;
        pilot_for(fight, ship, fight.tuning.pilot.enemy_skill);
        Event e;
        e.what = Event::What::Arrival, e.ship = ship.id, e.from = e.at = at, e.normal = to, e.strength = fight.tuning.ships[static_cast<size_t>(kind)].length;
        events.push_back(e);
    }
}
// book-end: wave

const Ship* nearest_enemy(const World& world, const Ship& me, bool leads, uint32_t prey)       // leads: he decides what is worth the way; whoever flies beside him stays with him
{
    const Ship* nearest = nullptr;
    double least = 1e300;
    for (const Ship& other : world.ships) {
        if (other.side == me.side || hidden(other) || (other.side == kNobodys && (other.id != prey || me.side != kTheirs))) continue;
        // Whoever is in front counts as closer. What cannot fly has time, and nobody goes far for it.
        const glm::dvec3 off = other.place - me.place;
        const double distance = glm::length(off), cost = distance * (1.5 - 0.5 * glm::dot(off / std::max(distance, 1.0), nose_of(me))) * (flies(other.kind) ? 1 : other.kind == ShipKind::Dish && leads ? 0.7 : 2.5);
        if (!flies(other.kind) && distance > (other.kind == ShipKind::Dish && leads ? 4000 : 1200)) continue;
        if (cost < least) least = cost, nearest = &other;
    }
    return nearest;
}

// book-begin: turns
// Who attacks whom. Pilots say when they are done; here it is decided who is next.
void turns_are_given(Fight& fight)
{
    const double now = seconds(fight.world);
    // The player's ship is not counted: nobody can know what a player is up to.
    const auto attackers_of = [&](uint32_t whom) {
        return std::count_if(fight.pilots.begin(), fight.pilots.end(), [&](const Pilot& p) { return attacks(p) && p.whom == whom && p.ship != fight.player; });
    };
    const auto attack = [&](Pilot& p, uint32_t whom, Pilot::Aim aim) {
        p.aim = aim, p.whom = whom, p.way_until = 0, p.has_shot = false;
        p.until = now + static_cast<double>(fight.tuning.pilot.run) * chance_in(p.chance, 0.7, 1.3);
    };
    const uint32_t player = world_find(fight.world, fight.player) ? fight.player : 0;
    // Those who have waited longest come first; but whoever the player sees, and whoever is close, counts as if he had waited some seconds more: so they come from where he looks.
    std::vector<std::pair<double, Pilot*>> all;
    const Ship* he = world_find(fight.world, player);
    for (Pilot& p : fight.pilots)
        if (p.aim == Pilot::Aim::Position && now >= p.until) {
            const Ship* me = world_find(fight.world, p.ship);
            const bool his = he && me && me->side == kTheirs;
            all.push_back({p.rested - (his && in_view(*he, me->place) ? 5 : 0) - (his && glm::distance(he->place, me->place) < 1500 ? 3 : 0), &p});
        }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second->ship < b.second->ship; });
    std::vector<Pilot*> free;
    for (const auto& [when, p] : all) free.push_back(p);

    for (Pilot* p : free) {
        const Ship* me = world_find(fight.world, p->ship);
        if (!me || !flies(me->kind) || capital(me->kind)) continue;      // a captain decides for himself
        if (me->side == kTheirs) {
            // Raiders who have come for a freighter: two of them stay with it, and whoever else wants something from them has to come close.
            const Ship* found = world_find(fight.world, player);
            const Ship* his = found && !hidden(*found) ? found : nullptr;         // whom they see
            const Ship* prey = fight.prey ? world_find(fight.world, fight.prey) : nullptr;
            if (prey && (attackers_of(prey->id) < 2 || !player || glm::distance(world_find(fight.world, player)->place, me->place) > 1800)) {
                attack(*p, prey->id, Pilot::Aim::Attack);
                continue;
            }
            const bool too_wide = is_heavy(me->kind) && player && fight.grid.station && way_inside(*fight.grid.station, world_find(fight.world, player)->place);       // for where he is
            // book-begin: purse
            if (const Ship* he = his; he && !too_wide) {
                float spent = 0;
                int hidden = 0;
                for (const Pilot& q : fight.pilots) {
                    const Ship* other = attacks(q) && q.whom == player && q.ship != player ? world_find(fight.world, q.ship) : nullptr;
                    if (!other || other->side != kTheirs || !flies(other->kind) || capital(other->kind)) continue;
                    const bool seen = in_view(*he, other->place);
                    spent += raider_costs(other->kind) + (seen ? 0 : fight.tuning.fight.behind), hidden += !seen;
                }
                const bool seen = in_view(*he, me->place);
                const float costs = raider_costs(me->kind) + (seen ? 0 : fight.tuning.fight.behind), all = fight.purse > 0 ? fight.purse : fight.tuning.fight.purse;
                if (spent == 0 || (spent + costs <= all && (seen || hidden < static_cast<int>(fight.tuning.fight.unseen)))) {
                    attack(*p, player, Pilot::Aim::Attack);
                    continue;
                }
            }
            // book-end: purse
            // The others take on the player's friends, or wait near him.
            const Ship* other = nullptr;
            double least = 1e300;
            for (const Ship& s : fight.world.ships)
                if (s.side != kTheirs && s.side != kNobodys && s.id != fight.player && attackers_of(s.id) < 2)
                    if (const double distance = glm::length(s.place - me->place); distance < least) least = distance, other = &s;
            if (other) attack(*p, other->id, Pilot::Aim::Attack);
            else p->whom = his ? player : 0;
        } else {
            // A friend looks after whoever attacks the player and has nobody behind him yet; else the nearest enemy.
            const Ship* enemy = nullptr;
            Pilot::Aim aim = Pilot::Aim::Attack;
            if (me->id != fight.player)
                for (const Pilot& e : fight.pilots)
                    if (attacks(e) && e.whom == fight.player && attackers_of(e.ship) == 0 && world_find(fight.world, e.ship)) enemy = world_find(fight.world, e.ship), aim = Pilot::Aim::Help;
            if (!enemy) enemy = nearest_enemy(fight.world, *me, me->id == fight.player, fight.prey);
            if (enemy) attack(*p, enemy->id, aim);
            else if (me->id != fight.player) p->whom = player;
        }
    }
}
// book-end: turns

}   // namespace

Fight fight_begin(uint64_t seed, const Tuning& tuning, bool player_is_a_pilot, glm::dvec3 middle, float player_skill, ShipKind his)
{
    Fight fight;
    fight.tuning = tuning;
    fight.middle = middle;
    fight.chance = seed ^ 0xf19u;
    fight.world.chance = seed ^ 0x3b9aca07u;
    std::vector<Rock> rocks = rocks_scatter(seed);
    for (Rock& rock : rocks) rock.place += middle;
    fight.grid = RockGrid(std::move(rocks));
    fight.grid.station = station_at(middle + kStation, kStationLooks);

    fight.player = world_add(fight.world, tuning, his, kOurs, middle + kStart).id;
    // The player's own luck is drawn in any case, so that a recording of a bot can be played back as if by hand.
    pilot_for(fight, *world_find(fight.world, fight.player), player_skill);
    if (!player_is_a_pilot) fight.pilots.pop_back();
    for (int i = 0; i < kFriends; ++i) {
        const Ship& ship = world_add(fight.world, tuning, ShipKind::Fighter, kOurs, middle + kStart + glm::dvec3(i % 2 ? 90 : -90, 15, 60));
        pilot_for(fight, ship, tuning.pilot.friend_skill).whom = fight.player;
    }
    fight.next_wave = tuning.fight.first;
    return fight;
}

Fight fight_in_peace(uint64_t seed, const Tuning& tuning, bool player_is_a_pilot, const glm::dvec3& place, const glm::dquat& facing)
{
    Fight fight;
    fight.tuning = tuning, fight.middle = place, fight.peace = true;
    fight.chance = seed, fight.world.chance = seed ^ 0x5DEECE66Dull;
    fight.player = world_add(fight.world, tuning, ShipKind::Sparrow, kOurs, place, facing).id;
    if (player_is_a_pilot) pilot_for(fight, fight.world.ships.back(), 0.5f);
    return fight;
}

void fight_joins(Fight& fight, uint32_t ship, float skill, uint32_t beside)
{
    if (const Ship* s = world_find(fight.world, ship)) pilot_for(fight, *s, skill).whom = beside;
}

uint32_t fight_capital(Fight& fight, ShipKind kind, uint8_t side, const glm::dvec3& place, const glm::dquat& facing, float skill)
{
    const uint32_t id = capital_add(fight.world, fight.tuning, kind, side, place, facing), end = fight.world.next_id;
    for (uint32_t i = id; i < end; ++i) fight_joins(fight, i, skill, 0);
    return id;
}

void fight_boards(Fight& fight, ShipKind kind)
{
    World& world = fight.world;
    const Ship* was = world_find(world, fight.player);
    if (!was || was->kind == kind) return;
    const Ship old = *was;
    std::erase_if(world.ships, [&](const Ship& s) { return s.id == old.id || s.rides == old.id; });
    std::erase_if(fight.pilots, [&](const Pilot& p) { return !world_find(world, p.ship); });
    const uint32_t id = capital(kind) ? capital_add(world, fight.tuning, kind, old.side, old.place, old.facing) : world_add(world, fight.tuning, kind, old.side, old.place, old.facing).id;
    for (Ship& s : world.ships) if (s.rides == id) s.rides = old.id;
    Ship& me = *world_find(world, id);
    me.id = old.id, me.speed = old.speed, me.power = old.power;
    for (uint32_t i = id + 1; i < world.next_id; ++i) fight_joins(fight, i, kOwnGunners, 0);
}

void fight_mounts(Fight& fight)
{
    World& world = fight.world;
    const Ship* me = world_find(world, fight.player);
    if (!me || !capital(me->kind)) return;
    for (const HullMount& m : fight.tuning.hulls.mounts[static_cast<size_t>(me->kind)]) {
        const auto there = std::ranges::find_if(world.ships, [&](const Ship& s) { return s.rides == fight.player && s.mount == glm::dvec3(m.place); });
        if (there != world.ships.end()) { there->hull = 1; continue; }
        Ship& turret = world_add(world, fight.tuning, ShipKind::Mounted, kOurs, {});
        turret.rides = fight.player, turret.mount = m.place, turret.out = m.out, turret.shield = 0;
        fight_joins(fight, turret.id, kOwnGunners, 0);
    }
    riders_stow(world, fight.player);
}

float raider_costs(ShipKind kind) { return kind == ShipKind::Gnat ? 1.0f : is_heavy(kind) ? 7.0f : 4.0f; }
bool in_view(const Ship& who, const glm::dvec3& place)
{
    const glm::dvec3 off = place - who.place;
    return glm::dot(off, nose_of(who)) > 0.34 * glm::length(off);              // within 70 degrees of his nose
}
int fight_enemies(const Fight& fight) { return static_cast<int>(std::ranges::count_if(fight.world.ships, [](const Ship& s) { return s.side == kTheirs && flies(s.kind); })); }

void fight_breathes(Fight& fight)
{
    Ship* me = world_find(fight.world, fight.player);
    if (!me || works(*me, fight.tuning.hulls.parts[static_cast<size_t>(me->kind)], PartKind::Air) > 0) return void(fight.air = kAir);
    if ((fight.air -= kStep) <= 0) me->hull = 0, me->hurt_by = 0;
}

void fight_step(Fight& fight, const ShipInput& player, std::vector<Event>& events)
{
    if (fight.grid.station) station_turns(*fight.grid.station, fight.world.step);
    if (fight.state == Fight::State::Runs && !fight.peace) {
        const bool alone = std::none_of(fight.world.ships.begin(), fight.world.ships.end(), [](const Ship& s) { return s.side == kTheirs; });
        if (alone && fight.wave == kWaves) fight.state = Fight::State::Won;
        else if (alone && (fight.next_wave -= kStep) <= 0) wave_comes(fight, events), fight.next_wave = fight.tuning.fight.pause;
    }
    turns_are_given(fight);

    // Whoever commands a corvette has no laser under his finger, but six turrets: as long as he presses, all that see whom he has chosen fire at him without a pause, and that makes the ship hot.
    std::vector<Command> commands = {{fight.player, player}};
    GunnerOrders orders;
    if (Ship* me = world_find(fight.world, fight.player); me && capital(me->kind)) {
        orders = {.mark = fight.mark, .all = player.first && me->armed >= 1 && !me->overheated, .rest = me->armed < 1};
        commands[0].input.first = false;
        if (orders.all && (me->heat = std::min(1.0f, me->heat + static_cast<float>(kStep) * (1 / kAllGunsFor + 1 / fight.tuning.laser.cold_after))) >= 1) me->overheated = true;
    }
    for (Pilot& pilot : fight.pilots) {
        const Ship* ship = world_find(fight.world, pilot.ship);
        const ShipInput input = ship && capital(ship->kind) ? captain_steers(pilot, fight.world, fight.grid, fight.tuning) : ship && !flies(ship->kind) ? gunner_aims(pilot, fight.world, fight.grid, fight.tuning, ship->rides == fight.player ? orders : GunnerOrders{}) : pilot_fly(pilot, fight.world, fight.grid, fight.tuning);
        if (pilot.ship == fight.player) commands[0].input = input;
        else commands.push_back({pilot.ship, input});
    }
    commands[0].input.armed &= !fight.weapons_in;
    fight.said = commands[0].input;
    fight_breathes(fight);
    const size_t ships = fight.world.ships.size();
    world_step(fight.world, fight.grid, fight.tuning, commands, events);
    if (fight.world.ships.size() != ships) std::erase_if(fight.pilots, [&](const Pilot& p) { return !world_find(fight.world, p.ship); });
    if (fight.world.ships.size() != ships || std::ranges::any_of(fight.world.ships, hidden)) for (Pilot& p : fight.pilots) pilot_forgets(p, fight.world);

    if (fight.state != Fight::State::Runs) return;
    const Ship* me = world_find(fight.world, fight.player);
    fight.outside = me && !fight.peace && glm::length(me->place - fight.middle) > kTooFar ? fight.outside + kStep : 0;
    if (!me || fight.outside >= kTooLong) fight.state = Fight::State::Lost;
}

// ---- Recordings -------------------------------------------------------------------------------
// A line of text, the numbers of the game as in tuning.txt, and then for each step one byte: six triggers, whether the weapons shall be out, and whether turning, thrust and aim
// differ from the step before. If so, all nine of their numbers follow, 32 bits each, the lowest byte first.

namespace {

constexpr uint32_t kLongest = 2 * 3600 * 120;              // two hours

glm::vec3* axes_of(ShipInput& in, int which) { return which == 0 ? &in.turn : which == 1 ? &in.thrust : &in.aim; }

}   // namespace

bool fight_record(std::ostream& out, const Recording& r)
{
    const std::string numbers = tuning_text(r.tuning);
    std::ostringstream head;
    head.imbue(std::locale::classic());
    head.precision(17);
    head << "vkplay-fight 4 " << r.seed << ' ' << r.middle.x << ' ' << r.middle.y << ' ' << r.middle.z << ' ' << r.inputs.size() << ' ' << numbers.size() << '\n';
    out << head.str() << numbers;
    ShipInput last;
    for (ShipInput in : r.inputs) {
        const auto bits = [](const ShipInput& i, int which, int k) { return std::bit_cast<uint32_t>((*axes_of(const_cast<ShipInput&>(i), which))[k]); };
        bool moved = false;                                  // by bits: a NaN differs from itself, and has to come back all the same
        for (int which = 0; which < 3; ++which)
            for (int k = 0; k < 3; ++k) moved |= bits(in, which, k) != bits(last, which, k);
        const int buttons = in.boost | in.assist_off << 1 | in.first << 2 | in.second << 3 | in.missile << 4 | in.flare << 5 | moved << 6 | in.armed << 7;
        out.put(static_cast<char>(buttons)), out.put(static_cast<char>(in.burst | (in.power & 7) << 1 | (in.set & 3) << 4 | in.glows << 6 | in.ability << 7));
        for (int which = 0; moved && which < 3; ++which)
            for (int k = 0; k < 3; ++k)
                for (int byte = 0; byte < 4; ++byte) out.put(static_cast<char>(bits(in, which, k) >> (8 * byte) & 255));
        last = in;
    }
    return static_cast<bool>(out);
}

bool fight_replay(std::istream& in, Recording& recording)
{
    std::string line, word;
    for (int c = 0; line.size() < 300 && (c = in.get()) != '\n';) {
        if (c == std::istream::traits_type::eof()) return false;
        line += static_cast<char>(c);
    }
    std::istringstream head(line);
    head.imbue(std::locale::classic());
    Recording r;
    uint64_t steps = 0, letters = 0;
    int version = 0;
    head >> word >> version >> r.seed >> r.middle.x >> r.middle.y >> r.middle.z >> steps >> letters;
    if (!head || word != "vkplay-fight" || version != 4 || steps > kLongest || letters > 100000) return false;
    for (int k = 0; k < 3; ++k)
        if (!(std::abs(r.middle[k]) <= 1e13)) return false;
    std::string numbers(static_cast<size_t>(letters), ' ');
    in.read(numbers.data(), static_cast<std::streamsize>(numbers.size()));
    r.tuning.hulls = recording.tuning.hulls;                 // what is written down are numbers; the shapes of ships are whoever's who asks
    if (!in || !tuning_read(numbers, r.tuning).empty()) return false;
    ShipInput now;
    for (uint64_t i = 0; i < steps; ++i) {
        const int buttons = in.get(), burst = in.get();
        if (!in) return false;
        now.burst = burst & 1, now.glows = burst & 64, now.ability = burst & 128, now.power = static_cast<uint8_t>(burst >> 1 & 7), now.set = static_cast<uint8_t>(std::min(burst >> 4 & 3, kGunSets - 1));
        now.boost = buttons & 1, now.assist_off = buttons & 2, now.first = buttons & 4, now.second = buttons & 8, now.missile = buttons & 16, now.flare = buttons & 32, now.armed = buttons & 128;
        for (int which = 0; (buttons & 64) && which < 3; ++which)
            for (int k = 0; k < 3; ++k) {
                uint32_t bits = 0;
                for (int byte = 0; byte < 4; ++byte) bits |= static_cast<uint32_t>(in.get() & 255) << (8 * byte);
                (*axes_of(now, which))[k] = std::bit_cast<float>(bits);
            }
        if (!in) return false;
        r.inputs.push_back(now);
    }
    recording = std::move(r);
    return true;
}
