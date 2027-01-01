// Hundreds of fights between pilots of our own, without a picture, as fast as they go. Is anybody ever in a rock, does every fight end, does
// a player of middling skill win about half of them, and is there always something to do?
//   check_fight [fights=100] [seed=1] [seeds=1] [skill=0.5] [threads=4] [won=40,60]
//       fights: for each seed. won: how many per cent have to be won; without it nobody asks
//       ship=sparrow made=0.6 purse=9 kinds=lancer,light: his ship, how good that of raiders is, their purse, and who they are
//   check_fight practice=0..5         the practice fights of the workshop: alone, with a fighter as one gets it (arms=, skill=, won= as above); flies=1: in the next fighter that one can buy
//       outfit=built|fight|trade|trips|guns|bare|hand   what is in that ship (life/fitting.h): the ready-made ones; all of it weapons; the lightest ones; these in mounts aimed by hand. Or ten numbers: laser, gun, missiles, 1 for a laser and a gun in mounts aimed by hand, and steps of hold, racks, coils, tank, nozzles
//   check_fight outfits=40 [flies=N] [skill=0.8]     a table: each ship, each of these, all six fights, so many of each; and whether choosing is worth it and never decides everything
//   check_fight ... trace=N          the fight of seed N, second by second, and what happened in it
//   check_fight ships=40 [seconds=60]     how long a step takes with so many ships that fight each other
//   check_fight ... record=<file>    writes down the fight of `seed`, for fight_replay
// The numbers of the game come from assets/game/tuning.txt, or from tuning=<file>.
#include "base/platform.h"
#include "game/sim/weapons.h"
#include "game/fight.h"
#include "game/journey.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr double kLongestFight = 600, kSilent = 60, kClose = 3000;        // seconds, seconds, metres

Arms g_arms;                                 // what the player's ship carries
ShipKind g_his = ShipKind::Fighter;          // and which one it is
int g_more = 1;                              // times as many raiders in each wave
float g_made = 1, g_purse = 0;               // of the raiders, as in Fight
std::vector<ShipKind> g_kinds;               // raiders in place of those that a wave has: the first, the second and so on, and round again

struct Report {
    uint64_t seed = 0;
    bool won = false;
    double length = 0;                       // seconds
    std::vector<double> first_shot;          // of the enemies of each wave, seconds after it has come
    double quiet = 0, quiet_at = 0;          // the longest time without any action within kClose of the player
    double hull = 0;                         // that the player has left
    double shot_at = 0;                      // share of the time in which somebody attacks him
    double rock_close = 0;                   // share of the time with a rock of 15 m or more within 300 m of the player
    double enemy_close = 0;                  // share of the time with an enemy within 1 km
    int away = 0, hidden = 0;                // looks at somebody who breaks off: how often a rock was between him and whom he flees from
    int rocks = 0;                           // how often somebody has lost hull to a rock
    int friends_left = 0, missiles = 0, missiles_hit = 0, lost_to_rocks = 0;
    std::map<std::string, std::string> wrong;      // what, and where first
};

const char* name_of(Event::What what)
{
    constexpr const char* names[] = {"Laser", "GunShot", "MissileAway", "HitShield", "HitHull", "HitRock", "ShieldDown", "ShieldBack", "Explosion", "ShipGone", "FlareOut", "Arrival", "PartOut", "PartBack", "Burst", "PowerShifts", "WeaponsMove", "WeaponsLock"};
    const auto which = static_cast<size_t>(what);
    return which < std::size(names) ? names[which] : "something";
}
const char* name_of(Pilot::Aim aim)
{
    constexpr const char* names[] = {"position", "attack", "break off", "help", "dodge"};
    return names[static_cast<int>(aim)];
}

bool finite(const glm::dvec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

double deepest_in_rock(const Ship& ship, const RockGrid& grid, const Tuning& tuning, std::vector<uint32_t>& beside)
{
    double deep = 0;
    grid.rocks_beside(ship.place, ship.place, ship_reach(ship, tuning), beside);
    for (const uint32_t i : beside)
        for (const Ball& ball : ship_balls(ship, tuning)) deep = std::max(deep, ball.radius + grid.rocks[i].size - glm::length(ball.place - grid.rocks[i].place));
    if (grid.station)
        for (const Ball& ball : ship_balls(ship, tuning)) deep = std::max(deep, ball.radius - station_distance(*grid.station, ball.place));
    return deep;
}

Report one_fight(uint64_t seed, const Tuning& tuning, float skill, bool trace, Recording* recording = nullptr)
{
    Report r;
    r.seed = seed;
    Fight fight = fight_begin(seed, tuning, true, {}, skill, g_his);
    fight.made = g_made, fight.purse = g_purse, fight.kinds = g_kinds, fight.more = g_more;
    if (Ship* me = world_find(fight.world, fight.player)) me->arms = g_arms, me->missiles = missiles_full(tuning, *me, 0);
    if (recording) recording->seed = seed, recording->tuning = tuning;
    std::vector<Event> events;
    std::vector<uint32_t> beside;
    std::map<uint32_t, double> last_shot;            // of each enemy; when it came if it has not shot yet
    std::map<uint32_t, double> aimed_at_player;      // when each enemy has shot last at the player
    std::map<uint32_t, float> hulls;
    double wave_came = 0, last_action = 0;
    bool wave_has_shot = true;
    int steps = 0;
    const auto wrong = [&](const std::string& what, uint32_t ship) {
        char where[120];
        std::snprintf(where, sizeof where, "seed %llu, %.2f s, ship %u", static_cast<unsigned long long>(seed), steps * kStep, ship);
        r.wrong.try_emplace(what, where);
    };
    for (; fight.state == Fight::State::Runs; ++steps) {
        const double now = steps * kStep;
        if (now > kLongestFight) {
            wrong("a fight without an end", 0);
            break;
        }
        events.clear();
        const int wave = fight.wave;
        fight_step(fight, {}, events);
        if (recording) recording->inputs.push_back(fight.said);
        if (fight.wave != wave) wave_came = now, wave_has_shot = false;

        const Ship* player = world_find(fight.world, fight.player);
        bool action = false;
        for (const Event& e : events) {
            const Ship* ship = world_find(fight.world, e.ship);
            const bool shot = e.what == Event::What::Laser || e.what == Event::What::GunShot || e.what == Event::What::MissileAway;
            if (e.what == Event::What::Arrival) last_shot[e.ship] = now;
            else if (e.what != Event::What::ShieldBack && player && glm::length(e.at - player->place) < kClose) action = true;
            if (shot && ship && ship->side == kTheirs) {
                last_shot[e.ship] = now;
                if (!wave_has_shot) wave_has_shot = true, r.first_shot.push_back(now - wave_came);
                const auto pilot = std::find_if(fight.pilots.begin(), fight.pilots.end(), [&](const Pilot& p) { return p.ship == e.ship; });
                if (pilot != fight.pilots.end() && pilot->whom == fight.player) aimed_at_player[e.ship] = now;
            }
            if (e.what == Event::What::HitRock && e.other == 0 && e.strength > 0) ++r.rocks;
            if (e.what == Event::What::HitRock && e.strength > 0 && !ship) ++r.lost_to_rocks;
            r.missiles += e.what == Event::What::MissileAway;
            r.missiles_hit += e.what == Event::What::Explosion && e.other && std::none_of(events.begin(), events.end(), [&](const Event& g) { return g.what == Event::What::ShipGone && g.ship == e.ship && g.at == e.at; });
            if (trace && !(e.what == Event::What::Laser || e.what == Event::What::GunShot || e.what == Event::What::HitShield || e.what == Event::What::HitRock || (e.what == Event::What::HitHull && e.strength < 0.05f)))
                std::printf("%8.2f  %s of %u, %u, %.2f\n", now, name_of(e.what), e.ship, e.other, e.strength);
        }
        if (action) last_action = now;
        else if (now - last_action > r.quiet) r.quiet = now - last_action, r.quiet_at = now;

        int attackers = 0;
        for (const Pilot& p : fight.pilots) attackers += attacks(p) && p.whom == fight.player;
        float costs = 0;
        for (const Pilot& p : fight.pilots) if (attacks(p) && p.whom == fight.player) if (const Ship* who = world_find(fight.world, p.ship); who && who->side == kTheirs) costs += raider_costs(who->kind);
        if (attackers > 1 && costs > (fight.purse > 0 ? fight.purse : tuning.fight.purse) + 0.01f) wrong("more attack the player than the purse allows", 0);
        r.shot_at += attackers > 0;

        bool close = false;
        for (const Ship& s : fight.world.ships) {
            if (!finite(s.place) || !finite(s.speed) || !finite(s.spin) || !std::isfinite(s.hull + s.shield + s.heat + s.throttle) || !std::isfinite(glm::length(s.facing))) wrong("a number that is none", s.id);
            if (deepest_in_rock(s, fight.grid, tuning, beside) > 1e-6) wrong("a ship inside a rock or the station", s.id);
            if (s.side == kTheirs && now - last_shot[s.id] > kSilent) wrong("an enemy that does not shoot for a minute", s.id);
            if (s.side == kTheirs && player && glm::length(s.place - player->place) < 1000) close = true;
        }
        r.enemy_close += close;
        if (player) {
            fight.grid.rocks_beside(player->place, player->place, 300, beside);
            r.rock_close += std::any_of(beside.begin(), beside.end(), [&](uint32_t i) { return fight.grid.rocks[i].size >= 15; });
        }
        for (const Shot& s : fight.world.shots) if (!finite(s.place)) wrong("a shot that is nowhere", s.ship);
        for (const Missile& m : fight.world.missiles) if (!finite(m.place)) wrong("a missile that is nowhere", m.ship);

        for (const Pilot& p : fight.pilots) {
            const Ship *me = world_find(fight.world, p.ship), *from = world_find(fight.world, p.whom);
            if (steps % 12 || p.aim != Pilot::Aim::BreakOff || !me || !from) continue;
            const glm::dvec3 off = from->place - me->place;
            const float distance = static_cast<float>(glm::length(off));
            ++r.away, r.hidden += distance > 1 && ray_to_rock(fight.grid, me->place, glm::normalize(off), distance) < distance;
        }

        if (trace && steps % 120 == 0) {
            std::printf("%8.2f  wave %d\n", now, fight.wave);
            for (const Ship& s : fight.world.ships) {
                const auto p = std::find_if(fight.pilots.begin(), fight.pilots.end(), [&](const Pilot& q) { return q.ship == s.id; });
                const Ship* whom = p != fight.pilots.end() ? world_find(fight.world, p->whom) : nullptr;
                double off = 0;
                bool hidden = false;
                if (whom) {
                    const glm::dvec3 to = glm::normalize(whom->place - s.place);
                    const float distance = static_cast<float>(glm::length(whom->place - s.place));
                    off = glm::degrees(std::acos(std::clamp(glm::dot(to, nose_of(s)), -1.0, 1.0))), hidden = ray_to_rock(fight.grid, s.place, to, distance) < distance;
                }
                std::printf("          %s %2u  %-9s %2u  %5.0f m away, %3.0f degrees%s  %4.0f m/s  shield %.2f hull %.2f heat %.2f  from the player %5.0f m\n", s.side == kOurs ? "ours  " : "theirs", s.id,
                    p != fight.pilots.end() ? name_of(p->aim) : "", whom ? whom->id : 0, whom ? glm::length(whom->place - s.place) : 0.0, off, hidden ? " (hidden)" : "         ", glm::length(s.speed), s.shield, s.hull, s.heat,
                    player ? glm::length(s.place - player->place) : 0.0);
            }
        }
    }
    r.won = fight.state == Fight::State::Won;
    r.length = steps * kStep;
    r.shot_at /= std::max(steps, 1), r.enemy_close /= std::max(steps, 1), r.rock_close /= std::max(steps, 1);
    if (const Ship* player = world_find(fight.world, fight.player)) r.hull = player->hull;
    for (const Ship& s : fight.world.ships) r.friends_left += s.side == kOurs && s.id != fight.player;
    return r;
}

double middle_of(std::vector<double> all, double share = 0.5)
{
    if (all.empty()) return 0;
    std::sort(all.begin(), all.end());
    return all[std::min(all.size() - 1, static_cast<size_t>(share * static_cast<double>(all.size())))];
}

// So many ships, half on each side, all of them pilots, in the clump beside the start.
int how_long_a_step_takes(int ships, double seconds, const Tuning& tuning)
{
    Fight fight = fight_begin(1, tuning, true);
    uint64_t chance = 5;
    std::vector<uint32_t> beside;
    while (fight.world.ships.size() < static_cast<size_t>(ships)) {
        const glm::dvec3 at = kNearestClump + chance_ball(chance) * 1400.0;
        fight.grid.rocks_beside(at, at, 30, beside);
        if (!beside.empty()) continue;
        const uint8_t side = fight.world.ships.size() % 2 ? kOurs : kTheirs;
        Pilot pilot;
        pilot.ship = world_add(fight.world, tuning, ShipKind::Fighter, side, at).id;
        pilot.skill = 0.5f, pilot.chance = chance_next(chance);
        fight.pilots.push_back(pilot);
    }
    std::vector<Event> events;
    double all = 0, worst = 0;
    const int steps = static_cast<int>(seconds / kStep);
    size_t told = 0;
    for (int i = 0; i < steps; ++i) {
        for (Ship& s : fight.world.ships) s.hull = 1;         // nobody leaves
        events.clear();
        const double before = thread_worked_ms();              // what this thread has worked: others may be busy on this computer
        fight_step(fight, {}, events);
        const double took = thread_worked_ms() - before;
        all += took, worst = std::max(worst, took);
        told += events.size();
    }
    const double mean = all / steps;
    std::printf("%zu ships for %.0f s: %.4f ms a step in the mean, %.3f at worst; %.1f events a step\n", fight.world.ships.size(), seconds, mean, worst, static_cast<double>(told) / steps);
    if (mean < 0.25) return 0;
    std::printf("FAIL a step takes longer than 0.25 ms\n");
    return 1;
}

size_t g_flies = 0;                     // which of his fighters (kOwn)
std::optional<Outfit> g_outfit;         // and what is in it; none: g_arms

constexpr const char* kOutfits[] = {"built", "fight", "trade", "trips", "guns", "bare", "hand"};
// The same weapon or a better one and no parts, or the lightest of everything: what somebody may do who listens to nobody.
Outfit outfit_named(const Tuning& t, ShipKind kind, size_t which)
{
    if (which >= 1 && which <= kReady) return ready_outfit(t, kind, static_cast<Ready>(which - 1));
    Outfit out = outfit_built(kind);
    if (which == 4) for (const auto& [slot, arm] : {std::pair<size_t, uint8_t>{0, 2}, {1, 2}, {2, 2}, {2, 1}}) { Outfit x = out; arm_put(x.arms, slot, arm); if (load_fits(t, kind, x)) out = x; }
    if (which >= 5) arm_put(out.arms, 0, 1);                // the lightest laser,
    if (which == 6) for (size_t slot : {0, 1}) out.arms.guns[slot].fixed = true, arms_pair(out.arms);      // and mounts that are lighter still
    return out;
}
struct Practised { double share = 0, took = 0, kept = 0, lasted = 0; int endless = 0; };     // per cent won; seconds until it was won, in the mean; the median of the hull that was left, and of seconds until it was over

// The practice fights are the fights that a player has: no friends, his own ship, one gang. Beside Kestrel, as in the game.
Practised practise(int which, int fights, uint64_t seed, float skill, int threads, const Tuning& tuning, const Arms& arms, bool tells)
{
    System system;
    if (const std::string problem = system_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game" / "system.txt", system); !problem.empty()) return std::printf("FAIL %s\n", problem.c_str()), Practised{};
    const RockGrid grid = place_things(system, 0, seed);
    std::atomic<int> next = 0, won = 0, endless = 0;
    std::mutex lock;
    std::vector<double> took, kept, lasted;
    std::array<double, 5> at_once = {}, does = {};             // how many are after him; what he does himself (Pilot::Aim)
    double fires = 0, dry = 0, hot = 0;                       // shares of the time
    const auto fly = [&] {
        for (int i = next++; i < fights; i = next++) {
            Journey j;
            j.system = system, j.here = 0;
            j.fight = fight_in_peace(seed + static_cast<uint64_t>(i), tuning, false, system.places[0].place + kStart - kStation, {1, 0, 0, 0});
            j.fight.grid = grid;
            if (g_flies > 0) j.purse.parked[g_flies] = {.his = true, .arms = arms_built(kOwn[g_flies].kind)}, fighter_takes(j.purse, g_flies), fight_boards(j.fight, kOwn[g_flies].kind);
            Ship& his = *world_find(j.fight.world, j.fight.player);
            his.arms = arms_like(his.kind, arms);
            if (g_outfit) outfit_put(j.purse, *g_outfit), fight_boards(j.fight, kOwn[g_flies].kind), purse_fits(j.purse, tuning, *world_find(j.fight.world, j.fight.player));
            Ship& flown = *world_find(j.fight.world, j.fight.player);
            flown.missiles = missiles_full(tuning, flown, j.purse.racks);
            practice_begins(j, which);
            fight_joins(j.fight, j.fight.player, skill, 0);
            std::vector<Event> events;
            std::array<double, 5> many = {}, mine = {};
            double shoots = 0, empty = 0, heat = 0;
            while (!(j.practice.over > 0) && j.practice.since < 600) {
                events.clear(), practice_step(j, {}, events);
                for (const Pilot& p : j.fight.pilots) if (p.ship == j.fight.player) ++mine[static_cast<size_t>(p.aim)];
                if (const Ship* me = world_find(j.fight.world, j.fight.player)) shoots += j.fight.said.first || j.fight.said.second, empty += me->store < 0.05f, heat += me->overheated;
                ++many[std::min<size_t>(4, static_cast<size_t>(std::ranges::count_if(j.fight.pilots, [&](const Pilot& p) { return p.ship != j.fight.player && attacks(p); })))];
            }
            const std::lock_guard hold(lock);
            for (size_t k = 0; k < many.size(); ++k) at_once[k] += many[k], does[k] += mine[k];
            fires += shoots, dry += empty, hot += heat;
            if (!(j.practice.over > 0)) ++endless;
            else lasted.push_back(j.practice.took), j.practice.won ? (++won, took.push_back(j.practice.took), kept.push_back(j.practice.hull)) : void();
        }
    };
    std::vector<std::thread> all;
    for (int i = 0; i < threads; ++i) all.emplace_back(fly);
    for (std::thread& t : all) t.join();
    std::ranges::sort(took), std::ranges::sort(kept), std::ranges::sort(lasted);
    const auto middle = [](const std::vector<double>& v) { return v.empty() ? 0 : v[v.size() / 2]; };
    const double share = 100.0 * won / fights, steps = std::max(1.0, at_once[0] + at_once[1] + at_once[2] + at_once[3] + at_once[4]);
    double all_of_it = 0;
    for (const double t : took) all_of_it += t;
    const Practised out = {share, took.empty() ? 0 : all_of_it / static_cast<double>(took.size()), 100 * middle(kept), middle(lasted), endless.load()};
    if (!tells) return out;
    std::printf("%s: %.0f %% of %d won, median %.0f s, longest %.0f; winners keep %.0f %% of their hull; attacked by 0/1/2/3/4: %.0f/%.0f/%.0f/%.0f/%.0f %% of the time; %d without an end\n", practice_foes(which).name, share, fights,
                middle(lasted), lasted.empty() ? 0 : lasted.back(), 100 * middle(kept), 100 * at_once[0] / steps, 100 * at_once[1] / steps, 100 * at_once[2] / steps, 100 * at_once[3] / steps, 100 * at_once[4] / steps, endless.load());
    std::printf("    he waits %.0f, attacks %.0f, breaks off %.0f, helps %.0f, dodges %.0f %%; fires %.0f, empty %.0f, too hot %.0f %%\n", 100 * does[0] / steps, 100 * does[1] / steps, 100 * does[2] / steps, 100 * does[3] / steps, 100 * does[4] / steps, 100 * fires / steps, 100 * dry / steps, 100 * hot / steps);
    return out;
}
int practice(int which, int fights, uint64_t seed, float skill, int threads, const Tuning& tuning, const Arms& arms, double least, double most)
{
    const Practised is = practise(which, fights, seed, skill, threads, tuning, arms, true);
    if (is.share >= least && is.share <= most && is.endless == 0) return 0;
    std::printf("FAIL %.0f to %.0f %% should be won, and all should end\n", least, most);
    return 1;
}

// book-begin: fittings
constexpr int kSixGnats = 3;            // too quick for a lance, and the screen says so
// What fitting is worth, for each ship: is a choice felt, and does none of them decide everything?
int outfits(int fights, uint64_t seed, float skill, int threads, const Tuning& tuning, int only)
{
    int failed = 0;
    const std::optional<Outfit> wanted = g_outfit;
    const size_t many = wanted ? 1 : std::size(kOutfits);
    std::printf("won, and seconds until then, against:            %s", "");
    for (int which = 0; which < kTheNight; ++which) std::printf("%-13s", practice_foes(which).name);
    std::printf("\n");
    for (size_t ship = 0; ship < kOwnShips; ++ship) {
        if (only >= 0 && ship != static_cast<size_t>(only)) continue;
        g_flies = ship;
        const ShipKind kind = kOwn[ship].kind;
        const FitLoad most = load_most(tuning, kind);
        std::printf("%s: %d energy, %d t\n", kOwn[ship].name, most.energy, most.tonnes);
        std::vector<std::array<Practised, kTheNight>> all(many);
        std::vector<double> won(many), took(many), large(many);      // over all six; over the five that anybody wins; over all but the Gnats
        for (size_t o = 0; o < many; ++o) {
            g_outfit = wanted ? *wanted : outfit_named(tuning, kind, o);
            const FitLoad is = load_of(tuning, *g_outfit);
            const Fitted does = fitted_of(tuning, kind, *g_outfit);
            std::printf("  %-6s %2d energy %2d t, turns %.2f, fills %.2f ", wanted ? "" : kOutfits[o], is.energy, is.tonnes, static_cast<double>(does.agile), static_cast<double>(does.fills));
            for (int which = 0; which < kTheNight; ++which) {
                const Practised& p = all[o][static_cast<size_t>(which)] = practise(which, fights, seed, skill, threads, tuning, {}, false);
                std::printf(" %3.0f %% %3.0f s ", p.share, p.share > 0 ? p.took : p.lasted), won[o] += p.share / kTheNight, large[o] += which == kSixGnats ? 0 : p.share / (kTheNight - 1), took[o] += which < kTheNight - 1 ? p.took / (kTheNight - 1) : 0;
            }
            std::printf(" all %.0f %% %.0f s, hot %.1f s: %s\n", won[o], took[o], hot_after(tuning, kind, g_outfit->arms), outfit_words(*g_outfit).c_str());
        }
        g_outfit = wanted;
        if (wanted || fights < 20) continue;
        const auto demand = [&](bool holds, const std::string& what) { if (!holds) ++failed, std::printf("FAIL %s: %s\n", kOwn[ship].name, what.c_str()); };
        // So few fights stray by chance: a share of five times as many by 2 of 100.
        demand(large[1] >= large[0] - 2, "what is ready-made for a fight wins less than the ship as built, Gnats aside");
        // What waits on the way, for whoever has the one for trade or for long trips: nine of ten are won in any case, so it takes many fights to tell one from the other.
        std::array<double, 3> way = {};
        for (const size_t o : {0, 2, 3}) g_outfit = outfit_named(tuning, kind, o), way[o ? o - 1 : 0] = practise(1, 400, seed + 5000, skill, threads, tuning, {}, false).share;
        g_outfit = wanted;
        std::printf("  400 times %s: as built %.1f %%, for trade %.1f, for long trips %.1f\n", practice_foes(1).name, way[0], way[1], way[2]);
        for (const size_t o : {1, 2}) demand(way[o] >= way[0] - 3, std::string("what comes on the way is won less often with the one for ") + kOutfits[o + 1]);
        std::set<size_t> best;
        for (size_t which = 0; which < kTheNight; ++which) {
            size_t first = 0;
            for (size_t o = 1; o < many; ++o) if (const Practised &a = all[o][which], &b = all[first][which]; a.share > b.share + 2 || (a.share > b.share - 2 && a.took < b.took)) first = o;
            best.insert(first);
        }
        demand(best.size() > 1, "one fitting is the best in every fight");
        // As built and ready-made: whatever a sensible pilot flies. The extremes are there to be seen: nobody hunts Gnats with two lances and a rail gun, and no hand aims fixed mounts as ours do here.
        const auto apart = [&](size_t of) { const auto [quick, slow] = std::ranges::minmax(std::vector(took.begin(), took.begin() + static_cast<ptrdiff_t>(of))); return slow / quick; };
        std::printf("  the best of a fight: %zu different ones; the slowest needs %.2f times as long as the quickest, with the extremes %.2f\n", best.size(), apart(1 + kReady), apart(many - 1));
        demand(apart(1 + kReady) < (fights < 100 ? 2.2 : 2.0), "one is more than twice as quick as another");       // with few fights there is some room for chance
    }
    return failed ? 1 : 0;
}
// book-end: fittings

}   // namespace

int main(int argc, char** argv)
{
    int fights = 100, seeds = 1, threads = 4, ships = 0, hulls = 1;         // hulls=0: as if nobody had measured the ships
    long long seed = 1, trace = -1;
    int practises = -1, table = 0, only = -1;
    std::string wants;
    double skill = 0.5, seconds = 60, least = -1, most = 101;
    std::string file, record;
    bool good = true;
    for (int i = 1; i < argc; ++i) {
        const std::string word = argv[i];
        const size_t equals = word.find('=');
        const std::string name = word.substr(0, equals), value = equals == std::string::npos ? "" : word.substr(equals + 1);
        const auto number = [&](auto& out) { return std::from_chars(value.data(), value.data() + value.size(), out).ptr == value.data() + value.size() && !value.empty(); };
        if (name == "fights") good &= number(fights);
        else if (name == "seed") good &= number(seed);
        else if (name == "seeds") good &= number(seeds);
        else if (name == "threads") good &= number(threads);
        else if (name == "ships") good &= number(ships);
        else if (name == "practice") good &= number(practises) && practises >= 0 && practises < 12 && practises != kTheNight;
        else if (name == "flies") good &= number(g_flies) && g_flies < kOwnShips, only = static_cast<int>(g_flies);
        else if (name == "outfits") good &= number(table) && table > 0;
        else if (name == "outfit") wants = value;
        else if (name == "trace") good &= number(trace);
        else if (name == "skill") good &= number(skill);
        else if (name == "seconds") good &= number(seconds);
        else if (name == "won") good &= std::sscanf(value.c_str(), "%lf,%lf", &least, &most) == 2;
        else if (name == "tuning") file = value;
        else if (name == "hulls") good &= number(hulls);
        else if (name == "arms") {                // as in Arms: laser, gun, missiles, each 0 to 2
            unsigned l = 0, g = 0, m = 0;
            good &= std::sscanf(value.c_str(), "%u,%u,%u", &l, &g, &m) == 3 && l < kArmsOfEach && g < kArmsOfEach && m < kArmsOfEach;
            g_arms = arms_with(static_cast<Gun>(l), arms_with(static_cast<Gun>(3 + g), {.missile = static_cast<uint8_t>(m)}));
        }
        else if (name == "made") good &= number(g_made);
        else if (name == "purse") good &= number(g_purse);
        else if (name == "more") good &= number(g_more);
        else if (name == "ship" || name == "kinds") {
            for (size_t at = 0; at < value.size();) {
                const size_t end = std::min(value.find(',', at), value.size());
                size_t kind = 0;
                while (kind < kShipKinds && value.substr(at, end - at) != ship_word(kind)) ++kind;
                if (kind == kShipKinds) { good = false; break; }
                if (name == "ship") g_his = static_cast<ShipKind>(kind); else g_kinds.push_back(static_cast<ShipKind>(kind));
                at = end + 1;
            }
        }
        else if (name == "record") record = value;
        else good = false;
    }
    if (!good || fights < 1 || seeds < 1 || threads < 1 || skill < 0 || skill > 1) {
        std::printf("usage: check_fight [fights=100] [seed=1] [seeds=1] [skill=0.5] [threads=4] [won=40,60] [trace=N] [ships=N seconds=60] [record=<file>] [tuning=<file>] [hulls=1] [arms=0,0,0]\n");
        return 2;
    }
    Tuning tuning;
    const std::filesystem::path path = file.empty() ? std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game" / "tuning.txt" : path_from_text(file);
    if (const std::string problem = tuning_load(path, tuning); !problem.empty()) {
        std::printf("FAIL %s: %s\n", path_text(path).c_str(), problem.c_str());
        return 1;
    }
    if (hulls)
        if (const std::string problem = hulls_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game" / "hulls", tuning.hulls); !problem.empty()) return std::printf("FAIL %s\n", problem.c_str()), 1;
    if (!wants.empty()) {
        const ShipKind kind = kOwn[g_flies].kind;
        unsigned v[10] = {};
        if (const auto known = std::ranges::find(kOutfits, wants); known != std::end(kOutfits)) g_outfit = outfit_named(tuning, kind, static_cast<size_t>(known - std::begin(kOutfits)));
        else if (std::sscanf(wants.c_str(), "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8, v + 9) == 10 && std::ranges::all_of(v, [](unsigned x) { return x < 3; })) {
            g_outfit = outfit_built(kind);
            for (size_t slot = 0; slot < 3; ++slot) arm_put(g_outfit->arms, slot, static_cast<uint8_t>(v[slot]));
            for (size_t slot = 0; slot < 2; ++slot) if (!built_in(g_outfit->arms, slot)) g_outfit->arms.guns[slot].fixed = v[3 + slot] > 0;
            arms_pair(g_outfit->arms);
            for (size_t i = 0; i < kParts; ++i) g_outfit->steps[i] = static_cast<int>(v[5 + i]);
        } else return std::printf("there is no outfit '%s'\n", wants.c_str()), 2;
        const FitLoad is = load_of(tuning, *g_outfit), most = load_most(tuning, kind);
        std::printf("%s: %s; %d of %d energy, %d of %d t\n", kOwn[g_flies].name, outfit_words(*g_outfit).c_str(), is.energy, most.energy, is.tonnes, most.tonnes);
    }
    if (table > 0) return outfits(table, static_cast<uint64_t>(seed), static_cast<float>(skill), threads, tuning, only);
    if (practises >= 0) return practice(practises, fights, static_cast<uint64_t>(seed), static_cast<float>(skill), threads, tuning, g_arms, least, most);
    if (ships > 0) return how_long_a_step_takes(ships, seconds, tuning);
    if (trace >= 0 || !record.empty()) {
        Recording recording;
        const Report r = one_fight(static_cast<uint64_t>(trace >= 0 ? trace : seed), tuning, static_cast<float>(skill), trace >= 0, &recording);
        std::printf("%s after %.1f s\n", r.won ? "won" : "lost", r.length);
        for (const auto& [what, where] : r.wrong) std::printf("FAIL %s (%s)\n", what.c_str(), where.c_str());
        if (!record.empty()) {
            std::ofstream out(path_from_text(record), std::ios::binary);
            if (!fight_record(out, recording)) return std::printf("FAIL %s cannot be written\n", record.c_str()), 1;
        }
        return r.wrong.empty() ? 0 : 1;
    }

    // The fights of seed s are those with the numbers s * 1000000 + i.
    std::vector<Report> reports(static_cast<size_t>(fights) * static_cast<size_t>(seeds));
    std::atomic<size_t> next = 0;
    std::vector<std::thread> workers;
    for (int t = 0; t < threads; ++t)
        workers.emplace_back([&] {
            for (size_t i; (i = next++) < reports.size();)
                reports[i] = one_fight((static_cast<uint64_t>(seed) + i / static_cast<size_t>(fights)) * 1000000 + i % static_cast<size_t>(fights), tuning, static_cast<float>(skill), false);
        });
    for (std::thread& t : workers) t.join();

    std::vector<double> lengths, lengths_won, quiet, hull, shots[kWaves];
    int won = 0, rocks = 0, missiles = 0, hits = 0, friends = 0, to_rocks = 0;
    double attacked = 0, close = 0, among = 0, away = 0, hidden = 0;
    std::map<std::string, std::pair<int, std::string>> wrong;
    const Report* quietest = &reports[0];
    for (const Report& r : reports) {
        won += r.won, rocks += r.rocks, missiles += r.missiles, hits += r.missiles_hit, friends += r.friends_left, to_rocks += r.lost_to_rocks;
        away += r.away, hidden += r.hidden;
        attacked += r.shot_at, close += r.enemy_close, among += r.rock_close;
        lengths.push_back(r.length), quiet.push_back(r.quiet);
        if (r.won) lengths_won.push_back(r.length), hull.push_back(r.hull);
        for (size_t w = 0; w < r.first_shot.size() && w < kWaves; ++w) shots[w].push_back(r.first_shot[w]);
        if (r.quiet > quietest->quiet) quietest = &r;
        for (const auto& [what, where] : r.wrong) {
            auto& [often, first] = wrong[what];
            if (often++ == 0) first = where;
        }
    }
    const double all = static_cast<double>(reports.size()), share = 100 * won / all;
    std::printf("%zu fights, skill %.2f: %.1f %% won\n", reports.size(), skill, share);
    std::printf("length: median %.0f s, 1 of 10 below %.0f, 1 of 10 above %.0f; of those won %.0f; longest %.0f\n", middle_of(lengths), middle_of(lengths, 0.1), middle_of(lengths, 0.9), middle_of(lengths_won), middle_of(lengths, 1));
    for (int w = 0; w < kWaves; ++w) std::printf("wave %d: in %zu fights, its first shot after %.1f s (median), %.1f at the latest\n", w + 1, shots[w].size(), middle_of(shots[w]), middle_of(shots[w], 1));
    std::printf("longest time without action within 3 km: median %.1f s, at worst %.1f (seed %llu, until %.0f s)\n", middle_of(quiet), quietest->quiet, static_cast<unsigned long long>(quietest->seed), quietest->quiet_at);
    std::printf("the player is attacked for %.0f %% of the time and has an enemy within 1 km for %.0f %%; winners keep %.0f %% of their hull, and %.1f friends are left\n", 100 * attacked / all, 100 * close / all, 100 * middle_of(hull), friends / all);
    std::printf("a fight has %.1f missiles, of which %.0f %% hit; %.1f times somebody hits a rock hard, %.2f ships are lost that way\n", missiles / all, missiles ? 100.0 * hits / missiles : 0, rocks / all, to_rocks / all);

    std::printf("the player has a large rock within 300 m for %.0f %% of the time; ", 100 * among / all);
    std::printf("whoever breaks off has a rock between him and the other for %.0f %% of that time\n", 100 * hidden / std::max(away, 1.0));
    for (const auto& [what, found] : wrong) std::printf("FAIL %s, in %d fights; first in seed %s\n", what.c_str(), found.first, found.second.c_str());
    int failed = static_cast<int>(wrong.size());
    const auto demand = [&](bool holds, const char* what) {
        if (!holds) ++failed, std::printf("FAIL %s\n", what);
    };
    if (least >= 0) {
        demand(share >= least && share <= most, "as many fights won as asked for");
        demand(middle_of(lengths) >= 120 && middle_of(lengths) <= 300, "two to five minutes, in the median");       // 173 s, until raiders' shields came back slowly (2026-12-30): 141 since
        for (const std::vector<double>& w : shots) demand(!w.empty() && middle_of(w, 1) <= 20, "a wave shoots for the first time after 20 s at the latest");
        demand(among / all >= 0.4, "the fight happens among rocks");            // 49 % since whoever waits for his turn does so before the player, and not behind a rock
        demand(quietest->quiet < 30, "never 30 s without action");
    }
    return failed ? 1 : 0;
}
