#include "game/sim/weapons.h"

#include "game/sim/tuning.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kDt = static_cast<float>(kStep);

const ShipNumbers& numbers_of(const Tuning& tuning, const Ship& ship) { return tuning.ships[static_cast<size_t>(ship.kind)]; }
const ShipParts& parts_of(const Tuning& tuning, const Ship& ship) { return tuning.hulls.parts[static_cast<size_t>(ship.kind)]; }

void tell(std::vector<Event>& events, Event::What what, uint32_t ship, uint32_t other, const glm::dvec3& from, const glm::dvec3& at, const glm::vec3& normal = {}, float strength = 0)
{
    events.push_back({what, ship, other, from, at, normal, strength});
}

double radians_between(const glm::dvec3& a, const glm::dvec3& b) { return std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)); }

// ---- Who is hit -----------------------------------------------------------------------------

struct Met {
    Ship* ship = nullptr;                // nullptr: nobody
    double after = 2;                    // the share of the way
    glm::dvec3 at = {}, normal = {};     // where on its shield or hull, and which way that looks there
    glm::dvec3 own = {};                 // `at` in the ship's own frame,
    glm::dvec3 line = {}, way = {0, 0, 1};      // and where it truly was when it came so close, and which way it flies, of length 1: whoever passes by beside the hull hits it, but nothing in it
};

// The first ship of another side that something meets on its way. A shield lies close above the hull, everywhere; without one the hull itself has to be met. What passes by no farther than
// `width` hits as well, and there the nearest place is the one that is hit. `before`: where ships were at the beginning of that way; empty if it takes no time.
// Ships that nobody has measured are three balls in a row, and their shield is one large ball.
Met first_met(World& world, std::span<const Before> before, const Tuning& tuning, uint8_t side, const glm::dvec3& from, const glm::dvec3& way, double width)
{
    Met first;
    for (size_t i = 0; i < world.ships.size(); ++i) {
        Ship& ship = world.ships[i];
        if (ship.side == side) continue;
        const ShipNumbers& n = numbers_of(tuning, ship);
        const glm::dvec3 its_way = before.empty() ? glm::dvec3(0) : ship.place - before[i].place;
        const glm::dvec3 passed = way - its_way, off = from - (ship.place - its_way);      // seen from the ship
        // book-begin: who-is-hit
        if (const HullShape* shape = tuning.hulls.of[static_cast<size_t>(ship.kind)].get()) {
            const double above = ship.shield > 0 ? kShieldAbove : 0;
            const double reach = static_cast<double>(shape->reach) + 2 + above + width, closest = std::clamp(-glm::dot(off, passed) / std::max(glm::dot(passed, passed), 1e-12), 0.0, 1.0);
            if (glm::length(off + passed * closest) > reach) continue;
            const glm::dmat3 turned = glm::mat3_cast(stands(ship)), back = glm::transpose(turned);
            const glm::dvec3 own = back * off, own_way = back * passed;
            const double t = way_to_hull(*shape, own, own_way, above + width);
            if (t >= first.after) continue;
            const glm::dvec3 line = own + own_way * t;
            glm::dvec3 place = line, normal = hull_normal(*shape, place);
            for (int again = 0; again < 3; ++again) place -= normal * (hull_distance(*shape, place) - above), normal = hull_normal(*shape, place);
            first = {&ship, t, ship.place - its_way * (1 - t) + turned * place, turned * normal, place, line, glm::length(own_way) > 0 ? glm::normalize(own_way) : glm::dvec3(0, 0, 1)};
            continue;
        }
        // book-end: who-is-hit
        const auto meet = [&](const glm::dvec3& ball, double radius) {
            const double t = touches_after(off - ball, passed, radius);
            if (t < first.after) first = {&ship, t, from + way * t, glm::normalize(off - ball + passed * t), glm::inverse(stands(ship)) * (off + passed * t), glm::inverse(stands(ship)) * (off + passed * t), glm::inverse(stands(ship)) * glm::normalize(passed)};
        };
        const double around = 0.55 * static_cast<double>(n.length) + width;
        if (ship.shield > 0) {
            meet({}, around);
        } else if (touches_after(off, passed, around) <= 1 || glm::dot(off, off) < around * around) {
            for (const Ball& ball : ship_balls(ship, tuning)) meet(ball.place - ship.place, ball.radius + width);
        }
    }
    // book-begin: covered
    // A turret has no shield. As long as the ship that carries it has one, that one takes it.
    if (first.ship && first.ship->rides)
        if (Ship* on = world_find(world, first.ship->rides); on && on->shield > 0) {
            first.ship = on, first.own = first.line = glm::inverse(stands(*on)) * (first.at - on->place);
            first.way = glm::length(way) > 0 ? glm::inverse(stands(*on)) * glm::normalize(way) : glm::dvec3(0, 0, 1);
        }
    // book-end: covered
    return first;
}

// book-begin: hurt
// Points against a ship: the shield takes them first, and what it cannot take any more goes on to the hull, and through it to what lies behind. near: metres around, if it bursts.
struct Costs { float shield, hull, parts, near = 0; };
void hurt(const Met& met, uint32_t by, float points, const Costs& on, const glm::dvec3& at, const Tuning& tuning, std::vector<Event>& events)
{
    Ship& ship = *met.ship;
    const glm::dvec3& own = met.own;
    const glm::vec3 normal = met.normal;
    const ShipNumbers& n = numbers_of(tuning, ship);
    ship.unhurt = 0, ship.hurt_by = by;
    if (ship.shield > 0) {
        const float takes = points * on.shield / (n.shield * power_does(ship, power::kTough));
        const float lost = std::min(takes, ship.shield);
        ship.shield -= lost;
        tell(events, Event::What::HitShield, ship.id, by, own, at, normal, lost);
        if (ship.shield > 0) return;
        tell(events, Event::What::ShieldDown, ship.id, by, own, at, normal);
        points *= 1 - (takes > 0 ? lost / takes : 1);
        if (points <= 0) return;
    }
    const float lost = std::min(points * on.hull / n.hull, ship.hull);
    ship.hull -= lost;
    tell(events, Event::What::HitHull, ship.id, by, own, at, normal, lost);
    parts_hit(ship, tuning.hulls.parts[static_cast<size_t>(ship.kind)], by, points * on.parts, on.near > 0 ? own : met.line, met.way, static_cast<double>(on.near), events);
}
// book-end: hurt

// ---- Things that fly ----------------------------------------------------------------------------

void shots_go_on(World& world, std::span<const Before> before, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    for (Shot& shot : world.shots) {
        const glm::dvec3 way = shot.speed * kStep;
        const double length = glm::length(way);
        const Met met = first_met(world, before, tuning, shot.side, shot.place, way, tuning.gun.width);
        uint32_t rock = 0;
        const float free = ray_to_rock(rocks, shot.place, way / length, static_cast<float>(length), 0, &rock);
        if (met.ship && met.after * length <= static_cast<double>(free)) {
            hurt(met, shot.ship, shot.points, {tuning.gun.on_shield, tuning.gun.on_hull, tuning.gun.on_parts}, met.at, tuning, events);
            shot.left = 0;
        } else if (free < static_cast<float>(length)) {
            const glm::dvec3 at = shot.place + way * (static_cast<double>(free) / length);
            tell(events, Event::What::HitRock, shot.ship, 0, at, at, normal_of(rocks, rock, at), 0);
            shot.left = 0;
        }
        shot.place += way;
        shot.left -= kDt;
    }
    std::erase_if(world.shots, [](const Shot& s) { return s.left <= 0; });
}

// book-begin: missile
// A missile looks ahead: it flies to where both will meet, but it can turn only so fast, and it sees only what is in front of it.
void missile_turns(Missile& missile, const glm::dvec3& target, const glm::dvec3& target_speed, const MissileNumbers& n)
{
    const glm::dvec3 off = target - missile.place;
    double speed = glm::length(missile.speed);
    const glm::dvec3 nose = missile.speed / speed;
    if (radians_between(nose, off) > glm::radians(static_cast<double>(n.sees))) {
        missile.target = 0;
        return;
    }
    const double time = glm::length(off) / std::max(50.0, glm::dot(missile.speed - target_speed, glm::normalize(off)));
    const glm::dvec3 to = off + target_speed * std::min(time, 3.0);
    const double angle = radians_between(nose, to), most = glm::radians(static_cast<double>(n.turning)) * kStep;
    const glm::dvec3 axis = glm::cross(nose, to);
    if (angle > 1e-9 && glm::length(axis) > 0) missile.speed = glm::angleAxis(std::min(angle, most), glm::normalize(axis)) * missile.speed;
}
// book-end: missile

void missiles_go_on(World& world, std::span<const Before> before, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    MissileNumbers better = tuning.missile;
    better.points = better.fighter_points, better.turning = better.fighter_turning, better.sees = better.fighter_sees, better.blast = better.fighter_blast;
    for (Missile& missile : world.missiles) {
        const MissileNumbers& n = missile.fighters ? better : tuning.missile;
        // Whom does it follow, and is that one still there?
        const Ship* ship = world_find(world, missile.target);
        const auto flare = std::find_if(world.flares.begin(), world.flares.end(), [&](const Flare& f) { return f.id == missile.target; });
        const bool flares = !ship && missile.target && flare != world.flares.end();
        if (ship) missile_turns(missile, ship->place, ship->speed, n);
        else if (flares) missile_turns(missile, flare->place, flare->speed, n);
        else missile.target = 0;
        // Up to its own speed within half a second or so, whatever that of its ship was.
        const double speed = glm::length(missile.speed);
        missile.speed *= (speed + std::clamp(static_cast<double>(n.speed) - speed, -800 * kStep, 800 * kStep)) / speed;

        const glm::dvec3 way = missile.speed * kStep;
        const double length = glm::length(way);
        const Met met = first_met(world, before, tuning, missile.side, missile.place, way, n.blast);
        const float free = ray_to_rock(rocks, missile.place, way / length, static_cast<float>(length));
        double ends = 2;
        if (met.ship && met.after * length <= static_cast<double>(free)) {
            ends = met.after;
            const bool measured = tuning.hulls.of[static_cast<size_t>(met.ship->kind)] != nullptr;
            hurt(met, missile.ship, n.points, {n.on_shield, n.on_hull, n.on_parts, n.parts_near}, measured ? met.at : met.at - met.normal * static_cast<double>(n.blast), tuning, events);
        } else if (free < static_cast<float>(length)) {
            ends = static_cast<double>(free) / length;
        } else if (flares && touches_after(missile.place - flare->place, way - flare->speed * kStep, n.blast) <= 1) {
            ends = 1;
            flare->left = 0;
        }
        missile.left -= kDt;
        if (ends > 1 && missile.left <= 0) ends = 1;
        missile.place += way * std::min(ends, 1.0);
        if (ends > 1) continue;
        missile.left = 0;
        tell(events, Event::What::Explosion, missile.ship, met.ship ? met.ship->id : 0, missile.place, missile.place, {}, met.ship ? 13 : 2 * tuning.missile.blast);      // one that hits is seen and heard by everybody
    }
    std::erase_if(world.missiles, [](const Missile& m) { return m.left <= 0; });
}

void rest_goes_on(World& world, const RockGrid& rocks)
{
    for (Flare& flare : world.flares) flare.place += flare.speed * kStep, flare.left -= kDt;
    std::erase_if(world.flares, [](const Flare& f) { return f.left <= 0; });
    for (Wreck& wreck : world.wrecks) {
        const glm::dvec3 way = wreck.speed * kStep;
        const double length = glm::length(way);
        if (length > 0 && ray_to_rock(rocks, wreck.place, way / length, static_cast<float>(length)) < static_cast<float>(length)) wreck.left = 0;
        wreck.place += way, wreck.left -= kDt;
        if (const float turn = glm::length(wreck.spin); turn > 0)
            wreck.facing = glm::normalize(wreck.facing * glm::angleAxis(static_cast<double>(turn) * kStep, glm::dvec3(wreck.spin / turn)));
    }
    std::erase_if(world.wrecks, [](const Wreck& w) { return w.left <= 0; });
    // Whoever has followed a flare that has burnt out follows nobody.
    for (Missile& m : world.missiles)
        if (m.target && !world_find(world, m.target) && std::none_of(world.flares.begin(), world.flares.end(), [&](const Flare& f) { return f.id == m.target; })) m.target = 0;
}

// ---- Triggers ---------------------------------------------------------------------------------------

void laser_fires(World& world, Ship& ship, bool pressed, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    const LaserNumbers& n = tuning.laser;
    if (ship.heat <= 0.5f) ship.overheated = false;
    if (!pressed || ship.overheated) {
        ship.heat = std::max(0.0f, ship.heat - kDt * power_does(ship, power::kCools) / n.cold_after);
        return;
    }
    ship.heat = std::min(1.0f, ship.heat + kDt * (2 - works(ship, parts_of(tuning, ship), PartKind::Generator)) / (n.hot_after * power_does(ship, power::kCools)));
    if (ship.heat >= 1) ship.overheated = true;

    const glm::dvec3 aim = aim_of(ship);
    const Met met = first_met(world, {}, tuning, ship.side, ship.place, aim * static_cast<double>(n.range), n.width);
    uint32_t rock = 0;
    const float free = ray_to_rock(rocks, ship.place, aim, n.range, 0, &rock);
    const double to_ship = met.ship ? met.after * n.range : 1e300;
    const bool hits = to_ship <= static_cast<double>(free);
    const glm::dvec3 at = hits ? met.at : ship.place + aim * static_cast<double>(free);
    tell(events, Event::What::Laser, ship.id, hits ? met.ship->id : 0, ship.place, at);
    if (hits) hurt(met, ship.id, numbers_of(tuning, ship).laser * works(ship, parts_of(tuning, ship), PartKind::Laser) * power_does(ship, power::kHurts) * kDt, {n.on_shield, n.on_hull, n.on_parts}, at, tuning, events);
    else if (free < n.range) tell(events, Event::What::HitRock, ship.id, 0, at, at, normal_of(rocks, rock, at), 0);
}

void missile_looks(const World& world, Ship& ship, const RockGrid& rocks, const Tuning& tuning)
{
    const uint32_t whom = ship.missiles > 0 && ship.armed >= 1 && works(ship, parts_of(tuning, ship), PartKind::Sensors) > 0 ? aimed_at(world, ship) : 0;
    const Ship* target = world_find(world, whom);
    bool sees = false;
    if (target) {
        const glm::dvec3 off = target->place - ship.place;
        const double distance = glm::length(off);
        sees = distance < static_cast<double>(tuning.missile.range) && distance > 1 && ray_to_rock(rocks, ship.place, off / distance, static_cast<float>(distance)) >= static_cast<float>(distance);
    }
    if (!sees) ship.lock_on = 0, ship.lock = 0;
    else if (whom != ship.lock_on) ship.lock_on = whom, ship.lock = 0;
    else ship.lock = std::min(ship.lock + kDt * power_does(ship, power::kLocks), tuning.missile.lock);
}

void triggers(World& world, const std::span<const ShipInput> inputs, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    for (size_t i = 0; i < world.ships.size(); ++i) {
        Ship& ship = world.ships[i];
        const ShipInput& input = inputs[i];
        const ShipNumbers& n = numbers_of(tuning, ship);
        ship.aim = input.aim;
        const glm::dvec3 aim = aim_of(ship), muzzle = ship.place + aim * (0.5 * static_cast<double>(n.length));
        for (float* wait : {&ship.gun_wait, &ship.missile_wait, &ship.flare_wait}) *wait = std::max(0.0f, *wait - kDt);
        mounts_step(ship, input.armed, tuning, events);
        const bool locked = ship.armed >= 1;

        laser_fires(world, ship, input.laser && locked && works(ship, parts_of(tuning, ship), PartKind::Laser) > 0, rocks, tuning, events);
        if (const float gun = input.gun && locked && ship.gun_wait <= 0 ? works(ship, parts_of(tuning, ship), PartKind::Gun) : 0; gun > 0) {
            ship.gun_wait = tuning.gun.every / std::max(gun, 0.3f);           // a damaged one stutters
            world.shots.push_back({ship.id, ship.side, muzzle, ship.speed + aim * static_cast<double>(tuning.gun.speed), n.gun * power_does(ship, power::kHurts), tuning.gun.left});
            tell(events, Event::What::GunShot, ship.id, 0, muzzle, muzzle, aim);
        }
        missile_looks(world, ship, rocks, tuning);
        if (input.missile && ship.missile_wait <= 0 && ship.lock_on && ship.lock >= tuning.missile.lock) {
            --ship.missiles;
            ship.missile_wait = tuning.missile.every, ship.lock = 0;
            const double least = std::max(100.0, glm::dot(ship.speed, aim) + 50);        // away from its ship, however fast that is
            world.missiles.push_back({world.next_id++, ship.id, ship.side, ship.lock_on, muzzle, aim * least, tuning.missile.left, ship.kind == ShipKind::Fighter && ship.side == 0});
            tell(events, Event::What::MissileAway, ship.id, ship.lock_on, muzzle, muzzle, aim);
        }
        if (input.flare && ship.flare_wait <= 0 && ship.flares > 0) {
            --ship.flares;
            ship.flare_wait = tuning.flare.every;
            const Flare flare = {world.next_id++, ship.id, ship.place, ship.speed * 0.5 + ship.facing * glm::dvec3(0, -40, 0), tuning.flare.left};
            world.flares.push_back(flare);
            tell(events, Event::What::FlareOut, ship.id, 0, flare.place, flare.place);
            for (Missile& m : world.missiles)
                if (m.target == ship.id && glm::length(m.place - ship.place) < static_cast<double>(tuning.flare.reach)) {
                    uint64_t luck = flare.id * 0x9e3779b97f4a7c15ull ^ m.id;
                    if (!m.fighters || chance_share(luck) < static_cast<double>(tuning.missile.fighter_fooled)) m.target = flare.id;
                }
        }
    }
}

void shields_come_back(World& world, const Tuning& tuning, std::vector<Event>& events)
{
    for (Ship& ship : world.ships) {
        ship.unhurt = std::min(ship.unhurt + kDt, 1000.0f);
        parts_step(ship, parts_of(tuning, ship), events);
        const float back = weakened(numbers_of(tuning, ship), ship, parts_of(tuning, ship)).shield_back;
        if (ship.unhurt < tuning.shield_after / power_does(ship, power::kSooner) || ship.shield >= 1 || !(back > 0)) continue;
        if (ship.shield <= 0) tell(events, Event::What::ShieldBack, ship.id, 0, ship.place, ship.place);
        ship.shield = std::min(1.0f, ship.shield + back * kDt);
    }
}

}   // namespace

glm::dvec3 lead_place(const Ship& from, const Ship& to, double shot_speed)
{
    // book-begin: lead
    // Seen from the shooter the target is at p and flies with v. The shot is there after t if |p + v t| = s t.
    const glm::dvec3 p = to.place - from.place, v = to.speed - from.speed;
    const double a = shot_speed * shot_speed - glm::dot(v, v), b = glm::dot(p, v), c = glm::dot(p, p);
    if (a <= 0) return to.place;
    const double t = (b + std::sqrt(b * b + a * c)) / a;
    return to.place + v * t;
    // book-end: lead
}

glm::dvec3 aim_of(const Ship& ship) { return glm::normalize(ship.facing * glm::dvec3(ship.aim)); }

glm::vec3 aim_at(const Ship& ship, const glm::dvec3& place)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * (place - ship.place);
    const double distance = glm::length(to);
    return distance > 1e-6 ? glm::vec3(to / distance) : glm::vec3(0, 0, -1);
}

uint32_t aimed_at(const World& world, const Ship& ship)
{
    const glm::dvec3 aim = aim_of(ship), nose = nose_of(ship);
    double nearest = 1e9;
    uint32_t whom = 0;
    for (const Ship& other : world.ships) {
        if (other.side == ship.side || other.id == ship.id || on_rails(other.kind)) continue;       // nobody aims at a freighter by mistake
        const glm::dvec3 off = other.place - ship.place;
        if (radians_between(nose, off) > glm::radians(static_cast<double>(kAimCone))) continue;
        if (const double angle = radians_between(aim, off); angle < nearest) nearest = angle, whom = other.id;
    }
    return whom;
}

// book-begin: mounts
void mounts_step(Ship& ship, bool out, const Tuning& tuning, std::vector<Event>& events)
{
    if (!flies(ship.kind) || capital(ship.kind)) return;
    const float before = ship.armed, goal = out ? 1.0f : 0.0f;
    if (before == goal) return;
    ship.armed = out ? std::min(1.0f, before + kDt / tuning.mount.out) : std::max(0.0f, before - kDt / tuning.mount.in);
    if (before == 1 - goal) tell(events, Event::What::WeaponsMove, ship.id, 0, ship.place, ship.place, {}, goal);
    if (ship.armed == goal) tell(events, Event::What::WeaponsLock, ship.id, 0, ship.place, ship.place, {}, goal);
}
// book-end: mounts

void weapons_step(World& world, std::span<const Before> before, std::span<const ShipInput> inputs, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    shots_go_on(world, before, rocks, tuning, events);
    missiles_go_on(world, before, rocks, tuning, events);
    rest_goes_on(world, rocks);
    triggers(world, inputs, rocks, tuning, events);
    shields_come_back(world, tuning, events);
}

void lost_step(World& world, const Tuning& tuning, std::vector<Event>& events)
{
    std::vector<uint32_t> gone;
    // book-begin: breaks-up
    // A large ship does not burst at once: for some seconds one thing in it after the other does.
    for (Ship& ship : world.ships) {
        if (!capital(ship.kind) || (ship.hull > 0 && ship.dying <= 0)) continue;
        const float before = ship.dying > 0 ? ship.dying : kDiesFor;
        ship.dying = before - kDt, ship.shield = 0, ship.hull = ship.dying > 0 ? 1e-3f : 0.0f;
        constexpr float kEvery = 0.45f;
        const HullShape* shape = tuning.hulls.of[static_cast<size_t>(ship.kind)].get();
        if (ship.dying <= 0 || std::floor(before / kEvery) == std::floor(ship.dying / kEvery) || !shape || shape->balls.empty()) continue;
        const HullBall& ball = shape->balls[chance_next(world.chance) % shape->balls.size()];
        const glm::dvec3 off = chance_ball(world.chance), at = ship.place + stands(ship) * (glm::dvec3(ball.place) + (glm::length(off) > 0.01 ? glm::normalize(off) : glm::dvec3(0, 1, 0)) * static_cast<double>(ball.radius));
        tell(events, Event::What::Explosion, ship.id, ship.hurt_by, at, at, {}, static_cast<float>(chance_in(world.chance, 14, 34)));
    }
    // Whatever was mounted on it goes with it.
    for (Ship& ship : world.ships)
        if (ship.rides)
            if (const Ship* on = world_find(world, ship.rides); !on || on->hull <= 0) ship.hull = 0, ship.hurt_by = on ? on->hurt_by : 0;
    // book-end: breaks-up
    for (const Ship& ship : world.ships) {
        if (ship.hull > 0) continue;
        gone.push_back(ship.id);
        const float length = numbers_of(tuning, ship).length;
        tell(events, Event::What::Explosion, ship.id, ship.hurt_by, ship.place, ship.place, {}, capital(ship.kind) ? 0.7f * length : 2 * length);
        tell(events, Event::What::ShipGone, ship.id, ship.hurt_by, ship.place, ship.place, {}, length);
        // book-begin: big-pieces
        if (capital(ship.kind)) {
            const glm::dmat3 turned = glm::mat3_cast(stands(ship));
            for (int i = 0; i < kBigPieces; ++i) {
                const glm::dvec3 off = big_piece(i), any = chance_ball(world.chance);
                Wreck w;
                w.id = world.next_id++, w.kind = ship.kind, w.side = ship.side, w.shape = static_cast<uint32_t>(i);
                w.place = ship.place + turned * off, w.speed = ship.speed + turned * (off * 0.16) + any * 5.0;
                w.facing = stands(ship), w.spin = chance_ball(world.chance) * 0.22;
                w.size = 40, w.left = static_cast<float>(chance_in(world.chance, 70, 110));
                world.wrecks.push_back(w);
                tell(events, Event::What::Explosion, ship.id, ship.hurt_by, w.place, w.place + any * 9.0, {}, static_cast<float>(chance_in(world.chance, 30, 52)));
            }
            continue;
        }
        // book-end: big-pieces
        const int pieces = 4 + static_cast<int>(chance_next(world.chance) % 5);
        for (int i = 0; i < pieces; ++i) {
            const glm::dvec3 off = chance_ball(world.chance);
            Wreck w;
            w.id = world.next_id++;
            w.kind = ship.kind, w.side = ship.side;
            w.shape = static_cast<uint32_t>(chance_next(world.chance) >> 32);
            w.place = ship.place + off * (0.3 * static_cast<double>(length)), w.speed = ship.speed + off * 30.0;
            w.facing = ship.facing, w.spin = chance_ball(world.chance) * 3.0;
            w.size = length * static_cast<float>(chance_in(world.chance, 0.15, 0.4)), w.left = static_cast<float>(chance_in(world.chance, 15, 40));
            world.wrecks.push_back(w);
        }
    }
    if (gone.empty()) return;
    // book-begin: forget
    const auto forget = [&](uint32_t& id) { if (std::find(gone.begin(), gone.end(), id) != gone.end()) id = 0; };
    std::erase_if(world.ships, [](const Ship& s) { return s.hull <= 0; });
    for (Ship& s : world.ships) {
        forget(s.hurt_by), forget(s.lock_on);
        if (!s.lock_on) s.lock = 0;
    }
    for (Shot& s : world.shots) forget(s.ship);
    for (Missile& m : world.missiles) forget(m.ship), forget(m.target);
    for (Flare& f : world.flares) forget(f.ship);
    // book-end: forget
}
