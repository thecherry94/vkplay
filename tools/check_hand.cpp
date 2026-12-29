// Can a person hit anything? A made-up hand flies the player's ship through the same pointer, camera and help as a real one (scenes/space/steering.h): it sees everything a quarter of a second late,
// its mouse glides after what it sees, and it trembles. Whole fights, without a picture.
//   check_hand [fights=60] [seed=1] [late=0.22] [slow=0.14] [trembles=0.6] [helps_all=3] [helps_none=6.5] [at_least=N] [tuning=<file>] [hulls=1]
//       late: seconds; slow: seconds until its mouse has done two thirds of a way; trembles: degrees; at_least: per cent of the laser's time that has to hit, or this fails
// It is no person. What it is good for is the difference between two sets of numbers.
#include "game/fight.h"
#include "game/sim/touch.h"
#include "scenes/space/hud.h"
#include "scenes/space/steering.h"

#include "base/camera.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

struct Numbers {
    int fights = 60, seed = 1, hulls = 1;       // hulls=0: ships are three balls in a row, and their shields one large one
    double late = 0.22, slow = 0.14, trembles = 0.6, at_least = 0;
    float helps_all = -1, helps_none = -1;
};
struct Count {
    double laser = 0, laser_hits = 0;           // seconds
    double close = 0, seconds = 0;              // with the target within 900 m and in the picture
    double visible = 0;                         // somebody within 1000 m, and no rock before him
    std::map<std::string, double> why;          // the laser misses: seconds, by reason
    int shots = 0, shot_hits = 0, won = 0, lost = 0, kills = 0;
    std::vector<double> first_kill, length;
};

constexpr double kPicture = 1 / 60.0;

void fly(uint64_t seed, const Tuning& tuning, const Numbers& n, Count& c)
{
    Fight fight = fight_begin(seed, tuning, false);
    ChaseCamera camera;
    const Ship* me = world_find(fight.world, fight.player);
    chase_begin(camera, me->place, me->facing, false);
    uint64_t chance = seed * 77 + 5;
    glm::vec2 pointer = {}, tremble = {}, tremble_to = {};
    double until = 0;
    std::deque<glm::vec2> seen;                 // where it would like to have the pointer, picture by picture
    uint32_t target = 0;
    bool killed = false;
    double looks_again = 0;
    bool weapons_out = false;
    for (double t = 0; t < 600 && fight.state == Fight::State::Runs; t += kPicture) {
        me = world_find(fight.world, fight.player);
        if (!me) break;
        // Twice a second it looks whether somebody else is easier to hit: close, before it, and not behind a rock.
        const auto seen_from_here = [&](const Ship& s) {
            const glm::dvec3 to = s.place - me->place;
            const auto length = static_cast<float>(glm::length(to));
            return ray_to_rock(fight.grid, me->place, glm::normalize(to), length) >= length - 1;
        };
        if (!world_find(fight.world, target) || t >= looks_again) {
            looks_again = t + 0.5;
            const uint32_t had = target;
            target = 0;
            double least = 1e30;
            for (const Ship& s : fight.world.ships) {
                if (s.side == me->side) continue;
                const glm::dvec3 to = s.place - me->place;
                const double cost = glm::length(to) * (2 - glm::dot(glm::normalize(to), nose_of(*me))) * (seen_from_here(s) ? 1 : 2.5) * (s.id == had ? 0.7 : 1);
                if (cost < least) least = cost, target = s.id;
            }
        }
        const Ship* foe = world_find(fight.world, target);
        Controls controls;
        glm::vec2 wish = {};
        double away = 1e9;
        const bool guns = foe && foe->shield <= 0;
        if (foe) {
            // A person sees the picture, so he aims at the mark for the gun, or at the ship.
            const glm::mat3 turned = glm::mat3_cast(glm::quat(camera.facing));
            const glm::mat4 vp = camera_projection(camera.fov_y, 16 / 9.0f) * glm::mat4(glm::transpose(turned));
            const glm::dvec3 at = guns ? foe->place + foe->speed * (glm::distance(foe->place, me->place) / static_cast<double>(tuning.gun.speed)) - me->speed * (glm::distance(foe->place, me->place) / static_cast<double>(tuning.gun.speed)) : foe->place;
            const EdgeMark mark = edge_mark(vp, glm::vec3(at - camera.place), {16 / 9.0f * 2, 2}, 0.02f);
            wish = {mark.at.x - 16 / 9.0f, 1 - mark.at.y};
            away = glm::distance(foe->place, me->place);
            if (!mark.inside) wish *= 0.9f;
            else if (away < 900) c.close += kPicture;
        }
        seen.push_back(wish);
        const auto behind = static_cast<size_t>(n.late / kPicture);
        const glm::vec2 believed = seen.size() > behind ? seen[seen.size() - 1 - behind] : glm::vec2(0);
        if (seen.size() > 200) seen.pop_front();
        if (t > until) {
            const float size = static_cast<float>(std::tan(glm::radians(n.trembles)) / std::tan(glm::radians(30.0)));
            tremble_to = size * glm::vec2(chance_in(chance, -1, 1), chance_in(chance, -1, 1));
            until = t + chance_in(chance, 0.08, 0.3);
        }
        tremble += (tremble_to - tremble) * 0.25f;
        pointer += (believed - pointer) * static_cast<float>(1 - std::exp(-kPicture / n.slow));
        controls.pointer = pointer + tremble;

        const bool visible = foe && seen_from_here(*foe);
        c.visible += visible && away < 1000 ? kPicture : 0;
        const bool looks_at_it = visible && glm::distance(believed, pointer) < 0.16f && glm::length(believed) < 0.75f;
        controls.buttons[0] = looks_at_it && !guns && away < 1400 && !me->overheated;
        controls.buttons[1] = looks_at_it && guns && away < 1400;
        if (away > 450) controls.held.set('W');
        if (away < 200) controls.held.set('S');
        if (away > 1500 && foe) controls.held.set(Controls::Shift);

        const Aimed aimed = aim_from_pointer(fight.world, *me, camera, controls.pointer, target, controls.buttons[1] && !controls.buttons[0], fight.tuning);
        ShipInput input = input_from(controls, aimed.aim);
        input.armed = weapons_out |= input.armed;               // as in the game: the first trigger puts them out, and there they stay
        // Why it will miss, if it does.
        const uint32_t foe_id = foe ? foe->id : 0;
        double beside = 0, off_nose = 0;
        bool hidden = false;
        const bool overheated = me->overheated;
        if (foe) {
            const glm::dvec3 ray = camera.facing * glm::normalize(glm::dvec3(controls.pointer * std::tan(glm::radians(camera.fov_y) / 2), -1)), off = foe->place - me->place;
            const auto degrees = [](const glm::dvec3& a, const glm::dvec3& b) { return glm::degrees(std::acos(std::clamp(glm::dot(glm::normalize(a), glm::normalize(b)), -1.0, 1.0))); };
            beside = degrees(ray, foe->place - camera.place), off_nose = degrees(nose_of(*me), off);
            hidden = ray_to_rock(fight.grid, me->place, glm::normalize(off), static_cast<float>(glm::length(off))) < static_cast<float>(glm::length(off)) - 1;
        }
        std::vector<Event> events;
        const uint32_t enemies_before = static_cast<uint32_t>(std::ranges::count_if(fight.world.ships, [](const Ship& s) { return s.side == kTheirs; }));
        for (int i = 0; i < 2; ++i) fight_step(fight, input, events);
        bool hits = false;
        for (const Event& e : events) {
            if (e.ship == fight.player && e.what == Event::What::Laser && e.other != 0) hits = true;
            if (e.ship == fight.player && e.what == Event::What::GunShot) ++c.shots;
            if (e.other == fight.player && !controls.buttons[0] && (e.what == Event::What::HitShield || e.what == Event::What::HitHull)) ++c.shot_hits;
        }
        if (controls.buttons[0]) c.laser += kPicture, c.laser_hits += hits ? kPicture : 0;
        if (controls.buttons[0] && !hits && foe_id) {
            const char* why = overheated ? "too hot" : off_nose > static_cast<double>(kAimCone) ? "beyond the cone of the weapons" : hidden ? "a rock is in between" : beside > 15 ? "pointer over 15 degrees beside" : beside > 9 ? "9 to 15" : beside > 4.5 ? "4.5 to 9" : beside > 2 ? "2 to 4.5" : "below 2";
            c.why[why] += kPicture;
        }
        if (std::ranges::count_if(fight.world.ships, [](const Ship& s) { return s.side == kTheirs; }) < enemies_before) {
            if (!std::exchange(killed, true)) c.first_kill.push_back(t);
            ++c.kills;
        }
        if ((me = world_find(fight.world, fight.player)) != nullptr) chase_step(camera, me->place, me->facing, me->boosts, false, static_cast<float>(kPicture));
        c.seconds += kPicture;
    }
    c.won += fight.state == Fight::State::Won, c.lost += fight.state == Fight::State::Lost;
    c.length.push_back(static_cast<double>(fight.world.step) * kStep);
}

double middle(std::vector<double> v)
{
    if (v.empty()) return 0;
    std::ranges::sort(v);
    return v[v.size() / 2];
}

}   // namespace

int main(int argc, char** argv)
{
    Numbers n;
    std::string file = VKPLAY_SOURCE_ASSETS "/game/tuning.txt";
    const std::map<std::string, std::function<void(double)>> words = {
        {"fights", [&](double v) { n.fights = static_cast<int>(v); }}, {"seed", [&](double v) { n.seed = static_cast<int>(v); }}, {"late", [&](double v) { n.late = v; }}, {"slow", [&](double v) { n.slow = v; }},
        {"trembles", [&](double v) { n.trembles = v; }}, {"helps_all", [&](double v) { n.helps_all = static_cast<float>(v); }}, {"helps_none", [&](double v) { n.helps_none = static_cast<float>(v); }}, {"at_least", [&](double v) { n.at_least = v; }}, {"hulls", [&](double v) { n.hulls = static_cast<int>(v); }}};
    for (int i = 1; i < argc; ++i) {
        const std::string word = argv[i];
        const size_t is = word.find('=');
        if (word.starts_with("tuning=")) {
            file = word.substr(7);
            continue;
        }
        const auto found = words.find(word.substr(0, is));
        if (is == std::string::npos || found == words.end()) return std::printf("check_hand: what is '%s'?\n", argv[i]), 2;
        found->second(std::atof(word.c_str() + is + 1));
    }
    Tuning tuning;
    if (const std::string problem = tuning_load(file, tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (n.hulls > 0)
        if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (n.helps_all >= 0) tuning.hand.helps_all = n.helps_all;
    if (n.helps_none >= 0) tuning.hand.helps_none = n.helps_none;

    std::vector<Count> counts(2);
    std::vector<std::thread> threads;
    for (size_t k = 0; k < counts.size(); ++k) {
        threads.emplace_back([&, k] { for (int i = static_cast<int>(k); i < n.fights; i += static_cast<int>(counts.size())) fly(static_cast<uint64_t>(n.seed + i), tuning, n, counts[k]); });
    }
    for (std::thread& t : threads) t.join();
    Count c = counts[0];
    for (size_t k = 1; k < counts.size(); ++k) {
        const Count& o = counts[k];
        c.laser += o.laser, c.laser_hits += o.laser_hits, c.close += o.close, c.visible += o.visible, c.seconds += o.seconds, c.shots += o.shots, c.shot_hits += o.shot_hits, c.won += o.won, c.lost += o.lost, c.kills += o.kills;
        for (const auto& [why, seconds] : o.why) c.why[why] += seconds;
        c.first_kill.insert(c.first_kill.end(), o.first_kill.begin(), o.first_kill.end()), c.length.insert(c.length.end(), o.length.begin(), o.length.end());
    }
    const double laser = 100 * c.laser_hits / std::max(c.laser, 1e-9);
    std::printf("%d fights, a hand that is %.2f s late and trembles by %.1f degrees, help from %.1f to %.1f degrees\n", n.fights, n.late, n.trembles, static_cast<double>(tuning.hand.helps_all), static_cast<double>(tuning.hand.helps_none));
    std::printf("  the laser hits in %.0f %% of its time (%.0f s a fight), the gun with %.0f %% of its shots (%.0f a fight)\n", laser, c.laser / n.fights, 100.0 * c.shot_hits / std::max(c.shots, 1), static_cast<double>(c.shots) / n.fights);
    for (const auto& [why, seconds] : c.why) std::printf("    misses: %-32s %3.0f %% of the time it fires\n", why.c_str(), 100 * seconds / c.laser);
    std::printf("  an enemy in the picture and within 900 m: %.0f %% of the time; somebody within 1000 m without a rock before him: %.0f %%\n", 100 * c.close / c.seconds, 100 * c.visible / c.seconds);
    std::printf("  each minute it hits for %.1f s with the laser and with %.1f shots\n", 60 * c.laser_hits / c.seconds, 60 * c.shot_hits / c.seconds);
    std::printf("  won %d, lost %d; the first enemy gone after %.0f s, a fight takes %.0f s (medians)\n", c.won, c.lost, middle(c.first_kill), middle(c.length));
    if (laser < n.at_least) return std::printf("FAIL the laser has to hit in %.0f %% of its time\n", n.at_least), 1;
    return 0;
}
