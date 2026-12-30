// From Kestrel to the mine and back, with a wingman, by the rules alone.
#include "check.h"
#include "game/journey.h"

#include <cmath>

namespace {

Tuning g_tuning;
System g_system;

ShipInput towards(const Ship& ship, const glm::dvec3& way)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * glm::normalize(way);
    ShipInput in;
    in.turn = {static_cast<float>(std::clamp(to.y * 6, -1.0, 1.0)), static_cast<float>(std::clamp(-to.x * 6, -1.0, 1.0)), 0};
    if (to.z > 0) in.turn.y = to.x > 0 ? -1.0f : 1.0f;
    return in;
}

void there_and_back()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    j.caught = 0;
    std::vector<Event> events;
    double worst_wing = 0;
    size_t goal = 1;
    int trips = 0, changes = 0;
    const auto me = [&]() -> const Ship& { return *world_find(j.fight.world, j.fight.player); };
    for (int step = 0; step < 400 * 120 && trips < 2; ++step) {
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{}), ++changes;
        j.drive.goal = goal;
        const glm::dvec3 off = g_system.places[goal].place - me().place;
        ShipInput in = towards(me(), off);
        in.boost = j.drive.state != Drive::State::On && glm::length(off) > 1e6;
        const bool ahead = glm::dot(nose_of(me()), glm::normalize(off)) > 0.99;
        const DriveSays says = journey_step(j, in, j.drive.state == Drive::State::Off && ahead && glm::length(off) > 1e6 && step % 60 == 0, events);
        CHECK(std::isfinite(glm::length(me().place)), "it is somewhere");
        if (const Ship* wing = world_find(j.fight.world, j.wingman); wing && j.drive.on_for > 5) worst_wing = std::max(worst_wing, glm::distance(wing->place, me().place));
        if (says == DriveSays::Arrives) ++trips, goal = 1 - goal;
    }
    std::printf("%d trips in %.0f s, the wingman at most %.0f m away on the way; what stands around changed %d times\n", trips, static_cast<double>(j.fight.world.step) * kStep, worst_wing, changes);
    CHECK(trips == 2 && j.here == size_t{0} && j.fight.grid.station, "there and back, and the station is there");
    CHECK(j.wingman != 0 && worst_wing < 60, "not alone");
    CHECK(changes >= 4 && changes <= 5, "each place comes and goes once");
}

// His weapons stay in the hull while something else moves the ship, also if his hand holds on to the wish.
void weapons_in()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    j.caught = 0;
    std::vector<Event> events;
    ShipInput in;
    in.armed = true;
    const auto armed = [&](uint32_t id) { return world_find(j.fight.world, id)->armed; };
    for (int i = 0; i < 240; ++i) (void)journey_step(j, in, false, events);
    CHECK(armed(j.fight.player) == 1 && armed(j.wingman) == 0 && !weapons_held(j), "in peace the wingman keeps his in the hull");
    j.drive.goal = 1;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.place = g_system.places[0].place + glm::normalize(g_system.places[1].place - g_system.places[0].place) * 9000.0;
    me.facing = glm::quatLookAt(glm::normalize(g_system.places[1].place - me.place), glm::dvec3(0, 1, 0));
    events.clear();
    CHECK(journey_step(j, in, true, events) == DriveSays::Loads && weapons_held(j), "the drive loads");
    for (int i = 0; i < static_cast<int>(1.2f * g_tuning.mount.in / static_cast<float>(kStep)); ++i) (void)journey_step(j, in, false, events);
    CHECK(armed(j.fight.player) == 0 && j.drive.state == Drive::State::Loads, "they go in while it does");
    for (int i = 0; i < 120 * 8; ++i) (void)journey_step(j, in, false, events);
    CHECK(j.drive.state == Drive::State::On && armed(j.fight.player) == 0 && weapons_held(j), "and stay there");
    int told = 0;
    for (const Event& e : events) told += e.what == Event::What::WeaponsLock && e.ship == j.fight.player;
    CHECK(told == 1, "told %d times", told);
}

// Philipp, 2026-12-29: he wanted to help somebody a few kilometres away, used the fast drive for it, "and when I exited cruise mode they were all gone". Around a place everything goes on.
void stays()
{
    int began = 0, helped = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, false);
        journey_at(j, 0, place_things(g_system, 0, seed));
        j.raid.next = 0.1, j.ambush.state = Ambush::State::None;
        std::vector<Event> events;
        const auto step = [&](const ShipInput& in, bool pressed) { events.clear(); return journey_step(j, in, pressed, events); };
        const auto me = [&]() -> Ship& { return *world_find(j.fight.world, j.fight.player); };
        me().place = g_system.places[0].place + glm::dvec3(2500, 900, 4200), me().speed = {}, me().throttle = 0, j.carried = {.not_again = 1e9};
        for (int i = 0; i < 120 * 90 && fight_enemies(j.fight) == 0; ++i) (void)step({}, false);
        const uint32_t prey = j.raid.ship;
        if (fight_enemies(j.fight) == 0 || !world_find(j.fight.world, prey)) continue;
        ++began;
        const int enemies = fight_enemies(j.fight);
        // From nine kilometres away, with his nose at them.
        const auto at = [&] { const Ship* p = world_find(j.fight.world, prey); return p ? p->place : glm::dvec3(0); };
        glm::dvec3 off = glm::normalize(at() - g_system.places[0].place + glm::dvec3(1, 0, 0));
        me().place = at() + off * 9000.0, me().speed = {}, me().unhurt = 100;
        me().facing = glm::quatLookAt(-off, std::abs(off.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0));
        CHECK(step({}, true) == DriveSays::Loads, "the drive loads");
        bool flew = false, let_go = false;
        double seconds = 0, nearest = 1e9, fastest = 0;
        for (int i = 0; i < 120 * 40 && !let_go && world_find(j.fight.world, prey); ++i) {
            ShipInput in = towards(me(), at() - me().place);
            in.turn *= 0.09f;                               // a quiet hand: the drive holds the course
            if (!flew) me().facing = glm::quatLookAt(glm::normalize(at() - me().place), glm::dvec3(0, 1, 0));
            const DriveSays says = step(in, false);
            flew |= j.drive.state == Drive::State::On, seconds += flew ? kStep : 0;
            let_go = flew && j.drive.state == Drive::State::Off;
            nearest = glm::distance(me().place, at()), fastest = std::max(fastest, j.drive.speed);
            CHECK(says != DriveSays::Arrives, "it is no place");
        }
        if (!world_find(j.fight.world, prey)) { std::printf("  seed %llu: too late after %.1f s, %.0f m\n", static_cast<unsigned long long>(seed), seconds, nearest); continue; }
        CHECK(let_go && nearest > 900 && nearest < 2600, "seed %llu: it lets go %.0f m from them", static_cast<unsigned long long>(seed), nearest);
        CHECK(j.raid.state == Raid::State::On && fight_enemies(j.fight) >= 1 && fight_enemies(j.fight) <= enemies, "seed %llu: %d raiders of %d are there, and he whom they attack", static_cast<unsigned long long>(seed), fight_enemies(j.fight), enemies);
        CHECK(fastest <= kCruiseMost && fastest > 1000, "%.0f m/s", fastest);
        CHECK(seconds < 12, "it takes %.0f s", seconds);
        ++helped;

        // Far away the trip begins, and it is left behind.
        me().unhurt = 100, me().facing = glm::quatLookAt(off, std::abs(off.y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0)), me().spin = {};
        j.caught = 0, j.holds_drive = true, (void)step({}, true);
        bool with_him = false;
        for (int i = 0; i < 120 * 60 && j.raid.state != Raid::State::None; ++i) {
            with_him |= j.drive.state == Drive::State::On && glm::distance(me().place, g_system.places[0].place) > 1e5;
            (void)step({}, false);
            if (glm::distance(me().place, g_system.places[0].place) > 1.1 * kLeftBehind) break;
        }
        CHECK(with_him || j.raid.state == Raid::State::None, "a hundred kilometres away they still fight");
        for (int i = 0; i < 120 && j.drive.state == Drive::State::On; ++i) (void)step({}, false);
        if (glm::distance(me().place, g_system.places[0].place) > kLeftBehind) CHECK(fight_enemies(j.fight) == 0, "far away it is left behind");
    }
    std::printf("raids: %d began, %d times he was there in time with the fast drive\n", began, helped);
    CHECK(began >= 4 && helped >= 3, "too few to say anything");
}

// A tap: a cruise with an end to its speed; another tap: out. Holding it: the whole drive, from the start or later on.
void tap_or_hold()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.caught = 0;
    std::vector<Event> events;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    j.wingman = 0;
    me.place = g_system.places[0].place + glm::normalize(g_system.places[1].place - g_system.places[0].place) * 60000.0;
    me.facing = glm::quatLookAt(glm::normalize(g_system.places[1].place - me.place), glm::dvec3(0, 1, 0)), j.drive.goal = 1;
    const auto run = [&](double seconds, bool holds) { DriveSays said = DriveSays::Nothing; j.holds_drive = holds; for (int i = 0; i < static_cast<int>(seconds / kStep); ++i) if (const DriveSays s = journey_step(j, {}, false, events); s != DriveSays::Nothing) said = s; return said; };
    const auto press = [&] { j.holds_drive = true; return journey_step(j, {}, true, events); };
    CHECK(press() == DriveSays::Loads, "it loads");
    run(0.2, true), run(12, false);
    CHECK(j.drive.state == Drive::State::On && j.drive.cruise && std::abs(j.drive.speed - kCruiseMost) < 1, "a cruise: %.0f m/s", j.drive.speed);
    press(), run(0.2, true);
    CHECK(j.drive.state == Drive::State::On, "he may still want the whole of it");
    CHECK(run(0.1, false) == DriveSays::LetsGo && j.drive.state == Drive::State::Off, "a tap ends it");
    press(), run(0.2, true), run(8, false), press();
    const double before = j.drive.speed;
    CHECK(run(0.6, true) == DriveSays::Whole && j.drive.state == Drive::State::On && !j.drive.cruise && j.drive.speed >= before, "held: the whole drive, without a break");
    run(4, false);
    CHECK(j.drive.speed > 3 * kCruiseMost, "%.0f m/s", j.drive.speed);
    CHECK(press() == DriveSays::LetsGo && j.drive.state == Drive::State::Off, "and out of that at once");
}

// From one small station to another: with his own drive, slow beside both of them, and along the highway. Neither is so much quicker that nobody would take the other.
void ways_between()
{
    const Journey first = journey_begin(3, g_system, g_tuning, false);
    double own = 0, public_ = 0, most = 0;
    int trips = 0;
    Journey j = first;
    j.caught = 0, j.wingman = 0;
    journey_at(j, 0, place_things(g_system, 0, 3));
    std::vector<Event> events;
    const auto step = [&](const ShipInput& in, bool pressed) { events.clear(); return journey_step(j, in, pressed, events); };
    const auto me = [&]() -> Ship& { return *world_find(j.fight.world, j.fight.player); };
    (void)step({}, false);
    const std::vector<Post> posts = j.traffic.life->posts;
    const glm::dvec3 middle = g_system.places[0].place;
    for (size_t a = 1; a < posts.size(); ++a) {
        const Post& from = posts[a];
        if (from.keeps_away <= 0) continue;
        CHECK(speed_limit(j, [&] { Ship s = me(); s.place = middle + from.at + glm::dvec3(from.keeps_away + 700, 0, 0); return s; }()) == kLimitSpeed, "%s: a crawl beside it", from.name.c_str());
        const Post* to = nullptr;
        for (const Post& p : posts) if (&p != &from && p.keeps_away > 0 && p.kind != Post::Kind::Port && glm::distance(p.at, from.at) > 9000 && (!to || glm::distance(p.at, from.at) < glm::distance(to->at, from.at))) to = &p;
        if (!to) continue;
        const glm::dvec3 way = glm::normalize(to->at - from.at);
        Ship& s = me();
        s.place = middle + from.at + way * (from.keeps_away + 1300.0), s.speed = {}, s.throttle = 0, s.facing = glm::quatLookAt(way, glm::dvec3(0, 1, 0)), s.unhurt = 100, j.carried = {.not_again = 1e9}, j.drive = {}, j.raid.next = 1e9;
        if (step({}, true) != DriveSays::Loads) continue;
        double seconds = 0, fastest = 0;
        for (; seconds < 90 && (j.drive.state != Drive::State::Off); seconds += kStep) {
            ShipInput in = towards(me(), middle + to->at - me().place);
            in.turn *= 0.09f;
            (void)step(in, false);
            fastest = std::max(fastest, j.drive.speed);
            if (j.drive.state == Drive::State::On) CHECK(j.drive.speed <= std::max(speed_limit(j, me()), kComesOutWith) * 1.05, "%.0f m/s where %.0f are allowed", j.drive.speed, speed_limit(j, me()));
        }
        CHECK(glm::distance(me().place, middle + to->at) < to->keeps_away + 1500, "%s to %s: it lets go %.0f m away", from.name.c_str(), to->name.c_str(), glm::distance(me().place, middle + to->at));
        // The same way along the highway, from the nearest place of it to the nearest one there.
        const Highway& h = j.traffic.life->highway;
        double best = 1e9;
        for (int t = 0; t < 2; ++t) {
            const Tube& tube = h.tubes[static_cast<size_t>(t)];
            const TubeNear in = tube_near(tube, from.at), out = tube_near(tube, to->at);
            Carried c{.tube = t, .along = in.along, .speed = 180};
            Ship rider = me();
            double took = 0, gone = 0, long_ = std::fmod(out.along - in.along + tube.length(), tube.length());
            for (; gone < long_ - 1100 && took < 200; took += kStep) {
                double near = 1e300;
                for (const Post& p : posts) if (p.keeps_away > 0) near = std::min(near, glm::distance(middle + p.at, rider.place) - p.keeps_away);
                (void)tube_step(c, h, middle, rider, {}, near);
                gone += c.speed * kStep;
            }
            best = std::min(best, took);
        }
        own += seconds, public_ += best, most = std::max(most, fastest), ++trips;
    }
    std::printf("%d ways between small stations: %.1f s with his own drive (at most %.0f m/s), %.1f s along the highway\n", trips, own / trips, most, public_ / trips);
    CHECK(trips >= 5 && most > 5000 && public_ < 1.4 * own && own < 2.5 * public_, "one of them is useless");

    // Nobody puts up signs at a raiders' nest.
    for (const Place& p : g_system.places) {
        Ship s = me();
        s.place = p.place + glm::dvec3(0, 1400, 0);
        CHECK((speed_limit(j, s) < 1000) == (p.held && !p.raiders), "%s: %.0f m/s", p.name.c_str(), speed_limit(j, s));
    }
}

// What a trip costs, and what happens without any fuel.
void fuel()
{
    double seconds[2] = {}, cost = 0;
    for (const bool empty : {false, true}) {
        Journey j = journey_begin(3, g_system, g_tuning, false);
        j.holds_drive = true, j.caught = 0, j.drive.goal = 1;
        if (empty) j.purse.fuel = 0;
        std::vector<Event> events;
        Ship& me = *world_find(j.fight.world, j.fight.player);
        me.place = g_system.places[0].place + glm::normalize(g_system.places[1].place - g_system.places[0].place) * 9000.0;
        me.facing = glm::quatLookAt(glm::normalize(g_system.places[1].place - me.place), glm::dvec3(0, 1, 0));
        const double before = j.purse.fuel;
        (void)journey_step(j, {}, true, events);
        DriveSays says = DriveSays::Nothing;
        double& t = seconds[empty];
        for (; t < 400 && says != DriveSays::Arrives; t += kStep) says = journey_step(j, {}, false, events);
        CHECK(says == DriveSays::Arrives, "he gets there, with fuel or without");
        if (!empty) cost = before - j.purse.fuel;
        CHECK(j.purse.fuel >= 0 && (empty || cost > 0.3), "%.2f t burnt", cost);
        CHECK(j.drive.weak == empty, "and knows it");
    }
    std::printf("to Pellworm: %.0f s and %.2f t of fuel, or %.0f s without any\n", seconds[0], cost, seconds[1]);
    CHECK(tank_room({}) / cost > 3.5 && tank_room({}) / cost < 7, "a tank is good for %.1f trips", tank_room({}) / cost);
    CHECK(seconds[1] > 1.5 * seconds[0] && seconds[1] < 3 * seconds[0], "slower, but no punishment");
}

void repairs()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    std::vector<Event> events;
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.hull = 0.2f, me.missiles = 0, me.unhurt = 100;
    for (int i = 0; i < 240; ++i) (void)journey_step(j, {}, false, events);
    CHECK(world_find(j.fight.world, j.fight.player)->hull == 0.2f, "nobody repairs anything three kilometres away");
    world_find(j.fight.world, j.fight.player)->place = g_system.places[0].place + glm::dvec3(0, 900, 0);
    for (int i = 0; i < 120 * 10; ++i) (void)journey_step(j, {}, false, events);
    CHECK(world_find(j.fight.world, j.fight.player)->hull == 1 && world_find(j.fight.world, j.fight.player)->missiles == static_cast<uint32_t>(g_tuning.ships[static_cast<size_t>(ShipKind::Sparrow)].missiles), "beside a station all of it comes back");
}

void things()
{
    const RockGrid a = place_things(g_system, 1, 1), b = place_things(g_system, 1, 1);
    CHECK(a.rocks == b.rocks && a.rocks.size() > 500, "a place is always the same: %zu rocks", a.rocks.size());
    for (const Rock& r : a.rocks) CHECK(glm::distance(r.place, g_system.places[1].place) > 1150, "room in its middle");
    CHECK(a.station && a.station->shape && a.station->place == g_system.places[1].place && a.station->file == "mine", "the mine stands there");
    const RockGrid yard = place_things(g_system, 2, 7);
    CHECK(yard.rocks.empty() && yard.station && yard.station->shape && yard.station->file == "shipyard", "nobody leaves rocks where ships are built");
    const size_t field = place_things(g_system, 0, 1).rocks.size();
    CHECK(field > 4600 && field < 5000, "Kestrel has the field it had, but for the lane, the highway and the ways of patrols: %zu", field);
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    there_and_back();
    weapons_in();
    tap_or_hold();
    stays();
    ways_between();
    fuel();
    repairs();
    things();
    return all_checked("journey");
}
