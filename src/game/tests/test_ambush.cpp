// Caught on the way: the struggle by hands of several kinds, what follows if it is lost, and the fights after it.
#include "check.h"
#include "game/journey.h"
#include "game/sim/flight.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <deque>

namespace {

Tuning g_tuning;
System g_system;

ShipInput towards(const Ship& ship, const glm::dvec3& way, double strong = 6)
{
    const glm::dvec3 to = glm::inverse(ship.facing) * glm::normalize(way);
    ShipInput in;
    in.turn = {static_cast<float>(std::clamp(to.y * strong, -1.0, 1.0)), static_cast<float>(std::clamp(-to.x * strong, -1.0, 1.0)), 0};
    if (to.z > 0) in.turn.y = to.x > 0 ? -1.0f : 1.0f;
    return in;
}

// A hand that sees everything a little late and steers at what it saw. late < 0: it does nothing.
struct Struggle {
    bool free = false;
    double seconds = 0;
};
Struggle struggle(uint64_t seed, double late, double strong, double pulls)
{
    Ship ship;
    Pull pull = pull_begin(ship, seed, pulls);
    std::deque<glm::dvec3> seen;
    for (int i = 0; i < 120 * 60; ++i) {
        seen.push_back(glm::inverse(ship.facing) * pull.to);
        if (seen.size() > static_cast<size_t>(std::max(late, 0.0) * 120) + 1) seen.pop_front();
        ShipInput in;
        if (late >= 0) in.turn = {static_cast<float>(std::clamp(seen.front().y * strong, -1.0, 1.0)), static_cast<float>(std::clamp(-seen.front().x * strong, -1.0, 1.0)), 0};
        in.turn *= 0.5f;                // as in the drive
        flight_step(ship, in, g_tuning.ships[0]);
        if (const PullEnds ends = pull_step(pull, ship); ends != PullEnds::NotYet) return {ends == PullEnds::Free, pull.since};
    }
    return {false, 1e9};
}

void hands()
{
    const auto tries = [](double late, double strong, double pulls) {
        uint64_t chance = 9;
        int free = 0;
        double all = 0, longest = 0;
        for (uint64_t seed = 1; seed <= 300; ++seed) {
            const Struggle s = struggle(seed * 7919, late, strong, pulls * chance_in(chance, 0.92, 1.08));
            free += s.free, all += s.seconds, longest = std::max(longest, s.seconds);
        }
        std::printf("against %.2f a hand that is %.2f s late and steers by %.1f: free in %d of 300, %.1f s on average, %.1f at most\n", pulls, late, strong, free, all / 300, longest);
        CHECK(longest < 40, "somebody hangs between them for %f s", longest);
        return free;
    };
    // 2.2: whoever only points at the ring. 3: whoever has noticed that one has to pull harder than that.
    const double novices = kPullsBy[0], veterans = kPullsBy[1], aces = kPullsBy[2];
    CHECK(tries(-1, 0, novices) == 0, "whoever does nothing gets away");
    const int pointed = tries(0.30, 2.2, novices), steady = tries(0.30, 3, novices), good = tries(0.22, 4, novices);
    CHECK(pointed < 100 && steady > 150 && good > 290, "novices are beaten by whoever pulls against them");
    const int steady_veterans = tries(0.30, 3, veterans), good_veterans = tries(0.22, 4, veterans);
    CHECK(steady_veterans < 60 && good_veterans > 170 && good_veterans < 290, "veterans by a good hand, as a rule");
    const int good_aces = tries(0.22, 4, aces), best_aces = tries(0.18, 5.5, aces);
    CHECK(good_aces < 130 && best_aces > 200, "aces by the best");
}

void begins_the_same_again()
{
    Ship a, b;
    Pull p = pull_begin(a, 5, 1.2), q = pull_begin(b, 5, 1.2);
    for (int i = 0; i < 300; ++i) (void)pull_step(p, a), (void)pull_step(q, b);
    CHECK(p == q && a == b, "the same chance is another struggle");
}

// A trip on which raiders come for certain. What the pilot does in the pull: nothing, struggle, or let go.
enum class Does { Nothing, Struggles, LetsGo };
void trip(Does does)
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    j.caught = 1;
    j.drive.goal = 1;
    std::vector<Event> events;
    bool hunted = false, pulled = false, clear = false, away = false, torn = false, dropped = false;
    double at = 0, tumbled = 0, shield = 1, fastest_spin = 0;
    double nearest = 1e9;               // of a raider, while nothing answers
    int arrivals = 0;
    glm::dquat last = {1, 0, 0, 0};
    for (int step = 0; step < 120 * 90; ++step) {
        const Ship* me = world_find(j.fight.world, j.fight.player);
        if (!me) break;
        if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
        me = world_find(j.fight.world, j.fight.player);
        const glm::dvec3 off = g_system.places[1].place - me->place;
        const bool pulls = j.ambush.state == Ambush::State::Pulls;
        if (j.said == AmbushSays::Hunted) j.ambush.rank = Ambush::Rank::Novices;
        ShipInput in = towards(*me, pulls && does == Does::Struggles ? j.ambush.pull.to : off);
        if (pulls && does != Does::Struggles) in = {};
        in.boost = j.drive.state == Drive::State::Off && !torn && !dropped;
        const bool ahead = glm::dot(nose_of(*me), glm::normalize(off)) > 0.99, off_now = j.drive.state == Drive::State::Off;
        const bool pressed = (off_now && ahead && !torn && !dropped && step % 60 == 0) || (pulls && does == Does::LetsGo && j.ambush.since > 1);
        shield = static_cast<double>(me->shield);
        const size_t before = events.size();
        (void)journey_step(j, in, pressed, events);
        for (size_t i = before; i < events.size(); ++i) arrivals += events[i].what == Event::What::Arrival;
        me = world_find(j.fight.world, j.fight.player);
        if (!me) break;
        if (j.said == AmbushSays::Hunted) hunted = true, at = j.drive.on_for;
        if (j.said == AmbushSays::Pulls) pulled = hunted;
        if (j.said == AmbushSays::GotAway) away = true;
        if (j.said == AmbushSays::DroppedOut) dropped = true;
        if (j.said == AmbushSays::Clear) clear = true;
        if (j.said == AmbushSays::TornOut) {
            torn = true;
            CHECK(j.drive.state == Drive::State::Off && glm::length(me->speed) > 2500 && glm::length(me->speed) < 3700, "out of it, and flung away");

            CHECK(static_cast<double>(me->shield) < shield - 0.3 && me->hull > 0.2f, "it costs something, but not the ship");
        } else if (torn && tumble_answers(j.ambush.tumble) < 1) {
            tumbled += kStep;
            fastest_spin = std::max(fastest_spin, static_cast<double>(glm::angle(glm::normalize(glm::inverse(last) * me->facing))) / kStep);
            for (const Ship& s : j.fight.world.ships) if (s.side == kTheirs && j.ambush.since > 1.6) nearest = std::min(nearest, glm::distance(s.place, me->place));
        }
        last = me->facing;
        CHECK(std::isfinite(glm::length(me->place)), "it is somewhere");
        if ((torn || dropped) && j.ambush.since > 8) break;
        if (away && j.drive.state == Drive::State::Off) break;
    }
    CHECK(pulled && at >= kNotBefore, "warned, then pulled, and not at once: %f", at);
    if (does == Does::Struggles) CHECK(away && !torn && !dropped && arrivals == 0, "whoever struggles gets away and arrives");
    if (does == Does::Nothing) CHECK(torn && !away && arrivals >= 2 && tumbled > 2.5 && fastest_spin > 5, "torn out: %d raiders, %f s of tumbling, %f rad/s", arrivals, tumbled, fastest_spin);
    if (does == Does::Nothing) CHECK(nearest > 1500, "nobody is upon somebody who cannot steer: %.0f m", nearest);
    if (does == Does::LetsGo) CHECK(dropped && !torn && arrivals >= 2 && tumbled == 0, "let go on purpose: no tumbling, but they come");
    if (does != Does::Struggles) CHECK(j.here && *j.here >= j.fixed && !j.fight.grid.rocks.empty(), "something lies about there");
    (void)clear;
}

void how_often()
{
    Journey j = journey_begin(3, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    int caught = 0, twice = 0;
    bool last = false;
    for (int i = 0; i < 3000; ++i) {
        ambush_new_trip(j);
        const bool now = j.ambush.caught_at < 1e8;
        caught += now, twice += now && last, last = now;
    }
    CHECK(caught > 600 && caught <= 1000 && twice == 0, "%d of 3000 trips, %d twice in a row", caught, twice);
}

// Fights after having been torn out, a pilot in the player's place.
void fights()
{
    int won_all = 0;
    for (const auto rank : {Ambush::Rank::Novices, Ambush::Rank::Veterans, Ambush::Rank::Aces}) {
        int won = 0, runs = 0;
        double seconds = 0;
        constexpr int kFights = 40;
        for (uint64_t seed = 1; seed <= kFights; ++seed) {
            Journey j = journey_begin(seed, g_system, g_tuning, true);
            j.holds_drive = true;               // the whole drive
            j.caught = 1;
            do ambush_new_trip(j);
            while (j.ambush.rank != rank);
            Ship& me = *world_find(j.fight.world, j.fight.player);
            me.place += glm::dvec3(3e7, 1e7, 0), world_find(j.fight.world, j.wingman)->place = me.place + glm::dvec3(30, 0, 0);
            std::vector<Event> events;
            ambush_falls_out(j, true, events);
            journey_at(j, j.system.places.size() - 1, place_things(j.system, j.system.places.size() - 1, seed));
            bool over = false;
            for (int step = 0; step < 120 * 240 && !over; ++step) {
                events.clear();
                (void)journey_step(j, {}, false, events);
                const bool alive = world_find(j.fight.world, j.fight.player) != nullptr;
                over = !alive || j.said == AmbushSays::Clear;
                won += over && alive, seconds += kStep;
            }
            runs += !over;
        }
        std::printf("rank %d: %d of %d fights are won, %d go on after four minutes, %.0f s on average\n", static_cast<int>(rank), won, kFights, runs, seconds / kFights);
        CHECK(won > 0.3 * kFights && runs < 0.2 * kFights, "too hard, or endless");
        won_all += won;
    }
    CHECK(won_all < 0.92 * 120, "too easy");
}

// Flung away: how far, whether he hits anything on the way, how much time he has until somebody can shoot at him, and that they are shaken, but not as he is.
void flung()
{
    double least = 1e9, most = 0, soonest = 1e9, latest = 0, mean = 0, turned = 0;
    int hits = 0, wings = 0, came = 0;
    constexpr int kTries = 60;
    for (uint64_t seed = 1; seed <= kTries; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, false);
        j.caught = 1, ambush_new_trip(j);
        for (Ship& s : j.fight.world.ships) s.place += glm::dvec3(3e7, 1e7, 0);
        std::vector<Event> events;
        const glm::dvec3 from = world_find(j.fight.world, j.fight.player)->place;
        ambush_falls_out(j, true, events);
        journey_at(j, j.system.places.size() - 1, place_things(j.system, j.system.places.size() - 1, seed));
        double there = 0;
        std::map<uint32_t, glm::dquat> last;
        for (int step = 0; step < 120 * 40 && there == 0; ++step) {
            events.clear();
            (void)journey_step(j, {}, step > 130 && step % 50 == 0 && step < 900, events);
            const Ship* me = world_find(j.fight.world, j.fight.player);
            if (!me) break;
            for (const Event& e : events) hits += e.what == Event::What::HitRock && e.ship == me->id;
            CHECK(j.drive.state == Drive::State::Off || step * kStep > kDriveOut, "gone before they are there");
            for (const Ship& s : j.fight.world.ships) {
                if (s.side != kTheirs) continue;
                if (j.ambush.shaken_for < 1 && last.contains(s.id)) turned = std::max(turned, static_cast<double>(glm::angle(glm::normalize(glm::inverse(last[s.id]) * s.facing))) / kStep);
                last[s.id] = s.facing;
                if (glm::distance(s.place, me->place) < 900) there = step * kStep;
            }
            if (step == 120 * 3) {
                const double gone = glm::distance(me->place, from);
                least = std::min(least, gone), most = std::max(most, gone);
                if (const Ship* wing = world_find(j.fight.world, j.wingman)) wings += glm::distance(wing->place, me->place) < 900;
            }
        }
        if (there > 0) soonest = std::min(soonest, there), latest = std::max(latest, there), mean += there, ++came;
    }
    std::printf("flung %.0f to %.0f m in 3 s; the first raider within 900 m after %.1f s at the soonest, %.1f on average, %.1f at the latest; %d hits, %d of %d wingmen near; raiders turn by %.1f rad/s\n", least, most, soonest, mean / came, latest, hits, wings, kTries, turned);
    CHECK(least > 2500 && most < 6500 && hits == 0, "away from them, and into nothing");
    CHECK(soonest > 6 && latest < 25 && came > kTries - 5, "time to turn round, and no more than that");
    CHECK(wings > kTries - 6, "with his wingman");
    CHECK(turned > 0.8 && turned < 4, "they feel it, and keep hold of their ships");
}

// To each kind of sign, and what comes of it.
void signs()
{
    int found[3] = {}, helped = 0, late = 0, trapped = 0, salvaged = 0, none = 0;
    for (uint64_t seed = 1; seed <= 24; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, true);
        j.holds_drive = true;               // the whole drive
        j.caught = 0, j.drive.goal = 1;
        std::vector<Event> events;
        bool seen = false, over = false, called = false, sprung = false;
        size_t goal = 0;
        for (int step = 0; step < 120 * 260 && !over; ++step) {
            const Ship* me = world_find(j.fight.world, j.fight.player);
            if (!me) break;
            if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
            const bool off = j.drive.state == Drive::State::Off;
            if (!seen && !j.signs.empty() && j.drive.on_for > 1) {
                j.drive.goal = next_goal(j, false), goal = *j.drive.goal, seen = true;
                CHECK(goal >= j.fixed, "the mine is the goal already, so it is a signal, not %zu", goal);
            }
            ShipInput in;
            const glm::dvec3 way = j.system.places[seen ? goal : 1].place - me->place;
            // Until something happens by hand; the pilot of the fight does the rest.
            const bool by_hand = !called && !sprung;
            Fight& f = j.fight;
            if (by_hand) std::erase_if(f.pilots, [&](const Pilot& p) { return p.ship == f.player; });
            else if (std::ranges::none_of(f.pilots, [&](const Pilot& p) { return p.ship == f.player; })) fight_joins(f, f.player, 0.5f, 0);
            if (by_hand) in = towards(*me, way), in.boost = off && glm::length(way) > 900, in.thrust.z = glm::length(way) > 300 ? 1.0f : -0.3f;
            const bool pressed = off && !seen && step % 60 == 0 && glm::dot(nose_of(*me), glm::normalize(way)) > 0.99;
            events.clear();
            (void)journey_step(j, in, pressed, events);
            const auto kind = [&] { return std::ranges::find(j.signs, goal, &Sign::place)->kind; };
            switch (j.said) {
            case AmbushSays::Wreck: CHECK(kind() == Sign::Kind::Wreck && glm::length(way) < kSignBegins + 500, "a wreck"); break;
            case AmbushSays::Call: called = kind() == Sign::Kind::Call, ++found[static_cast<size_t>(kind())]; break;
            case AmbushSays::Trap: sprung = true, ++trapped; CHECK(kind() == Sign::Kind::Trap && std::ranges::count(j.fight.world.ships, kTheirs, &Ship::side) >= 3, "raiders"); break;
            case AmbushSays::Salvaged: ++found[0], ++salvaged, over = true; CHECK(world_find(j.fight.world, j.fight.player)->missiles == static_cast<uint32_t>(g_tuning.ships[static_cast<size_t>(ShipKind::Sparrow)].missiles), "missiles"); break;
            case AmbushSays::Thanks: ++helped, over = true; CHECK(j.wingman != 0, "not alone any more"); break;
            case AmbushSays::TooLate: ++late, over = true; break;
            case AmbushSays::Clear: over = sprung; break;
            default: break;
            }
        }
        none += !seen;
        if (seen && over) CHECK(j.drive.goal && *j.drive.goal == 1, "and on to the mine");
    }
    std::printf("24 trips to signs: %d wrecks (%d emptied), %d calls (%d helped, %d too late), %d traps (%d sprung); %d without any\n", found[0], salvaged, found[1], helped, late, found[2], trapped, none);
    CHECK(none == 0 && found[0] >= 3 && salvaged == found[0] && found[1] >= 3 && helped + late > 0 && helped >= late && found[2] >= 2 && trapped == found[2], "signs");
}

// As Philipp flew it: on the way to a signal, torn out by raiders, off again at once. The signal has to be there still, and the drive has to brake for it.
void signal_after_an_ambush()
{
    int reached = 0;
    double longest = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Journey j = journey_begin(seed, g_system, g_tuning, false);
        j.holds_drive = true;               // the whole drive
        j.caught = 0, j.only_signs = 1, j.drive.goal = 1;
        std::vector<Event> events;
        size_t goal = 0;
        bool torn = false, there = false;
        double since = 0;
        for (int step = 0; step < 120 * 200 && !there; ++step) {
            Ship* me = world_find(j.fight.world, j.fight.player);
            if (!me) break;
            me->hull = me->shield = 1;                                  // this is not about the fight
            if (const auto wants = journey_wants(j); wants != j.here) journey_at(j, wants, wants ? place_things(j.system, *wants, 1) : RockGrid{});
            const bool off = j.drive.state == Drive::State::Off;
            if (goal == 0 && !j.signs.empty() && j.drive.on_for > 2) {
                // He looks at it and presses the key.
                goal = j.signs[0].place;
                me->facing = glm::quatLookAt(glm::normalize(j.system.places[goal].place - me->place), glm::dvec3(0, 1, 0));
                j.drive.goal = next_goal(j, false);
                CHECK(j.drive.goal == goal, "the one he looks at");
            }
            if (goal && !torn && j.drive.on_for > 5) {
                torn = true;
                const auto was = j.drive.goal;
                j.drive = {}, j.drive.goal = was;
                ambush_falls_out(j, true, events);
            }
            const glm::dvec3 way = j.system.places[goal ? goal : 1].place - me->place;
            ShipInput in = towards(*me, way);
            in.boost = off;
            events.clear();
            (void)journey_step(j, in, off && step % 60 == 0 && glm::dot(nose_of(*me), glm::normalize(way)) > 0.99 && (!torn || tumble_answers(j.ambush.tumble) >= 1), events);
            if (torn) since += kStep;
            if (j.said == AmbushSays::Wreck) there = true;
        }
        CHECK(torn, "torn out on the way");
        reached += there, longest = std::max(longest, since);
    }
    std::printf("%d of 12 signals are reached after an ambush, within %.0f s\n", reached, longest);
    CHECK(reached == 12, "a signal is forgotten");
}

// Without any key: whoever flies straight at a signal is braked for, and whoever flies roughly at his goal and lets go of the mouse gets there.
void by_eye()
{
    Journey j = journey_begin(4, g_system, g_tuning, false);
    j.holds_drive = true;               // the whole drive
    j.caught = 0, j.only_signs = 1, j.drive.goal = 1;
    std::vector<Event> events;
    bool there = false;
    for (int step = 0; step < 120 * 120 && !there; ++step) {
        const Ship& me = *world_find(j.fight.world, j.fight.player);
        const bool off = j.drive.state == Drive::State::Off, sees = !j.signs.empty() && j.drive.on_for > 2;
        const glm::dvec3 way = j.system.places[!j.signs.empty() ? j.signs[0].place : 1].place - me.place;
        const double beside = glm::degrees(std::acos(std::clamp(glm::dot(nose_of(me), glm::normalize(way)), -1.0, 1.0)));
        ShipInput in = sees && beside < 2.5 ? ShipInput{} : towards(me, way);
        in.boost = off && !there;
        (void)journey_step(j, in, off && step % 60 == 0 && beside < 5, events);
        there = j.said == AmbushSays::Wreck;
        CHECK(j.drive.goal == size_t{1}, "nobody has pressed a key");
    }
    CHECK(there, "flown past a signal that was straight ahead");
}

}   // namespace

int main(int argc, char**)
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (argc < 2) hands();
    begins_the_same_again();
    trip(Does::Struggles);
    trip(Does::Nothing);
    trip(Does::LetsGo);
    how_often();
    flung();
    signs();
    signal_after_an_ambush();
    by_eye();
    fights();
    return all_checked("ambush");
}
