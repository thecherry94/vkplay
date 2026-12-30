#include "game/journey.h"

#include "game/sim/burst.h"
#include "game/sim/flight.h"
#include "game/sim/ways.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr double kRepairsWithin = 1500, kRepairs = 0.12;        // metres from a place; the share of a hull that comes back in a second there
constexpr double kMendsUnderWay = 0.02, kMendsUpTo = 0.6;       // and in fast flight
const glm::dvec3 kBeside = {-26, 5, 22};                        // where the wingman flies, seen from the player's ship
glm::dvec3 beside_of(const Ship& me) { return capital(me.kind) ? glm::dvec3(-85, 16, 60) : kBeside; }

void mend(Ship& ship, double share, double most) { ship.hull = std::max(ship.hull, static_cast<float>(std::min(most, static_cast<double>(ship.hull) + share * kStep))), parts_mend(ship, static_cast<float>(share * kStep), static_cast<float>(most)); }

}   // namespace

namespace {

// No rock in a lane.
void free_the_lanes(const System& system, size_t place, std::vector<Rock>& rocks)
{
    for (size_t i = 0; i < system.lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(system, i, back);
            if (t.from != place && t.to != place) {             // out in the open: the lane out of which somebody has fallen
                const glm::dvec3 middle = system.places[place].place - t.begin;
                if (glm::length(middle - glm::dot(middle, t.ahead) * t.ahead) < 20000) std::erase_if(rocks, [&](const Rock& r) { const glm::dvec3 off = r.place - t.begin; return glm::length(off - glm::dot(off, t.ahead) * t.ahead) < kLaneFree + static_cast<double>(r.size); });
                continue;
            }
            std::erase_if(rocks, [&](const Rock& r) {
                const glm::dvec3 off = r.place - (t.from == place ? t.begin : t.end);
                const double along = glm::dot(off, t.ahead) * (t.from == place ? 1 : -1);
                return along > -2500 && glm::length(off - glm::dot(off, t.ahead) * t.ahead) < kLaneFree + static_cast<double>(r.size);
            });
        }
}

}   // namespace

RockGrid place_things(const System& system, size_t place, uint64_t seed)
{
    const Place& p = system.places[place];
    if (p.file == "kestrel") {
        const glm::dvec3 middle = p.place - kStation;
        std::vector<Rock> rocks = rocks_scatter(seed);
        for (Rock& rock : rocks) rock.place += middle;
        free_the_lanes(system, place, rocks);
        // The smaller stations, room around them and between them, and rocks at which somebody digs.
        std::vector<Post> posts = posts_around(system, place, {});
        const Highway highway = highway_around(posts);
        const std::vector<Beat> beats = beats_around(posts);
        std::erase_if(rocks, [&](const Rock& r) {
            const glm::dvec3 at = r.place - p.place;
            const auto size = static_cast<double>(r.size);
            for (const Tube& t : highway.tubes) if (highway.there() && tube_near(t, at).away < kTubeFree + size) return true;
            // Room around the harbour and before its mouth.
            for (const SmallStation& h : system.posts)
                if (h.kind == "quay" && h.near == place) {       // and along the way in to the quay, and out of it
                    const Station s = station_at(h.place, h.looks);
                    const glm::dvec3 off = r.place - (h.place + s.stands[2] * kQuayClear);
                    const double along = glm::dot(off, s.stands[0]);
                    if (std::abs(along) < 3200 && glm::length(off - along * s.stands[0]) < 190 + size) return true;
                } else if (h.kind == "harbour" && h.near == place) {
                    const glm::dvec3 off = r.place - h.place;
                    const double along = glm::dot(off, h.looks);
                    if (glm::length(off) < 1250 + size || (along > 0 && along < 3600 && glm::length(off - along * h.looks) < 330 + size)) return true;
                }
            for (const Beat& b : beats) if (tube_near(b.way, at).away < 230 + size) return true;
            for (size_t a = 0; a < posts.size(); ++a) {
                if (a > 0 && glm::distance(posts[a].at, at) < 950 + size) return true;
                for (size_t b = a + 1; b < posts.size(); ++b) {
                    const glm::dvec3 way = posts[b].at - posts[a].at, off = at - posts[a].at;
                    const double t = std::clamp(glm::dot(off, way) / glm::dot(way, way), 0.0, 1.0);
                    if (glm::distance(off, way * t) < 270 + size) return true;
                }
            }
            return false;
        });
        std::vector<Dock> digs;
        uint64_t luck = seed * 131 + 9;
        for (const Rock& r : rocks) {
            const glm::dvec3 at = r.place - p.place;
            if (r.size < 45 || r.size > 140 || digs.size() >= 34 || glm::distance(at, glm::dvec3(-3500, 0, -8000)) > 5500) continue;
            glm::dvec3 out = chance_ball(luck);
            out = glm::normalize(glm::dvec3(out.x, 0.3 * out.y, out.z) + glm::dvec3(1e-6, 0, 0));
            digs.push_back({at + out * (static_cast<double>(r.size) + 21), out, 40});
        }
        auto life = std::make_shared<Life>(life_begin(posts_around(system, place, std::move(digs)), kFleet, seed, highway, beats));
        RockGrid grid(std::move(rocks));
        grid.station = station_at(p.place, kStationLooks);
        grid.lives = std::move(life);
        for (const SmallStation& post : system.posts) if (post.near == place) grid.others.push_back(station_at(post.place, post.looks, post.shape, post.file));
        return grid;
    }
    if (p.file == "rubble") {
        // A few rocks in the middle of nowhere, none on the way of whoever is thrown out there.
        std::vector<Rock> rocks;
        uint64_t chance = seed * 77 + static_cast<uint64_t>(std::abs(p.place.x)) + 5;
        for (int tries = 0; rocks.size() < 130 && tries < 4000; ++tries) {
            Rock rock;
            rock.size = static_cast<float>(3 / (1 - 0.95 * chance_share(chance)));
            const glm::dvec3 off = chance_ball(chance) * 2600.0 + p.looks * 900.0;
            rock.place = p.place + off, rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
            const double along = glm::dot(off, p.looks), beside = glm::length(off - along * p.looks), size = static_cast<double>(rock.size);
            if (glm::length(off) < 320 + size || beside < (along > 0 ? 170 : 430) + size) continue;          // he comes flung through one half of it, with friends beside him
            const glm::dvec3 any = chance_ball(chance);
            rock.turned = glm::normalize(glm::quat(static_cast<float>(chance_share(chance)) + 0.01f, glm::vec3(any)));
            if (std::ranges::any_of(rocks, [&](const Rock& o) { return glm::distance(o.place, rock.place) < static_cast<double>(o.size + rock.size) + kRockGap; })) continue;
            rocks.push_back(rock);
        }
        free_the_lanes(system, place, rocks);
        return RockGrid(std::move(rocks));
    }
    std::vector<Rock> rocks;
    if (p.file == "shipyard") {                       // where ships are built somebody keeps the space clean
        RockGrid grid(std::move(rocks));
        if (p.shape) grid.station = station_at(p.place, p.looks, p.shape, p.file);
        return grid;
    }
    if (p.file == "nest") {                           // in the belt: rocks of all sizes, as thick as they lie anywhere, but none before a mouth
        Station s = station_at(p.place, p.looks, p.shape, p.file);
        s.ways = ways_of(p.shape);
        uint64_t luck = seed * 53 + place;
        for (int tries = 0; rocks.size() < 1500 && tries < 30000; ++tries) {
            Rock rock;
            rock.size = static_cast<float>(4 / (1 - 0.98 * chance_share(luck)));
            const glm::dvec3 off = chance_ball(luck) * glm::dvec3(9000, 2600, 9000);
            const double size = static_cast<double>(rock.size);
            rock.shape = static_cast<uint32_t>(chance_next(luck) >> 32);
            const glm::dvec3 any = chance_ball(luck);
            rock.turned = glm::normalize(glm::quat(static_cast<float>(chance_share(luck)) + 0.01f, glm::vec3(any)));
            if (glm::length(off) < 1500 + size) continue;
            const glm::dvec3 own = glm::transpose(s.stands) * off;
            if (p.den && std::ranges::any_of(p.den->mouths, [&](const Den::Spot& m) {
                    const glm::dvec3 from = own - m.at;
                    const double along = glm::dot(from, m.out);
                    return along > 0 && along < 3500 && glm::length(from - along * m.out) < 150 + size;
                })) continue;
            rock.place = p.place + off;
            if (std::ranges::any_of(rocks, [&](const Rock& o) { return glm::distance(o.place, rock.place) < static_cast<double>(o.size + rock.size) + kRockGap; })) continue;
            rocks.push_back(rock);
        }
        RockGrid grid(std::move(rocks));
        grid.station = s;
        return grid;
    }
    // Rubble that somebody has dug out: a flat swarm around the place, with room in its middle.
    uint64_t chance = seed * 31 + place;
    for (int tries = 0; rocks.size() < 900 && tries < 20000; ++tries) {
        Rock rock;
        rock.size = static_cast<float>(3 / (1 - 0.96 * chance_share(chance)));
        rock.place = p.place + chance_ball(chance) * glm::dvec3(6000, 900, 6000);
        rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
        if (glm::distance(rock.place, p.place) < 1150 + static_cast<double>(rock.size)) continue;
        const glm::dvec3 any = chance_ball(chance);
        rock.turned = glm::normalize(glm::quat(static_cast<float>(chance_share(chance)) + 0.01f, glm::vec3(any)));
        if (std::ranges::any_of(rocks, [&](const Rock& o) { return glm::distance(o.place, rock.place) < static_cast<double>(o.size + rock.size) + kRockGap; })) continue;
        rocks.push_back(rock);
    }
    free_the_lanes(system, place, rocks);
    RockGrid grid(std::move(rocks));
    if (p.shape) grid.station = station_at(p.place, p.looks, p.shape, p.file);
    return grid;
}

Journey journey_begin(uint64_t seed, const System& system, const Tuning& tuning, bool player_is_a_pilot, size_t at)
{
    Journey j;
    j.system = system;
    j.fixed = system.places.size(), j.raid.next = 90 + static_cast<double>(seed % 80), j.last_station = system.places[at].raiders ? 0 : at, j.chance = seed * 0x9E3779B97F4A7C15ull + 11;
    const Place& p = system.places[at];
    // Outside, a little above, and looking at it.
    const glm::dvec3 out = p.shape ? p.looks : glm::normalize(kStationLooks), from = p.place + out * 3200.0 + glm::dvec3(0, 350, 0);
    j.fight = fight_in_peace(seed, tuning, player_is_a_pilot, from, glm::quatLookAt(glm::normalize(p.place - from), glm::dvec3(0, 1, 0)));
    const Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 beside = me.place + me.facing * beside_of(me);
    const glm::dquat facing = me.facing;
    j.wingman = world_add(j.fight.world, tuning, ShipKind::Fighter, kOurs, beside, facing).id;
    fight_joins(j.fight, j.wingman, tuning.pilot.friend_skill, j.fight.player);
    return j;
}

void journey_at(Journey& j, std::optional<size_t> place, RockGrid things)
{
    if (j.here && *j.here >= j.fixed && place != j.here) j.system.places[*j.here].gone = true;      // nobody comes back to that
    j.here = place;
    if (place && j.system.places[*place].held && !j.system.places[*place].raiders) j.last_station = *place;
    j.fight.grid = std::move(things);
    if (place && j.fight.grid.lives && !j.traffic.life) {
        j.traffic.life = *j.fight.grid.lives, j.traffic.place = *place;       // the first time; afterwards it has gone on without the player
        if (j.waits) save_stations(*j.waits, j), j.waits.reset();
    }
}

std::optional<size_t> journey_wants(const Journey& j)
{
    const Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me) return j.here;
    std::optional<size_t> nearest;
    double least = kPlaceShows;
    for (size_t i = 0; i < j.system.places.size(); ++i)
        if (const double away = glm::distance(j.system.places[i].place, me->place); !j.system.places[i].gone && away < least) least = away, nearest = i;
    return nearest;
}

size_t next_goal(const Journey& j, bool again)
{
    const Ship* me = world_find(j.fight.world, j.fight.player);
    const size_t now = j.drive.goal.value_or(0);
    if (!me) return now;
    std::vector<std::pair<double, size_t>> all;         // how far beside the nose, and which
    for (size_t i = 0; i < j.system.places.size(); ++i) {
        if (i >= j.fixed && std::ranges::none_of(j.signs, [&](const Sign& s) { return s.place == i && s.state == Sign::State::Far; })) continue;
        const glm::dvec3 off = j.system.places[i].place - me->place;
        if (glm::length(off) > kLetsGo) all.push_back({-glm::dot(nose_of(*me), glm::normalize(off)), i});
    }
    if (all.empty()) return now;
    std::ranges::sort(all);
    if (!again && all[0].second != now) return all[0].second;
    const auto at = std::ranges::find(all, now, &std::pair<double, size_t>::second);
    return at == all.end() || at + 1 == all.end() ? all[0].second : (at + 1)->second;
}

bool burst_forbidden(const Journey& j)
{
    const Ship* me = world_find(j.fight.world, j.fight.player);
    return me && fight_enemies(j.fight) == 0 && speed_limit(j, *me) <= kLimitSpeed * 1.01;
}
bool weapons_held(const Journey& j) { return j.drive.state != Drive::State::Off || j.ride.track || j.carried.tube >= 0 || holds_ship(j.docking.state); }

namespace {

// Nothing else happens so fast. The wingman hangs on; shots stay behind.
void wing_hangs_on(Journey& j, Ship& me, const glm::dvec3& moved, std::vector<Event>& events)
{
    World& world = j.fight.world;
    me.boosts = false, me.heat = 0;
    burst_ends(me), burst_charges(me, j.fight.tuning, 1, kStep);
    mend(me, kMendsUnderWay, kMendsUpTo);
    if (Ship* wing = world_find(world, j.wingman)) {
        const glm::dvec3 beside = me.place + me.facing * beside_of(me);
        // It closes up within a second or two, and then sways a little.
        wing->place = glm::distance(wing->place, beside) > 3000 ? beside : glm::mix(wing->place + moved, beside, 0.02);
        wing->facing = glm::normalize(glm::slerp(wing->facing, me.facing, 0.04)), wing->speed = me.speed, wing->rest = {}, wing->throttle = 1;
        mounts_step(*wing, false, j.fight.tuning, events);
        mend(*wing, kMendsUnderWay, kMendsUpTo);
    }
}

void goes_along(Journey& j, Ship& me, const glm::dvec3& moved, std::vector<Event>& events)        // moved: in this step
{
    World& world = j.fight.world;
    mounts_step(me, false, j.fight.tuning, events);
    riders_stow(world, j.fight.player);
    wing_hangs_on(j, me, moved, events);
    world.shots.clear(), world.missiles.clear(), world.flares.clear(), world.wrecks.clear();
    parts_step(me, j.fight.tuning.hulls.parts[static_cast<size_t>(me.kind)], events);
    fight_breathes(j.fight);
    ++world.step;
}

// book-begin: passes-by
// He flies past, carried by something else, but he is still here: whoever fights fights on. To them he is out of reach meanwhile, and nothing that lies about can hit him.
void passes_by(Journey& j, const glm::dvec3& moved, std::vector<Event>& events)
{
    traffic_step(j);
    const Ship was = *world_find(j.fight.world, j.fight.player);
    const Ship* wing = world_find(j.fight.world, j.wingman);
    const Ship beside = wing ? *wing : Ship{};
    world_find(j.fight.world, j.fight.player)->place.y += 1e9;
    fight_step(j.fight, {}, events);
    Ship* me = world_find(j.fight.world, j.fight.player);
    if (!me) return;                                    // no air
    me->place = was.place, me->rest = was.rest, me->speed = was.speed, me->facing = was.facing, me->spin = was.spin, me->throttle = was.throttle, me->hull = std::min(me->hull, was.hull);
    riders_stow(j.fight.world, j.fight.player);
    if (Ship* w = world_find(j.fight.world, j.wingman)) w->place = beside.place, w->rest = beside.rest, w->facing = beside.facing;       // he flies along, whatever his pilot meant to do
    wing_hangs_on(j, *me, moved, events);
    if (j.said == AmbushSays::Nothing) raid_step(j, events);
    purse_step(j, events), contact_step(j, j.hand, events);
}

// What his nose points at, of all that is close by and no place of its own: a small station, or somebody who is being attacked.
std::optional<Drive::Nearby> points_at(const Journey& j, const Ship& me)
{
    std::optional<Drive::Nearby> best;
    if (!j.traffic.life || j.here != j.traffic.place) return best;
    double most = std::cos(glm::radians(5.0));
    const auto looks = [&](const glm::dvec3& at, double lets_go) {
        const glm::dvec3 off = at - me.place;
        if (const double away = glm::length(off), d = glm::dot(off / std::max(away, 1.0), nose_of(me)); d > most && away > lets_go) most = d, best = Drive::Nearby{at, lets_go};
    };
    if (const Ship* prey = j.raid.state == Raid::State::On ? world_find(j.fight.world, j.raid.ship) : nullptr) looks(prey->place, 1400);
    for (const Post& p : j.traffic.life->posts) if (p.keeps_away > 0 && p.kind != Post::Kind::Port) looks(j.system.places[j.traffic.place].place + p.at, p.keeps_away + 1100);
    return best;
}
// book-end: passes-by

// book-begin: ride
void ride_goes_on(Journey& j, const ShipInput& input, bool pressed, std::vector<Event>& events)
{
    traffic_rests(j);
    Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 before = me.place;
    const bool on = ride_step(j.ride, me, input);
    goes_along(j, me, me.place - before, events);
    const bool broken = j.ride.since >= j.ride.breaks_at;
    if (on && !broken && !pressed) return;
    const glm::dvec3 ahead = j.ride.track->ahead;
    // Philipp, 2026-12-29: "Once you get ripped out of a jump lane it is basically impossible to find back." So the ring that is nearest is shown, and leads on.
    if (broken || on) j.node = lane_from_node(track_of(j.system, j.ride.track->lane, j.ride.track->back), me.place + ahead * 3500.0);
    j.ride.track.reset();
    if (broken || on) me.speed = ahead * kLaneEntry;            // at its end it has that speed already
    me.rest = {};
    if (!broken) return void(j.said = on ? AmbushSays::LaneLeft : AmbushSays::LaneEnds);
    // Raiders have broken a ring: everybody who flies here falls out, and a patrol is among them.
    ambush_falls_out(j, true, events);
    patrol_joins(j);
    j.ambush.raiders = chance_share(j.chance) < 0.5 ? 7 : 8;            // two of the Watch are there as well, in better ships than his
    j.said = AmbushSays::LaneBroken;
}
// book-end: ride

void carried_goes_on(Journey& j, const ShipInput& input, bool pressed, std::vector<Event>& events)
{
    Ship& me = *world_find(j.fight.world, j.fight.player);
    const glm::dvec3 before = me.place;
    ShipInput hand = input;
    double to_station = 1e300;
    for (const Post& p : j.traffic.life->posts) if (p.keeps_away > 0) to_station = std::min(to_station, glm::distance(j.system.places[j.traffic.place].place + p.at, me.place) - p.keeps_away);
    if (pressed) hand.thrust.z = -1;            // the key of the drive lets go of the highway as well
    const bool on = tube_step(j.carried, j.traffic.life->highway, j.system.places[j.traffic.place].place, me, hand, to_station);
    const glm::dvec3 moved = me.place - before;
    passes_by(j, moved, events);
    if (!on && j.said == AmbushSays::Nothing) j.said = AmbushSays::TubeLeft;
}

}   // namespace

// book-begin: speed-limit
// Around everything where people live somebody has put up a limit: a crawl right beside it, and all that a drive can do a few kilometres farther out. Raiders have none.
double speed_limit(const Journey& j, const Ship& me)
{
    double free = 1e300;                    // metres to the nearest one
    if (j.traffic.life && j.here == j.traffic.place)
        for (const Post& p : j.traffic.life->posts) if (p.keeps_away > 0) free = std::min(free, glm::distance(j.system.places[j.traffic.place].place + p.at, me.place) - p.keeps_away);
    for (const Place& p : j.system.places) if (p.held && !p.raiders && !p.gone) free = std::min(free, glm::distance(p.place, me.place) - 700);
    if (free > kLimitEnds) return 1e300;
    const double x = std::clamp((free - kLimitBegins) / (kLimitEnds - kLimitBegins), 0.0, 1.0);
    return kLimitSpeed + (kCruiseMost - kLimitSpeed) * x * x;
}
// book-end: speed-limit

// book-begin: journey-step
DriveSays journey_step(Journey& j, const ShipInput& player, bool pressed, std::vector<Event>& events)
{
    World& world = j.fight.world;
    Ship* me = world_find(world, j.fight.player);
    j.said = AmbushSays::Nothing;
    if (practises(j)) return practice_step(j, player, events), DriveSays::Nothing;
    if (has_night(j.night)) return night_step(j, player, events), DriveSays::Nothing;
    if (!me) return traffic_step(j), fight_step(j.fight, player, events), DriveSays::Nothing;
    if (me->hull <= 0) j.ride.track.reset(), j.carried.tube = -1, j.drive = {.goal = j.drive.goal}, j.docking = {};        // no air left on the way: nothing carries him any more, and the fight below does the rest
    ShipInput input = input_cleaned(player);
    if (input.burst && !me->burst_held && burst_forbidden(j)) input.burst = false;
    me->burst_more = burst_more(j.purse), me->arms = arms_of(j.purse);
    if (in_workshop(j.workshop) && !workshop_here(j)) j.workshop = {};
    j.fight.weapons_in = weapons_held(j);
    fuel_step(j);
    j.drive.out_for = std::max(0.0, j.drive.out_for - kStep);
    j.drive.limit = j.drive.state == Drive::State::On ? speed_limit(j, *me) : 1e300;
    if (j.ride.track) return ride_goes_on(j, input, pressed, events), DriveSays::Nothing;
    if (j.carried.tube >= 0 && j.traffic.life && j.here == j.traffic.place) return carried_goes_on(j, input, pressed, events), DriveSays::Nothing;
    me->led = holds_ship(j.docking.state);
    // While a station holds the ship no hand moves it.
    if (holds_ship(j.docking.state)) {
        traffic_step(j), fight_step(j.fight, {}, events);
        std::erase_if(events, [&](const Event& e) { return e.what == Event::What::HitRock && e.ship == j.fight.player && j.docking.large && j.docking.state != Docking::State::Automatic; });      // the clamps that hold a large ship touch it: that is what they are for
        if (docking_step(j)) purse_lands(j, j.docking.post);
        purse_step(j, events), contact_step(j, j.hand, events);
        workshop_step(j, j.workshop_hand);
        if (is_aside(j)) return DriveSays::Nothing;
        if (in_workshop(j.workshop)) j.desk_hand = {};
        else if (desk_step(j, j.desk_hand)) contact_leaves(j);
        return DriveSays::Nothing;
    }
    // book-begin: tap-or-hold
    DriveSays says = DriveSays::Nothing;
    if (pressed) {
        j.held_drive = 0;
        if (j.drive.state == Drive::State::Off) {
            if ((says = drive_pressed(j.drive, *me, j.system)) == DriveSays::Loads) j.drive.cruise = true;
        } else if (j.drive.cruise) j.taps_drive = true;
        else says = drive_pressed(j.drive, *me, j.system);
    }
    if (j.holds_drive && j.drive.state != Drive::State::Off && j.drive.cruise && (j.held_drive += kStep) >= kHoldsFor) j.drive.cruise = j.taps_drive = false, says = DriveSays::Whole;
    if (!j.holds_drive && std::exchange(j.taps_drive, false) && j.drive.state != Drive::State::Off) says = drive_pressed(j.drive, *me, j.system);
    // book-end: tap-or-hold
    bool flies = false;
    j.drive.nearby = j.drive.state == Drive::State::On && j.leaves ? points_at(j, *me) : std::nullopt;
    if (j.drive.state != Drive::State::Off)
        if (const DriveSays now = drive_step(j.drive, *me, input, j.system, j.fight.tuning, flies); now != DriveSays::Nothing) says = now;
    // Around a place that is always there he can use the drive like any other way to fly: nothing is lost. The trip begins when he is far away.
    if (says == DriveSays::Goes) docking_ends(j), j.leaves = j.here && *j.here < j.fixed && j.ambush.state == Ambush::State::None ? j.here : std::nullopt;
    const bool around = j.leaves.has_value();           // also in the step in which the drive lets go
    if (j.drive.state != Drive::State::On) j.leaves.reset();
    const bool sets_off = j.leaves ? glm::distance(me->place, j.system.places[*j.leaves].place) > (j.drive.cruise ? kPlaceShows : kLeftBehind) : says == DriveSays::Goes;
    if (sets_off) {
        j.leaves.reset();
        for (size_t i = j.fixed; i < j.system.places.size(); ++i) {
            // Rubble is forgotten, and so is a signal that has been seen to or that lies farther away than where one goes.
            Place& p = j.system.places[i];
            const auto sign = std::ranges::find(j.signs, i, &Sign::place);
            const bool waits = sign != j.signs.end() && sign->state == Sign::State::Far && (sign->kind == Sign::Kind::Corvette || glm::distance(p.place, me->place) < 1.1 * glm::distance(j.system.places[j.main_goal].place, me->place));
            p.gone |= j.here != i && j.drive.goal != i && !waits;
        }
        j.node.reset(), raid_left(j), ambush_new_trip(j), signs_new_trip(j);
        j.ambush.caught_at += j.drive.on_for;
        me = world_find(world, j.fight.player);
    }
    if (j.drive.goal && *j.drive.goal < j.fixed) j.main_goal = *j.drive.goal;
    else if (says == DriveSays::Arrives) j.drive.goal = j.main_goal;
    if (const Ambush::State s = j.ambush.state; j.drive.state != Drive::State::On && (s == Ambush::State::Hunted || s == Ambush::State::Pulls)) {
        // Let go on purpose, or arrived: then they come all the same, but nothing has been torn.
        if (says == DriveSays::Arrives) j.ambush.state = Ambush::State::None;
        else ambush_falls_out(j, false, events), j.said = AmbushSays::DroppedOut;
    }

    if (flies && around && !sets_off) return passes_by(j, me->speed * kStep, events), says;
    if (flies) {
        traffic_rests(j), me = world_find(world, j.fight.player);
        goes_along(j, *me, me->speed * kStep, events);
        if (j.said == AmbushSays::Nothing) j.said = ambush_in_flight(j, events);
        return says;
    }

    const size_t so_far = events.size();
    traffic_step(j);
    me = world_find(world, j.fight.player);             // the list of ships may have moved
    const glm::dvec3 before = me->place;
    ambush_shakes(j);
    fight_step(j.fight, tumble_step(j.ambush.tumble, *me, input), events);
    if (j.said == AmbushSays::Nothing) j.said = ambush_in_fight(j, events);
    if (j.said == AmbushSays::Nothing) j.said = signs_step(j, events);
    if (j.said == AmbushSays::Nothing) j.said = nest_step(j, events);
    if (j.said == AmbushSays::Nothing) raid_step(j, events);
    (void)docking_step(j), purse_step(j, events), contact_step(j, j.hand, events);
    me = world_find(world, j.fight.player);
    for (size_t i = so_far; i < events.size(); ++i)
        if (events[i].ship == j.fight.player && (events[i].what == Event::What::HitShield || events[i].what == Event::What::HitHull)) drive_hit(j.drive);
    me = world_find(world, j.fight.player);
    for (Ship& ship : world.ships) {
        if (on_rails(ship.kind)) continue;
        keeps_off_the_ground(ship, j.system);
        const bool beside = std::ranges::any_of(j.system.places, [&](const Place& p) { return p.held && !p.raiders && glm::distance(p.place, ship.place) < kRepairsWithin; });
        if (ship.side != kOurs || !beside || ship.unhurt < 5) continue;
        const ShipNumbers& n = j.fight.tuning.ships[static_cast<size_t>(ship.kind)];
        mend(ship, kRepairs, 1);
        ship.missiles = missiles_full(j.fight.tuning, ship, ship.id == j.fight.player ? j.purse.racks : 0), ship.flares = static_cast<uint32_t>(n.flares);
    }
    if (!world_find(world, j.wingman)) j.wingman = 0;
    // Into the highway, from anywhere.
    if (me && j.drive.state == Drive::State::Off && j.traffic.life && j.here == j.traffic.place && j.ambush.state == Ambush::State::None && !capital(me->kind) && tube_enters(j.carried, j.traffic.life->highway, j.system.places[j.traffic.place].place, *me)) j.said = AmbushSays::TubeTakes;
    // Whoever drifts away from one node is nearer to another one.
    if (me && j.node && glm::distance(me->place, j.node->begin) > 1.3 * kNodeEach) j.node = lane_from_node(track_of(j.system, j.node->lane, j.node->back), me->place);
    if (me && j.node && j.here && *j.here < j.fixed && glm::distance(me->place, j.system.places[*j.here].place) < 60000) j.node.reset();       // he is there, or back where he began
    // Into the first ring of a lane, or back into one. While raiders hold it, it is dark.
    if (me && j.drive.state != Drive::State::On && tumble_answers(j.ambush.tumble) >= 1)
        if (const auto track = j.node && fight_enemies(j.fight) == 0 && track_entered(*j.node, before, me->place) ? j.node : lane_entered(j.system, before, me->place)) {
            const bool may_break = !j.node && j.caught > 0 && !j.broken_last && (j.caught >= 1 || chance_share(j.chance) < 0.4);
            j.node.reset(), raid_left(j), ambush_new_trip(j), j.ambush.caught_at = 1e9;
            me = world_find(world, j.fight.player);
            const std::optional<size_t> goal = track->to;
            j.drive = {}, j.drive.goal = goal, j.main_goal = track->to;
            j.ride = ride_begin(*track, *me);
            j.ride.breaks_at = may_break ? chance_in(j.chance, 0.36, 0.60) * kLaneTakes : 1e9, j.ride.which = chance_next(j.chance);
            j.broken_last = may_break, j.said = AmbushSays::LaneTakes;
        }
    return says;
}
// book-end: journey-step
