#include "game/sim/weapons.h"

#include "game/sim/ability.h"
#include "game/sim/tuning.h"
#include "game/sim/wrecks.h"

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
            const double above = shield_up(ship) > 0 ? kShieldAbove : 0;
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
        if (shield_up(ship) > 0) {
            meet({}, around);
        } else if (touches_after(off, passed, around) <= 1 || glm::dot(off, off) < around * around) {
            for (const Ball& ball : ship_balls(ship, tuning)) meet(ball.place - ship.place, ball.radius + width);
        }
    }
    // book-begin: covered
    // A turret has no shield. As long as the ship that carries it has one, that one takes it.
    if (first.ship && first.ship->rides)
        if (Ship* on = world_find(world, first.ship->rides); on && shield_up(*on) > 0) {
            first.ship = on, first.own = first.line = glm::inverse(stands(*on)) * (first.at - on->place);
            first.way = glm::length(way) > 0 ? glm::inverse(stands(*on)) * glm::normalize(way) : glm::dvec3(0, 0, 1);
        }
    // book-end: covered
    return first;
}

// book-begin: hurt
// Points against a ship: the shield takes them first, and what it cannot take any more goes on to the hull, and through it to what lies behind. near: metres around, if it bursts.
struct Costs { float shield, hull, parts, near = 0, through = 0; };       // through: the share that no shield stops
void hurt(const Met& met, uint32_t by, float points, const Costs& on, const glm::dvec3& at, const Tuning& tuning, std::vector<Event>& events)
{
    Ship& ship = *met.ship;
    const glm::dvec3& own = met.own;
    const glm::vec3 normal = met.normal;
    const ShipNumbers& n = numbers_of(tuning, ship);
    ship.unhurt = 0, ship.hurt_by = by;
    if (met.way.z > std::cos(glm::radians(static_cast<double>(tuning.bow.wide)))) {                    // it came from ahead
        if (ship.kind == ShipKind::Bulwark) points *= tuning.bow.takes;
        if (uses(ship, Ability::ThickBow)) points *= tuning.plates_take;
    }
    if (shield_up(ship) > 0) {
        const float passes = points * on.through;
        const float takes = (points - passes) * on.shield / (n.shield * ship.made * power_does(ship, power::kTough));
        const float lost = std::min(takes, ship.shield);
        ship.shield -= lost;
        tell(events, Event::What::HitShield, ship.id, by, own, at, normal, lost);
        if (ship.shield > 0) {
            points = passes;
        } else {
            tell(events, Event::What::ShieldDown, ship.id, by, own, at, normal);
            points = (points - passes) * (1 - (takes > 0 ? lost / takes : 1)) + passes;
        }
        if (points <= 0) return;
    }
    const float lost = std::min(points * on.hull / (n.hull * ship.made), ship.hull);
    ship.hull -= lost;
    tell(events, Event::What::HitHull, ship.id, by, own, at, normal, lost);
    parts_hit(ship, tuning.hulls.parts[static_cast<size_t>(ship.kind)], by, points * on.parts, on.near > 0 ? own : met.line, met.way, static_cast<double>(on.near), events);
}
// book-end: hurt

// ---- Things that fly ----------------------------------------------------------------------------

// book-begin: thrown-off
// A heavy shell throws whoever it hits off his way, the lighter he is the more, and turns him by where it has met him: for a moment he shoots at nothing.
void thrown_off(Ship& ship, const Met& met, const glm::dvec3& way, float throws, const Tuning& tuning)
{
    if (!flies(ship.kind) || capital(ship.kind)) return;
    const double light = static_cast<double>(throws / std::max(numbers_of(tuning, ship).mass, 0.5f));
    ship.speed += way * light;
    const glm::dvec3 arm = met.own / std::max(0.5 * static_cast<double>(numbers_of(tuning, ship).length), 1.0), push = glm::inverse(ship.facing) * way;
    glm::dvec3 turn = glm::cross(arm, push);
    if (glm::length(turn) < 0.35) turn = 0.35 * glm::normalize(turn + glm::dvec3(0.2, 0.1, 0));         // one right through its middle still shakes it
    ship.spin += glm::vec3(turn * std::min(light * 0.09, 5.0)), ship.reels = static_cast<float>(std::clamp(light / 90, 0.1, 0.6));
}
// book-end: thrown-off

void shots_go_on(World& world, std::span<const Before> before, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    for (Shot& shot : world.shots) {
        const GunNumbers& gun = shell_numbers(tuning, shot.kind);
        const glm::dvec3 way = shot.speed * kStep;
        const double length = glm::length(way);
        const Met met = first_met(world, before, tuning, shot.side, shot.place, way, gun.width);
        uint32_t rock = 0;
        const float free = ray_to_rock(rocks, shot.place, way / length, static_cast<float>(length), 0, &rock);
        if (met.ship && met.after * length <= static_cast<double>(free)) {
            hurt(met, shot.ship, shot.points, {gun.on_shield, gun.on_hull, gun.on_parts}, met.at, tuning, events);
            if (gun.throws > 0) tell(events, Event::What::Explosion, shot.ship, met.ship->id, met.at, met.at, {}, 9);          // it bursts there
            if (gun.throws > 0) thrown_off(*met.ship, met, way / length, gun.throws, tuning);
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
        const MissileNumbers& n = missile.kind == Arms::Swarm ? tuning.swarm : missile.kind == Arms::Torpedo ? tuning.torpedo : missile.fighters ? better : tuning.missile;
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
        tell(events, Event::What::Explosion, missile.ship, met.ship ? met.ship->id : 0, missile.place, missile.place, {}, missile.kind == Arms::Torpedo ? 34 : met.ship ? 13 : 2 * tuning.missile.blast);      // one that hits is seen and heard by everybody
    }
    std::erase_if(world.missiles, [](const Missile& m) { return m.left <= 0; });
}

void rest_goes_on(World& world)
{
    for (Flare& flare : world.flares) flare.place += flare.speed * kStep, flare.left -= kDt;
    std::erase_if(world.flares, [](const Flare& f) { return f.left <= 0; });
    // Whoever has followed a flare that has burnt out follows nobody.
    for (Missile& m : world.missiles)
        if (m.target && !world_find(world, m.target) && std::none_of(world.flares.begin(), world.flares.end(), [&](const Flare& f) { return f.id == m.target; })) m.target = 0;
}

// ---- Guns ----------------------------------------------------------------------------------------

float by_size(float each, uint8_t size) { return std::pow(each, static_cast<float>(size)); }

// book-begin: gun-aims
// Where each gun points. One that is fixed looks where the nose does, but for a degree or so in which it still follows the hand. The others follow the pointer, large ones slowly, and a flare throws them off.
void guns_aim(Ship& ship, uint64_t step, const Tuning& tuning)
{
    ship.dazzled = std::max(0.0f, ship.dazzled - kDt);
    glm::vec3 wanted = ship.aim;
    if (ship.dazzled > 0) {
        const float t = static_cast<float>(static_cast<double>(step % 1200000) * kStep), of = static_cast<float>(ship.id % 17);
        const glm::vec2 off = std::tan(glm::radians(tuning.dazzle.wide)) * glm::vec2(std::sin(2.3f * t + of), std::cos(1.7f * t + 2 * of));
        const glm::vec3 side = glm::normalize(glm::cross(wanted, glm::vec3(0, 1, 0))), up = glm::cross(side, wanted);
        wanted = glm::normalize(wanted + off.x * side + off.y * up);
    }
    for (size_t i = 0; i < kMostGuns; ++i) {
        const GunFit& fit = ship.arms.guns[i];
        if (fit.gun == Gun::None) continue;
        glm::vec3& aim = ship.guns[i].aim;
        const glm::vec3 nose = {0, 0, -1};
        const auto towards = [](const glm::vec3& from, const glm::vec3& to, float most) {
            const float angle = static_cast<float>(radians_between(from, to));
            return angle <= most ? to : glm::normalize(glm::angleAxis(most, glm::normalize(glm::cross(from, to))) * from);
        };
        if (fit.fixed) aim = towards(nose, ship.aim, glm::radians(tuning.fixed.helps));
        else if (fit.size == 0) aim = wanted;
        else aim = towards(aim, wanted, glm::radians(tuning.size.follows) * by_size(0.5f, static_cast<uint8_t>(fit.size - 1)) * kDt);
    }
}
// book-end: gun-aims

struct Muzzle { glm::dvec3 at, way; };
// A gun in the middle of its ship shoots along its aim. One that sits elsewhere shoots at the place where that aim has come as far as whoever the ship aims at, so that all of them meet there.
Muzzle muzzle_of(const World& world, const Ship& ship, size_t i, float ahead, const Tuning& tuning)
{
    const glm::dvec3 way = glm::normalize(ship.facing * glm::dvec3(ship.guns[i].aim));
    const std::vector<GunMount>& mounts = tuning.hulls.guns[static_cast<size_t>(ship.kind)];
    const glm::dvec3 sits = i < mounts.size() ? glm::dvec3(mounts[i].place) : glm::dvec3(0);
    if (sits == glm::dvec3(0)) return {ship.place + way * static_cast<double>(ahead), way};
    const Ship* target = world_find(world, aimed_at(world, ship));
    const glm::dvec3 from = ship.place + ship.facing * sits, meet = ship.place + way * (target ? std::max(glm::distance(target->place, ship.place), 150.0) : 1000.0);
    return {from, glm::normalize(meet - from)};
}
// Where this gun shoots in the end. One that is fixed is drawn a little to whoever is almost before it, each gun to where its own shots would meet him: a laser at him, a shell ahead of him.
Muzzle aimed_muzzle(const World& world, const Ship& ship, size_t i, float ahead, const Tuning& tuning)
{
    Muzzle m = muzzle_of(world, ship, i, ahead, tuning);
    glm::dvec3 way;
    if (const float share = ship.arms.guns[i].fixed ? fixed_snap(world, ship, i, tuning, &way) : 0; share > 0) m.way = glm::normalize(glm::mix(m.way, way, static_cast<double>(share)));
    return m;
}

// book-begin: store
// What a gun of this fit asks for: energy of the store, a share of it, or heat, a share of all that the ship stands.
float draws(const Tuning& tuning, const GunFit& fit) { return fit.fixed ? tuning.fixed.draws : 1; }
float energy_for(const Tuning& tuning, const Ship& ship, const GunFit& fit, float energy) { return energy * by_size(tuning.size.energy, fit.size) * draws(tuning, fit) / numbers_of(tuning, ship).store; }
float heat_for(const Tuning& tuning, const Ship& ship, const GunFit& fit, float heat) { return heat * by_size(tuning.size.heat, fit.size) * draws(tuning, fit) / (numbers_of(tuning, ship).heat_room * power_does(ship, power::kCools)); }
void heats(Ship& ship, float heat)
{
    if (heat > 0 && (ship.heat = std::min(1.0f, ship.heat + heat)) >= 1) ship.overheated = true;
}
// book-end: store

// Whatever changes the points of all that this ship shoots just now.
float hits_with(const Ship& ship, const Tuning& tuning) { return ship.made * power_does(ship, power::kHurts) * (uses(ship, Ability::Dive) ? tuning.dive_hits : 1); }

// One mount that shines. Returns whether it is at work, and so whether the ship gets no cooler.
bool shines_on(World& world, Ship& ship, size_t i, bool pressed, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    const GunFit& fit = ship.arms.guns[i];
    const LaserNumbers& n = laser_numbers(tuning, fit.gun);
    GunNow& now = ship.guns[i];
    now.wait = std::max(0.0f, now.wait - kDt);
    // One that shines for a moment ends by itself, whatever the finger does.
    const bool on = now.on > 0;
    if ((!pressed || ship.overheated) && !on) return now.charge = 0, false;
    // book-begin: laser-in-hits
    if (n.lasts > 0) {
        if (!on) {
            const float asks = energy_for(tuning, ship, fit, n.energy);
            if (ship.store < asks) return now.charge = 0, false;
            heats(ship, heat_for(tuning, ship, fit, kDt * (2 - works(ship, parts_of(tuning, ship), PartKind::Generator)) / n.hot_after));
            if (now.wait > 0) return true;
            if ((now.charge += kDt) < n.charge) return true;
            now.charge = 0, now.on = n.lasts, now.wait = n.every * by_size(tuning.size.slower, fit.size), ship.store -= asks;
        } else heats(ship, heat_for(tuning, ship, fit, kDt * (2 - works(ship, parts_of(tuning, ship), PartKind::Generator)) / n.hot_after));
        now.on -= kDt;
    } else {
        if (ship.dry) return false;
        heats(ship, heat_for(tuning, ship, fit, kDt * (2 - works(ship, parts_of(tuning, ship), PartKind::Generator)) / n.hot_after));
        if ((ship.store -= energy_for(tuning, ship, fit, n.energy) * kDt) <= 0) ship.store = 0, ship.dry = true;
    }
    // book-end: laser-in-hits

    const Muzzle from = aimed_muzzle(world, ship, i, 0, tuning);
    const Met met = first_met(world, {}, tuning, ship.side, from.at, from.way * static_cast<double>(n.range), n.width);
    uint32_t rock = 0;
    const float free = ray_to_rock(rocks, from.at, from.way, n.range, 0, &rock);
    const double to_ship = met.ship ? met.after * n.range : 1e300;
    const bool hits = to_ship <= static_cast<double>(free);
    const glm::dvec3 at = hits ? met.at : from.at + from.way * static_cast<double>(free);
    events.push_back({Event::What::Laser, ship.id, hits ? met.ship->id : 0, from.at, at, {}, static_cast<float>(fit.gun), static_cast<uint8_t>(i)});
    // In hits a larger one gives all that it would have given meanwhile.
    const float slower = n.lasts > 0 ? by_size(tuning.size.slower, fit.size) : 1;
    const float points = numbers_of(tuning, ship).laser * hits_with(ship, tuning) * works(ship, parts_of(tuning, ship), PartKind::Laser) * gun_strength(tuning, fit) * slower * kDt * n.strength;
    if (hits) hurt(met, ship.id, points, {n.on_shield, n.on_hull, n.on_parts, 0, n.through}, at, tuning, events);
    else if (free < n.range) tell(events, Event::What::HitRock, ship.id, 0, at, at, normal_of(rocks, rock, at), 0);
    return true;
}

// One that throws something.
void shoots(World& world, Ship& ship, size_t i, bool pressed, const Tuning& tuning, std::vector<Event>& events)
{
    const GunFit& fit = ship.arms.guns[i];
    const GunNumbers& n = shell_numbers(tuning, fit.gun);
    const float whole = works(ship, parts_of(tuning, ship), PartKind::Gun), asks = energy_for(tuning, ship, fit, n.energy);
    GunNow& now = ship.guns[i];
    // A large one asks for its energy when the trigger is touched, glows, and then goes off by itself.
    if (now.charge <= 0 && (!pressed || now.wait > 0 || !(whole > 0) || (n.heat > 0 && ship.overheated) || ship.store < asks)) return;
    if (n.charge > 0) {
        if (now.charge <= 0) ship.store -= asks;
        now.charge += kDt, ship.steady = std::max(ship.steady, n.steady);
        if (now.charge < n.charge) return;
        now.charge = 0;
    }
    const float slower = by_size(tuning.size.slower, fit.size);
    if (n.charge <= 0) ship.store -= asks;
    now.wait = n.every * slower / std::max(whole, 0.3f);           // a damaged one stutters
    heats(ship, heat_for(tuning, ship, fit, n.heat));
    const Muzzle from = aimed_muzzle(world, ship, i, 0.5f * numbers_of(tuning, ship).length, tuning);
    const float points = numbers_of(tuning, ship).gun * hits_with(ship, tuning) * gun_strength(tuning, fit) * slower * n.strength;
    const glm::dvec3 side = glm::normalize(glm::cross(from.way, std::abs(from.way.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0))), over = glm::cross(side, from.way);
    for (int piece = 0; piece < static_cast<int>(n.pieces); ++piece) {
        glm::dvec3 way = from.way;
        if (n.spread > 0) {
            const double turn = 6.283185307179586 * chance_share(world.chance), off = std::tan(glm::radians(static_cast<double>(n.spread))) * std::sqrt(chance_share(world.chance));
            way = glm::normalize(way + off * (std::cos(turn) * side + std::sin(turn) * over));
        }
        world.shots.push_back({ship.id, ship.side, from.at, ship.speed + way * static_cast<double>(n.speed), points, n.left, fit.gun, fit.size});
    }
    ship.speed -= from.way * static_cast<double>(n.kicks / numbers_of(tuning, ship).mass);
    events.push_back({Event::What::GunShot, ship.id, 0, from.at, from.at, from.way, static_cast<float>(fit.gun), static_cast<uint8_t>(i)});
}

// book-begin: guns
void guns_fire(World& world, Ship& ship, const ShipInput& input, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    if (ship.heat <= 0.5f) ship.overheated = false;
    if (ship.dry && ship.store >= kStoreAgain) ship.dry = false;
    const uint8_t pressed = static_cast<uint8_t>((input.first ? group_bit(input.set, 0) : 0) | (input.second ? group_bit(input.set, 1) : 0));
    const bool locked = ship.armed >= 1, lasers = works(ship, parts_of(tuning, ship), PartKind::Laser) > 0;
    bool busy = false;
    float cold_after = 0;
    for (size_t i = 0; i < kMostGuns; ++i) {                    // first those that shine, so that whatever shoots finds their heat there
        const GunFit& fit = ship.arms.guns[i];
        if (fit.gun == Gun::None || !shines(fit.gun)) continue;
        cold_after = std::max(cold_after, laser_numbers(tuning, fit.gun).cold_after);
        busy |= shines_on(world, ship, i, (fit.groups & pressed) && locked && lasers, rocks, tuning, events);
    }
    if (!busy) ship.heat = std::max(0.0f, ship.heat - kDt * power_does(ship, power::kCools) / (cold_after > 0 ? cold_after : tuning.laser.cold_after));
    for (size_t i = 0; i < kMostGuns; ++i) {
        const GunFit& fit = ship.arms.guns[i];
        if (fit.gun == Gun::None || shines(fit.gun)) continue;
        ship.guns[i].wait = std::max(0.0f, ship.guns[i].wait - kDt);
        if (!locked) ship.guns[i].charge = 0;
        else if ((fit.groups & pressed) || ship.guns[i].charge > 0) shoots(world, ship, i, fit.groups & pressed, tuning, events);
    }
    const ShipNumbers& n = numbers_of(tuning, ship);
    ship.store = std::min(1.0f, ship.store + kDt * n.store_back / n.store * power_does(ship, power::kFills) * ship.fitted.fills);
}
// book-end: guns

void missile_looks(const World& world, Ship& ship, const RockGrid& rocks, const Tuning& tuning)
{
    const uint32_t whom = ship.missiles > 0 && ship.armed >= 1 && works(ship, parts_of(tuning, ship), PartKind::Sensors) > 0 ? aimed_at(world, ship) : 0;
    const Ship* target = world_find(world, whom);
    bool sees = false;
    if (target) {
        const glm::dvec3 off = target->place - ship.place;
        const double distance = glm::length(off);
        sees = distance < static_cast<double>(missile_of(tuning, ship).range) && distance > 1 && ray_to_rock(rocks, ship.place, off / distance, static_cast<float>(distance)) >= static_cast<float>(distance);
    }
    if (!sees) ship.lock_on = 0, ship.lock = 0;
    else if (whom != ship.lock_on) ship.lock_on = whom, ship.lock = 0;
    else ship.lock = std::min(ship.lock + kDt * power_does(ship, power::kLocks), missile_of(tuning, ship).lock);
}

void triggers(World& world, const std::span<const ShipInput> inputs, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    for (size_t i = 0; i < world.ships.size(); ++i) {
        Ship& ship = world.ships[i];
        const ShipInput& input = inputs[i];
        const ShipNumbers& n = numbers_of(tuning, ship);
        ship.aim = input.aim;
        ship.steady = std::max(0.0f, ship.steady - kDt);
        const glm::dvec3 aim = aim_of(ship), muzzle = ship.place + aim * (0.5 * static_cast<double>(n.length));
        for (float* wait : {&ship.missile_wait, &ship.flare_wait}) *wait = std::max(0.0f, *wait - kDt);
        mounts_step(ship, input.armed, tuning, events);
        ship.glow = input.glows ? std::min(ship.glow + kDt, 5.0f) : std::max(0.0f, ship.glow - 3 * kDt);
        guns_aim(ship, world.step, tuning);
        guns_fire(world, ship, input, rocks, tuning, events);
        missile_looks(world, ship, rocks, tuning);
        const MissileNumbers& rack = missile_of(tuning, ship);
        if (input.missile && ship.missile_wait <= 0 && ship.missiles > 0 && ship.lock_on && ship.lock >= rack.lock) {
            --ship.missiles;
            ship.missile_wait = rack.every, ship.lock = 0;
            const double least = std::max(100.0, glm::dot(ship.speed, aim) + 50);        // away from its ship, however fast that is
            const int many = static_cast<int>(rack.salvo);
            for (int k = 0; k < many; ++k) {
                // Of several each leaves another way, and they come together again at the target.
                const double turn = 6.283185307179586 * (k + 0.5) / many;
                const glm::dvec3 way = many == 1 ? aim : glm::normalize(aim + 0.32 * (ship.facing * glm::dvec3(std::cos(turn), std::sin(turn), 0)));
                // Ours come out of the pods below the wings (kPod in src/scenes/space/mounts.cpp), once left, once right.
                const glm::dvec3 from = ship.kind == ShipKind::Harrier ? ship.place + ship.facing * glm::dvec3((ship.missiles + k) % 2 ? 6.7 : -6.7, -3.75, 6.1) : ship.kind == ShipKind::Shrike ? ship.place + ship.facing * glm::dvec3((ship.missiles + k) % 2 ? 4.15 : -4.15, -2.1, -5.4) : ship.kind == ShipKind::Gyrfalcon ? ship.place + ship.facing * glm::dvec3((ship.missiles + k) % 2 ? 0.3 : -0.3, -2.4, 1.0) : ship.kind == ShipKind::Buzzard ? ship.place + ship.facing * glm::dvec3((ship.missiles + k) % 2 ? 9.96 : -9.96, -1.6, 4.9) : ship.kind == ShipKind::Bulwark ? ship.place + ship.facing * glm::dvec3(-5.8, 3.9, -2.5) : is_fighter(ship.kind) ? ship.place + ship.facing * glm::dvec3((ship.missiles + k) % 2 ? 3.9 : -3.9, -1.5, 0.5) : muzzle;
                world.missiles.push_back({world.next_id++, ship.id, ship.side, ship.lock_on, from, way * least, rack.left, (is_fighter(ship.kind) || ship.kind == ShipKind::Harrier || ship.kind == ShipKind::Shrike || ship.kind == ShipKind::Gyrfalcon || ship.kind == ShipKind::Buzzard || ship.kind == ShipKind::Petrel) && ship.side == 0, ship.arms.missile});
            }
            tell(events, Event::What::MissileAway, ship.id, ship.lock_on, muzzle, muzzle, aim, ship.arms.missile);
        }
        if (input.flare && ship.flare_wait <= 0 && ship.flares > 0) {
            --ship.flares;
            ship.flare_wait = tuning.flare.every;
            const Flare flare = {world.next_id++, ship.id, ship.place, ship.speed * 0.5 + ship.facing * glm::dvec3(0, -40, 0), tuning.flare.left};
            world.flares.push_back(flare);
            tell(events, Event::What::FlareOut, ship.id, 0, flare.place, flare.place);
            for (Ship& other : world.ships)              // whoever aims at him with guns that aim for themselves
                if (other.side != ship.side && glm::distance(other.place, ship.place) < static_cast<double>(tuning.dazzle.reach) && aimed_at(world, other) == ship.id) other.dazzled = tuning.dazzle.lasts;
            for (Missile& m : world.missiles)
                if (m.target == ship.id && glm::length(m.place - ship.place) < static_cast<double>(tuning.flare.reach)) {
                    uint64_t luck = flare.id * 0x9e3779b97f4a7c15ull ^ m.id;
                    const float fooled = m.kind == Arms::Swarm ? tuning.swarm.fighter_fooled : m.kind == Arms::Torpedo ? tuning.torpedo.fighter_fooled : m.fighters ? tuning.missile.fighter_fooled : 1.0f;
                    if (fooled >= 1 || chance_share(luck) < static_cast<double>(fooled)) m.target = flare.id;
                }
        }
    }
}

void shields_come_back(World& world, const Tuning& tuning, std::vector<Event>& events)
{
    for (Ship& ship : world.ships) {
        ship.unhurt = std::min(ship.unhurt + kDt, 1000.0f);
        parts_step(ship, parts_of(tuning, ship), events);
        if (ship.fitted.coils > 0 && ship.shield > 0 && ship.shield < 1 && ship.unhurt > 3) ship.shield = std::min(1.0f, ship.shield + ship.fitted.coils * kDt);
        const float back = weakened(numbers_of(tuning, ship), ship, parts_of(tuning, ship)).shield_back;
        if (ship.unhurt < tuning.shield_after / power_does(ship, power::kSooner) || ship.shield >= 1 || !(back > 0)) continue;
        if (ship.shield <= 0) tell(events, Event::What::ShieldBack, ship.id, 0, ship.place, ship.place);
        ship.shield = std::min(1.0f, ship.shield + back * kDt);
    }
}

}   // namespace

const LaserNumbers& laser_numbers(const Tuning& t, Gun gun) { return gun == Gun::Pulse ? t.pulse : gun == Gun::Lance ? t.lance : t.laser; }
const GunNumbers& shell_numbers(const Tuning& t, Gun gun) { return gun == Gun::Scatter ? t.scatter : gun == Gun::Rail ? t.rail : gun == Gun::Bow ? t.bow_gun : t.gun; }
const GunNumbers& shells_of(const Tuning& t, const Ship& s) { return shell_numbers(t, first_gun(s.arms, false)); }
const LaserNumbers& light_of(const Tuning& t, const Ship& s) { return laser_numbers(t, first_gun(s.arms, true)); }
float gun_strength(const Tuning& t, const GunFit& fit) { return by_size(t.size.points, fit.size) * (fit.fixed ? t.fixed.points : 1); }
const MissileNumbers& missile_of(const Tuning& t, const Ship& s) { return s.arms.missile == Arms::Swarm ? t.swarm : s.arms.missile == Arms::Torpedo ? t.torpedo : t.missile; }
uint32_t missiles_full(const Tuning& t, const Ship& s, int racks)
{
    if (!has_racks(s.kind)) return 0;
    const MissileNumbers& n = missile_of(t, s);
    return static_cast<uint32_t>(n.carry > 0 && s.kind != ShipKind::Petrel ? n.carry : t.ships[static_cast<size_t>(s.kind)].missiles) + static_cast<uint32_t>(n.rack) * static_cast<uint32_t>(s.kind == ShipKind::Petrel ? 0 : std::max(racks, 0));
}

// book-begin: snap
float fixed_snap(const World& world, const Ship& ship, size_t gun, const Tuning& tuning, glm::dvec3* way)
{
    const Gun kind = ship.arms.guns[gun].gun;
    if (kind == Gun::None) return 0;
    const bool light = shines(kind);
    const double speed = light ? 0 : static_cast<double>(shell_numbers(tuning, kind).speed), reach = light ? static_cast<double>(laser_numbers(tuning, kind).range) : gun_reach(shell_numbers(tuning, kind));
    const double all = glm::radians(static_cast<double>(tuning.fixed.snaps_all)), none = glm::radians(static_cast<double>(tuning.fixed.snaps_none));
    const std::vector<GunMount>& mounts = tuning.hulls.guns[static_cast<size_t>(ship.kind)];
    const glm::dvec3 from = ship.place + ship.facing * (gun < mounts.size() ? glm::dvec3(mounts[gun].place) : glm::dvec3(0)), looks = ship.facing * glm::dvec3(ship.guns[gun].aim);
    double closest = none;
    for (const Ship& other : world.ships) {
        if (other.side == ship.side || on_rails(other.kind) || giant(other.kind) || glm::distance(other.place, ship.place) > reach) continue;
        const glm::dvec3 meets = light ? other.place : lead_place(ship, other, speed);
        if (const double off = std::min(radians_between(looks, meets - ship.place), radians_between(nose_of(ship), meets - ship.place)); off < closest) {
            closest = off;
            if (way) *way = glm::normalize(meets - from);
        }
    }
    return closest >= none ? 0.0f : static_cast<float>(1 - glm::smoothstep(all, std::max(none, all + 1e-6), closest));
}
// book-end: snap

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
        if (other.side == ship.side || other.id == ship.id || on_rails(other.kind) || hidden(other)) continue;       // nobody aims at a freighter by mistake
        const glm::dvec3 off = other.place - ship.place;
        if (radians_between(nose, off) > glm::radians(static_cast<double>(kAimCone))) continue;
        if (const double angle = radians_between(aim, off); angle < nearest) nearest = angle, whom = other.id;
    }
    return whom;
}

// book-begin: mounts
void mounts_step(Ship& ship, bool out, const Tuning& tuning, std::vector<Event>& events)
{
    if (!puts_away(ship.kind)) return;
    const float before = ship.armed, goal = out ? 1.0f : 0.0f;
    if (before == goal) return;
    ship.armed = out ? std::min(1.0f, before + kDt / tuning.mount.out) : std::max(0.0f, before - kDt / tuning.mount.in);
    if (before == 1 - goal) tell(events, Event::What::WeaponsMove, ship.id, 0, ship.place, ship.place, {}, goal);
    if (ship.armed == goal) tell(events, Event::What::WeaponsLock, ship.id, 0, ship.place, ship.place, {}, goal);
}
// book-end: mounts

// book-begin: splinters
void splinters_fly(World& world, const Ship& ship, double from, double to, const Tuning& tuning, std::vector<Event>& events)
{
    for (Missile& m : world.missiles) {
        if (m.side == ship.side || glm::distance(m.place, ship.place) > to) continue;
        m.left = 0;
        tell(events, Event::What::Explosion, m.ship, 0, m.place, m.place, {}, 6);
    }
    std::erase_if(world.missiles, [](const Missile& m) { return m.left <= 0; });
    for (Ship& other : world.ships) {
        if (other.side == ship.side || other.side == kNobodys || !flies(other.kind) || capital(other.kind) || other.hull <= 0 || other.comes > 0) continue;
        const glm::dvec3 off = other.place - ship.place;
        const double away = glm::length(off);
        if (away <= from || away > to || away > static_cast<double>(tuning.splinters_ships)) continue;
        const glm::dvec3 way = off / away, at = other.place - way * (0.4 * static_cast<double>(numbers_of(tuning, other).length));
        const glm::dquat back = glm::inverse(stands(other));
        const glm::dvec3 own = back * (at - other.place);
        hurt({&other, 1, at, -way, own, own, back * way}, ship.id, tuning.splinters_points, {1, 1, 0.5f, 3}, at, tuning, events);
    }
}
// book-end: splinters

void weapons_step(World& world, std::span<const Before> before, std::span<const ShipInput> inputs, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    shots_go_on(world, before, rocks, tuning, events);
    missiles_go_on(world, before, rocks, tuning, events);
    rest_goes_on(world), wrecks_step(world, rocks, tuning, events);
    triggers(world, inputs, rocks, tuning, events);
    shields_come_back(world, tuning, events);
}

void lost_step(World& world, const Tuning& tuning, std::vector<Event>& events)
{
    std::vector<uint32_t> gone;
    for (Ship& ship : world.ships) if (ship.spared) ship.hull = std::max(ship.hull, kSparedAt);
    // book-begin: breaks-up
    // A large ship does not burst at once: for some seconds one thing in it after the other does.
    for (Ship& ship : world.ships) {
        if (!capital(ship.kind) || (ship.hull > 0 && ship.dying <= 0)) continue;
        const float before = ship.dying > 0 ? ship.dying : dies_for(ship.kind);
        ship.dying = (ship.cut ? std::min(before, 0.22f) : before) - kDt, ship.shield = 0, ship.hull = ship.dying > 0 ? 1e-3f : 0.0f;
        constexpr float kEvery = 0.45f;
        const HullShape* shape = tuning.hulls.of[static_cast<size_t>(ship.kind)].get();
        if (ship.cut || ship.dying <= 0 || std::floor(before / kEvery) == std::floor(ship.dying / kEvery) || !shape || shape->balls.empty()) continue;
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
        const Ship* const on = ship.rides ? world_find(world, ship.rides) : nullptr;
        const bool cut = ship.cut || (on && on->cut);           // by a great beam: a clean cut, and nothing that hides it
        if (capital(ship.kind) && !cut) tell(events, Event::What::Explosion, ship.id, ship.hurt_by, ship.place, ship.place, {}, 0.7f * length);
        tell(events, Event::What::ShipGone, ship.id, ship.hurt_by, ship.place, ship.place, {}, length);
        // book-begin: big-pieces
        if (cut) {
            if (ship.cut) ship_cut(world, ship, events);
            continue;
        }
        if (capital(ship.kind)) {
            const glm::dmat3 turned = glm::mat3_cast(stands(ship));
            for (int i = 0; i < kBigPieces; ++i) {
                const glm::dvec3 off = big_piece(i, ship.kind), any = chance_ball(world.chance);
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
        ship_ends(world, ship, tuning, events);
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
