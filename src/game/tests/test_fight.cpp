// Waves, turns, winning, losing, and fights that happen again.
#include "game/fight.h"
#include "game/tests/check.h"
#include "game/tests/numbers.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace {

const Tuning g_tuning = committed_tuning();

double degrees_between(const glm::dvec3& a, const glm::dvec3& b) { return glm::degrees(std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b))); }
int enemies(const Fight& f)
{
    return static_cast<int>(std::count_if(f.world.ships.begin(), f.world.ships.end(), [](const Ship& s) { return s.side == kTheirs; }));
}
// Everything in which two fights can differ, but for the pilot of the player: his hand may be a recorded one.
bool same(Fight a, Fight b)
{
    for (Fight* f : {&a, &b}) std::erase_if(f->pilots, [&](const Pilot& p) { return p.ship == f->player; });
    return a.world == b.world && a.pilots == b.pilots && a.state == b.state && a.wave == b.wave && a.next_wave == b.next_wave && a.chance == b.chance && a.outside == b.outside;
}

void waves()
{
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Fight f = fight_begin(seed, g_tuning, false);
        CHECK(f.world.ships.size() == 1 + static_cast<size_t>(kFriends) && enemies(f) == 0, "the player and two friends");
        std::vector<Event> events;
        ShipInput in;
        in.turn = {0.2f, 0.5f, 0};                         // looks somewhere else each time
        double gone = 0;
        for (int wave = 1; wave <= kWaves; ++wave) {
            int steps = 0;
            for (events.clear(); enemies(f) == 0 && steps < 1300; ++steps) fight_step(f, in, events);
            CHECK(std::abs(steps * kStep - static_cast<double>(wave == 1 ? g_tuning.fight.first : g_tuning.fight.pause)) < 0.05, "wave %d comes after %.2f s", wave, steps * kStep);
            CHECK(f.wave == wave && enemies(f) == wave + 1, "wave %d has %d enemies", f.wave, enemies(f));
            const Ship& me = *world_find(f.world, f.player);
            int told = 0, heavy = 0;
            for (const Event& e : events) told += e.what == Event::What::Arrival;
            CHECK(told == wave + 1, "%d arrivals told", told);
            for (const Ship& s : f.world.ships) {
                if (s.side != kTheirs) continue;
                heavy += s.kind == ShipKind::Heavy;
                const double distance = glm::length(s.place - me.place), aside = degrees_between(nose_of(me), s.place - me.place);
                CHECK(distance > 2480 && distance < 3520 && aside < 26, "seed %llu: %.0f m away, %.0f degrees aside", static_cast<unsigned long long>(seed), distance, aside);
                CHECK(degrees_between(nose_of(s), me.place - s.place) < 2, "it does not come straight at him");
                std::vector<uint32_t> beside;
                f.grid.rocks_beside(s.place, s.place, 15, beside);
                CHECK(beside.empty(), "it comes out of a rock");
            }
            CHECK(heavy == (wave == kWaves), "%d heavy ones", heavy);
            CHECK(f.state == Fight::State::Runs, "it goes on");
            for (Ship& s : f.world.ships)
                if (s.side == kTheirs) s.hull = 0;
            for (Ship& s : f.world.ships)
                if (s.side == kOurs) s.hull = 1;
            fight_step(f, in, events);
            CHECK(enemies(f) == 0, "all gone");
            gone = static_cast<double>(f.world.step) * kStep;
        }
        fight_step(f, in, events);
        CHECK(f.state == Fight::State::Won && gone > 0, "won");
        const uint64_t before = f.world.step;
        for (int i = 0; i < 1200; ++i) fight_step(f, in, events);
        CHECK(f.world.step == before + 1200 && f.state == Fight::State::Won && f.wave == kWaves, "the world goes on, and nobody else comes");
    }
}

void lost()
{
    // Somebody who does nothing loses, and nothing breaks when he is gone.
    Fight f = fight_begin(3, g_tuning, false);
    std::vector<Event> events;
    int steps = 0;
    for (; f.state == Fight::State::Runs && steps < 120 * 600; ++steps) fight_step(f, {}, events);
    CHECK(f.state == Fight::State::Lost && !world_find(f.world, f.player), "he sits still for %.0f s, and nothing happens", steps * kStep);
    std::printf("who does nothing is gone after %.0f s\n", steps * kStep);
    for (int i = 0; i < 120 * 60; ++i) {
        fight_step(f, {}, events);
        for (const Pilot& p : f.pilots) CHECK(world_find(f.world, p.ship) && (!p.whom || world_find(f.world, p.whom)), "a pilot who follows nobody");
    }
    CHECK(f.state == Fight::State::Lost, "lost is lost");

    // Too far away: 20 seconds, counted anew when he has come back.
    Fight g = fight_begin(4, g_tuning, false, {5e11, 0, 1e10});
    g.next_wave = 1e9;
    const auto stays = [&](double distance, double seconds) {
        for (int i = 0; i < static_cast<int>(seconds / kStep) && g.state == Fight::State::Runs; ++i) {
            Ship& me = *world_find(g.world, g.player);
            me.place = g.middle + glm::dvec3(0, distance, 0), me.speed = {};
            fight_step(g, {}, events);
        }
    };
    stays(31000, 19);
    CHECK(g.state == Fight::State::Runs && g.outside > 18.5, "a warning first: %.1f s", g.outside);
    stays(29000, 1);
    CHECK(g.outside == 0, "he is back");
    stays(31000, 19);
    CHECK(g.state == Fight::State::Runs, "counted anew");
    stays(31000, 1.1);
    CHECK(g.state == Fight::State::Lost, "too long");
}

void again()
{
    // A pilot in the player's place, written down, read, and played by nobody's hand: the same world in every step.
    Recording recording;
    recording.seed = 7, recording.tuning = g_tuning;
    Fight a = fight_begin(7, g_tuning, true), twin = fight_begin(7, g_tuning, true);
    std::vector<Event> told, told_twin;
    for (int i = 0; i < 120 * 90; ++i) {
        fight_step(a, {}, told), fight_step(twin, {}, told_twin);
        recording.inputs.push_back(a.said);
    }
    CHECK(same(a, twin) && told == told_twin, "the same seed, another fight");
    CHECK(a.wave >= 1 && told.size() > 1000, "something has happened: wave %d, %zu events", a.wave, told.size());

    std::stringstream file;
    CHECK(fight_record(file, recording), "written");
    Recording read;
    CHECK(fight_replay(file, read) && read == recording, "read again");
    std::printf("90 seconds of a fight: %zu bytes\n", file.str().size());
    Fight b = fight_begin(read.seed, read.tuning, false, read.middle);
    std::vector<Event> told_again;
    for (const ShipInput& in : read.inputs) fight_step(b, in, told_again);
    CHECK(same(a, b) && told == told_again, "played back, another fight");

    // What no hand should say comes back as well, bit for bit.
    Recording odd;
    odd.seed = ~0ull, odd.tuning = g_tuning, odd.middle = {1e12, -0.1, 1.0 / 3};
    ShipInput in;
    in.turn.x = std::numeric_limits<float>::quiet_NaN(), in.thrust.y = std::numeric_limits<float>::infinity(), in.flare = in.armed = true;
    odd.inputs = {{}, in, in, {}};
    std::stringstream one, two;
    fight_record(one, odd);
    CHECK(fight_replay(one, read) && read.inputs.size() == 4 && std::isnan(read.inputs[2].turn.x) && read.inputs[1].flare && read.inputs[1].armed && !read.inputs[0].armed && read.inputs[1].armed && !read.inputs[0].armed && read.inputs[3] == ShipInput{} && read.middle == odd.middle, "nonsense comes back");
    fight_record(two, read);
    CHECK(one.str() == two.str(), "the same bytes");

    // Damaged files: refused, and what was there before stays.
    const std::string whole = one.str();
    for (size_t cut = 0; cut < whole.size(); ++cut) {
        std::stringstream part(whole.substr(0, cut));
        Recording before = recording;
        CHECK(!fight_replay(part, before) && before.seed == 7 && before.inputs.size() == recording.inputs.size(), "cut after %zu bytes", cut);
    }
    for (const char* text : {"", "\n", "vkplay-fight 9 1 0 0 0 0 0\n", "vkplay-fight 3 1 0 0 0 99999999999 0\n", "vkplay-fight 3 1 nan 0 0 0 0\n", "vkplay-fight 3 1 0 0 0 1 99999999999\n", "another-thing 1 1 0 0 0 0 0\n"}) {
        std::stringstream part(text);
        CHECK(!fight_replay(part, read), "'%s'", text);
    }
}

// Far from the middle of the system the same rules hold.
void far_out()
{
    const glm::dvec3 there = {1.5e11, -4e9, 7e10};
    Fight f = fight_begin(2, g_tuning, true, there);
    std::vector<Event> events;
    double nearest = 1e9;
    for (int i = 0; i < 120 * 60; ++i) {
        fight_step(f, {}, events);
        std::vector<uint32_t> beside;
        for (const Ship& s : f.world.ships)
            for (const Ball& ball : ship_balls(s, g_tuning)) {
                f.grid.rocks_beside(ball.place, ball.place, static_cast<float>(ball.radius) + 20, beside);
                for (const uint32_t r : beside) nearest = std::min(nearest, glm::length(ball.place - f.grid.rocks[r].place) - f.grid.rocks[r].size - ball.radius);
            }
    }
    CHECK(nearest > -1e-3, "%.4f m inside a rock", -nearest);
    CHECK(std::any_of(events.begin(), events.end(), [](const Event& e) { return e.what == Event::What::HitShield; }), "somebody hits somebody");
}

// One pilot of theirs in the clump beside the start, and somebody who flies on without a care.
struct Hunt {
    Fight f = fight_begin(5, g_tuning, false);
    std::vector<Event> events;
    uint32_t hunter = 0;
    explicit Hunt(ShipKind kind, double behind)
    {
        f.next_wave = 1e9;
        std::erase_if(f.world.ships, [&](const Ship& s) { return s.id != f.player; });
        f.pilots.clear();
        Ship& me = *world_find(f.world, f.player);
        me.place = kNearestClump + glm::dvec3(0, 600, -200);
        me.throttle = 0.6f;
        hunter = world_add(f.world, g_tuning, kind, kTheirs, me.place + glm::dvec3(0, 0, behind)).id;
        Pilot p;
        p.ship = hunter, p.skill = 0.5f;
        f.pilots.push_back(p);
    }
    Ship& me() { return *world_find(f.world, f.player); }
    Ship& it() { return *world_find(f.world, hunter); }
};

// Seed 1001891 of check_fight: a heavy one was 3 km behind, and boosted only where nothing was in the way for 550 m, which is nowhere.
void catches_up()
{
    for (const ShipKind kind : {ShipKind::Heavy, ShipKind::Light}) {
        Hunt h(kind, 3000);
        int steps = 0;
        for (; steps < 120 * 60 && glm::length(h.it().place - h.me().place) > static_cast<double>(g_tuning.pilot.reach); ++steps) {
            h.me().hull = h.it().hull = 1;
            fight_step(h.f, {}, h.events);
        }
        CHECK(steps * kStep < 30, "a %s ship needs %.0f s", kind == ShipKind::Heavy ? "heavy" : "light", steps * kStep);
        std::printf("from 3 km behind to shooting: %.1f s\n", steps * kStep);
    }
}

// Somebody has burst away: it bursts after him, and is there again soon. Whoever is only far away is flown to.
void bursts_after(bool away)
{
    Hunt h(ShipKind::Light, 5000);
    if (away) h.me().charges = 2;
    int bursts = 0, steps = 0;
    for (; steps < 120 * 60 && glm::length(h.it().place - h.me().place) > 1200; ++steps) {
        h.me().hull = h.it().hull = 1;
        h.events.clear();
        fight_step(h.f, {}, h.events);
        for (const Event& e : h.events) bursts += e.what == Event::What::Burst && e.ship == h.hunter && e.strength == 0;
    }
    std::printf("from 5 km behind: %.1f s with %d bursts\n", steps * kStep, bursts);
    CHECK(away ? bursts >= 1 && bursts <= 3 && steps * kStep < 16 : bursts == 0, "nobody gets away for good");
}

// Seed 1001573: whoever was nearly gone always fled in time, and the fight had no end.
void nothing_to_lose()
{
    const auto flees = [](float hull) {
        Hunt h(ShipKind::Light, 1700);
        int away = 0, shots = 0;
        for (int i = 0; i < 120 * 9; ++i) {
            h.it().hull = hull, h.it().shield = 0, h.it().unhurt = 0;         // somebody keeps shooting at it
            h.me().hull = 1;
            h.events.clear();
            fight_step(h.f, {}, h.events);
            const bool flees = h.f.pilots[0].aim == Pilot::Aim::BreakOff;
            for (const Event& e : h.events) shots += e.ship == h.hunter && (e.what == Event::What::Laser || e.what == Event::What::GunShot);
            // Seed 100000482: one was under fire from others for a minute, turned back before it had come close each time, and never shot.
            CHECK(!flees || away || shots > 0, "it flees before it has shot");
            away += flees;
        }
        return away > 0;
    };
    CHECK(flees(0.9f), "it breaks off under fire as long as that saves something");
    CHECK(!flees(0.2f), "with nothing left to lose it stays");
}

// Seed 100001974: the heavy one needs four seconds to turn round and more to get past the rocks. Then its time was over, again and again, for a minute.
void has_time()
{
    Hunt h(ShipKind::Heavy, 700);
    h.me().throttle = 0;
    h.it().facing = glm::angleAxis(glm::radians(180.0), glm::dvec3(0, 1, 0));
    h.f.tuning.pilot.run = 2;
    int shots = 0;
    for (int i = 0; i < 120 * 20 && !shots; ++i) {
        h.events.clear();
        fight_step(h.f, {}, h.events);
        shots += static_cast<int>(std::count_if(h.events.begin(), h.events.end(), [&](const Event& e) { return e.ship == h.hunter && e.what == Event::What::Laser; }));
        if (h.f.pilots[0].aim != Pilot::Aim::Attack) break;
    }
    CHECK(shots > 0, "it gives up before it has shot");
}

// Seed 200001829: the other one was right before its guns, with nothing in between but rocks beside the line. It turned aside for those long before it had to.
void between_rocks()
{
    Hunt h(ShipKind::Light, 300);
    h.me().throttle = 0;
    std::vector<Rock> gate(4);
    for (int i = 0; i < 4; ++i) {
        gate[static_cast<size_t>(i)].place = h.it().place + glm::dvec3(i == 0 ? 45 : i == 1 ? -45 : 0, i == 2 ? 45 : i == 3 ? -45 : 0, -125);
        gate[static_cast<size_t>(i)].size = 40;
    }
    h.f.grid = RockGrid(gate);
    double aside = 0;
    for (int i = 0; i < 60; ++i) {
        fight_step(h.f, {}, h.events);
        aside = std::max(aside, degrees_between(nose_of(h.it()), h.me().place - h.it().place));
    }
    std::printf("past rocks its nose is %.1f degrees beside the other at most\n", aside);
    CHECK(aside < 5, "it turns aside too early");
}

}   // namespace

int main()
{
    waves();
    lost();
    again();
    far_out();
    catches_up();
    bursts_after(true), bursts_after(false);
    nothing_to_lose();
    has_time();
    between_rocks();
    return all_checked("fight");
}
