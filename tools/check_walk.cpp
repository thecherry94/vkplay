// Can one walk in a scene? Several walkers (base/walker.h) go wherever chance sends them, for a long time and always
// the same way, on the CPU. None may get into a wall, below the ground, or stuck for good.
//   check_walk <scene.gltf|world.txt> [minutes=60] [seed=1] [break=N] from=x,y,z [from=...] [trace=N after=seconds]
//   check_walk <scene.gltf> people=1 from=... [make_way=1]     one of them among the people of people.txt, who go on walking, or step aside
//   check_walk <scene.gltf> people=1 into=N [make_way=1] [fast=0]     he runs straight at somebody, at N places: how long is he held up?
//   check_walk <scene.gltf> walk=<file>       somebody who follows a script (vkplay --walk), and where he is every half second
//   check_walk <scene.gltf> camera=x,y,z,yaw,pitch path=walk:0,1 frames=120       where vkplay with the same words ends
// area=x,z,x,z: where they want to go; without it, up to 20 m from where they begin. minutes: of all walkers together. from: where the eyes of one are at the beginning. trace: which of them to print, frame by frame.
#include "felt_scene.h"

#include "base/going_round.h"
#include "base/log.h"
#include "base/people.h"
#include "base/platform.h"
#include "base/walker.h"
#include "base/world_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

using glm::vec2;
using glm::vec3;

namespace {

constexpr int kRate = 60;
constexpr float kDt = 1.0f / kRate;
constexpr double kStuck = 180;           // seconds in the same place
constexpr float kPlace = 1.5f;           // metres: how large a place is
double g_trace_from = 0;

struct Scene {
    FeltScene felt;
    vec3 min = vec3(1e9f), max = vec3(-1e9f);        // where one wants to go
};

struct Report {
    std::map<std::string, std::pair<int, std::string>> wrong;     // what, how often, where first
    std::set<std::pair<int, int>> places;                         // squares of a metre he has been to
    double seconds = 0, metres = 0, slowest = 0;
    vec3 slowest_at = {};
    int put_back = 0, freed = 0, jumps = 0, close = 0, turns = 0, trembles = 0;
    std::string trembled_at;
    float highest = -1e9f, closest = 9;
    int meetings = 0;                                             // how often somebody was closer to his eyes than 40 cm
    float apart = 9, nearest = 0.4f;                              // from somebody: now, and at worst
    std::string what;                                             // that came so close, by its material

    void tell(const std::string& what, double time, const Walker& w, const CameraPose& pose)
    {
        auto& [often, where] = wrong[what];
        if (often++ > 0) return;
        char text[200];
        std::snprintf(text, sizeof text, "after %.2f s at --camera %s, feet %.3f", time, format_camera_pose(pose).c_str(), w.feet.y);
        where = text;
    }
};

// Somebody who wants to go somewhere, gives up after a while, and tries another way when he does not get on.
struct Mind {
    std::mt19937 dice;
    vec2 goal = {};
    double until = 0, aside_until = 0;
    float aside = 0;
    double rests_until = 0;
    bool runs = false, kneels = false;
    vec2 was = {};
    double looked = 0;

    // Not std::uniform_real_distribution: its numbers differ from one compiler to another.
    float in(float a, float b) { return a + (b - a) * static_cast<float>(dice() >> 8) / 16777216.0f; }

    FlyInput keys(double time, const Scene& scene, const Walker& w, const CameraPose& pose)
    {
        const vec2 here = {w.feet.x, w.feet.z};
        if (time >= until || glm::distance(goal, here) < 1) {
            goal = {in(scene.min.x, scene.max.x), in(scene.min.z, scene.max.z)};
            if (dice() % 3) goal = glm::clamp(here + vec2{in(-15, 15), in(-15, 15)}, vec2(scene.min.x, scene.min.z), vec2(scene.max.x, scene.max.z));      // braces: from left to right with every compiler
            until = time + in(5, 40);
            runs = dice() % 3 == 0;
            if (dice() % 6 == 0) rests_until = time + in(0.2f, 3);
        }
        FlyInput input;
        if (time > looked + 1.5) {
            if (glm::distance(was, here) < 0.6f && time > rests_until) {
                aside = in(-170, 170), aside_until = time + in(0.5f, 5);
                input.jump = dice() % 2;
                kneels = dice() % 4 == 0;
                if (dice() % 4 == 0) until = time;            // or somewhere else
            }
            was = here, looked = time;
        }
        if (time < rests_until) return input;
        const vec2 way = goal - here;
        const float wants = glm::degrees(std::atan2(-way.x, -way.y)) + (time < aside_until ? aside : 0);
        input.look = {std::clamp(std::remainder(wants - pose.yaw, 360.0f), -4.0f, 4.0f), 0};
        input.move = {0, 0, 1};
        input.fast = runs;
        input.kneel = kneels && time < aside_until;
        return input;
    }
};

double g_clock = 0;           // clock=: the moment of the people's round in which he begins
bool g_trace_people = false;   // tell=1: who is close to him, and what they are about to do
void tell_people(const People& people, const GoingRound& round, double time, const Walker& w)
{
    for (size_t n = 0; n < people.persons.size(); ++n) {
        const Person& p = people.persons[n];
        const Going& g = round.each[n];
        const OnWay on = person_on_way(people, p, time + g_clock - g.late);
        vec3 there = on.at;
        if (on.way != kNoNode) {
            const glm::vec4 at = p.ways[on.way](on.ahead);
            there = vec3(at) + detour_at(g.detours, on.way, on.ahead, p.ways[on.way]) * vec3(std::cos(at.w), 0, -std::sin(at.w));
        }
        const float away = glm::distance(vec2(there.x, there.z), vec2(w.feet.x, w.feet.z));
        if (away > 1.6f) continue;
        const GoingRound::Mind& m = round.minds[n];
        std::printf("%6.2f he %.2f %.2f, %.1f m/s | %s %.2f %.2f, %.2f m away, late %.2f brakes %.2f waits %.2f back %.2f still %.2f", time, w.feet.x, w.feet.z, glm::length(vec2(w.velocity.x, w.velocity.z)), p.name.c_str(), there.x, there.z, away, g.late, m.brakes, m.waits, m.back, g.still);
        for (const Detour& d : g.detours) std::printf(" [%.2f m ahead: %.2f aside, stepped %.2f]", d.middle - on.ahead, d.aside, d.stepped);
        std::puts("");
    }
}

Report walk(Scene& scene, vec3 from, double seconds, uint32_t seed, uint32_t mistake, bool trace, const std::vector<CameraKey>& way, bool people, bool make_way)
{
    Report report;
    CameraPose pose = {.position = from};
    if (!way.empty()) pose = way.front().pose;
    Walker w = walker_begin(pose);
    w.mistake = mistake;
    Mind mind{.dice = std::mt19937(seed)};
    std::array<WorldRay, kWalkerRays> asked[2];
    std::vector<WorldHit> hits(kWalkerRays);
    vec3 before = from, place = from, last = from;
    double since = 0, stood = 0;
    int close_for = 0, sunk_for = 0;
    vec3 was = from, last_way = {};
    double turned[6] = {-1, -1, -1, -1, -1, -1};
    // Whom people go round: himself, as the program does it, once a frame.
    GoingRound round;
    std::vector<Going> two_ago, one_ago;
    if (make_way) round = going_round(*scene.felt.model.animation.people), one_ago = two_ago = round.each;
    for (uint64_t frame = 0; static_cast<double>(frame) * kDt < seconds; ++frame) {
        const double time = static_cast<double>(frame) * kDt;
        auto& slot = asked[frame % 2];
        // The answers show everybody as they were when he asked.
        if (make_way) {
            two_ago = one_ago, one_ago = round.each;
            const People& everybody = *scene.felt.model.animation.people;
            vec3 below(0);
            going_round_step(round, everybody, time + g_clock, visitor_below(everybody, pose.position, below) ? &below : nullptr, mistake);
        }
        if (people && frame >= 2) felt_scene_move(scene.felt, time - 2 * kDt + g_clock, w.feet, 4, make_way ? &two_ago : nullptr);
        if (frame >= 2) {
            for (uint32_t i = 0; i < kWalkerRays; ++i) hits[i] = felt_answer(scene.felt, slot[i]);
            walker_learn(w, slot, hits);
        }
        const bool stands = w.stands;
        const FlyInput keys = !way.empty() ? (frame < 2 ? FlyInput{} : walker_follow(way, static_cast<float>(time), pose)) : frame < 4 ? FlyInput{} : mind.keys(time, scene, w, pose);
        const WalkerFate fate = walker_step(w, keys, pose, kDt);
        walker_rays(w, slot);
        report.jumps += stands && !w.stands && w.velocity.y > 0;
        report.metres += glm::distance(vec2(last.x, last.z), vec2(w.feet.x, w.feet.z));
        report.highest = std::max(report.highest, w.stands ? w.feet.y : -1e9f);
        last = w.feet;
        report.places.insert({static_cast<int>(std::floor(w.feet.x)), static_cast<int>(std::floor(w.feet.z))});
        if (fate != WalkerFate::Fine) {
            ++report.put_back;
            before = pose.position, place = w.feet, since = time;
            continue;
        }
        if (trace && time > g_trace_from) std::printf("%8.3f %s eyes %.4f %.4f %.4f feet %.3f %.2f %s walls %u ground %u ceiling %.2f\n", time, format_camera_pose(pose).c_str(), pose.position.x, pose.position.y, pose.position.z, w.feet.y, w.velocity.y, w.stands ? "" : "in the air", w.wall_count, w.ground_count, w.ceiling);

        if (!way.empty() && frame % 30 == 0) {
            const vec3 meant = camera_flight_pose(way, static_cast<float>(time)).position;
            std::printf("%5.1f s: %7.2f %6.3f %7.2f, %.2f m from where he is meant to be, %.2f m/s, %u pieces of wall\n", time, w.feet.x, w.feet.y, w.feet.z,
                        glm::distance(vec2(meant.x, meant.z), vec2(w.feet.x, w.feet.z)), glm::length(vec2(w.velocity.x, w.velocity.z)), w.wall_count);
        }

        if (make_way && g_trace_people && frame % 15 == 0) tell_people(*scene.felt.model.animation.people, round, time, w);
        // book-begin: never
        // Trembling: six times back and forth within a second, by more than 5 mm in a frame. A little of it is left where he
        // is wedged in between crooked things and goes on pushing.
        const vec3 way = (pose.position - was) * vec3(1, 0, 1);
        if (frame > 4 && glm::length(way) > 5e-3f && glm::length(last_way) > 5e-3f && glm::dot(way, last_way) < 0) {
            ++report.turns;
            if (time - turned[report.turns % 6] < 1 && report.trembles++ == 0) report.trembled_at = format_camera_pose(pose);
            turned[report.turns % 6] = time;
        }
        was = pose.position, last_way = way;
        // Nothing may stay closer to his eyes than the near plane. Its corners are 15.5 cm away: what is closer than that, such
        // as a rod that slips between the rays, or a wall where he has fallen in behind a counter, is counted.
        if (frame % 4 == 0) {
            RayHit closest{.t = 0.155f};
            for (int k = 0; k < 26; ++k) {
                const int n = k < 13 ? k : k + 1;
                const vec3 d = glm::normalize(vec3(n % 3 - 1, n / 3 % 3 - 1, n / 9 - 1));
                if (const RayHit hit = ray_nearest(scene.felt.stays, pose.position, d, 0, closest.t); hit.found) closest = hit;
            }
            close_for = closest.found && closest.t < 0.10f ? close_for + 1 : 0;
            if (closest.found) {
                const ModelData& m = scene.felt.model;
                ++report.close;
                if (close_for >= 3) report.tell("his eyes are too close to something", time, w, pose);
                report.closest = std::min(report.closest, closest.t);
                report.what = m.materials[m.primitives[m.instances[ray_triangle(scene.felt.stays, closest).instance].primitive].material].name;
            }
            // Nor may there have been anything between here and where he was.
            const float way = glm::distance(before, pose.position);
            if (way > 1e-4f && ray_is_blocked(scene.felt.stays, before, (pose.position - before) / way, 0, way)) report.tell("he went through something", time, w, pose);
            before = pose.position;
        }
        // The ground is under his feet, not above them; and whoever stands, stands on something.
        stood = w.stands ? stood + kDt : 0;
        if (stood > 0.5 && frame % 4 == 0) {
            const RayHit below = ray_nearest(scene.felt.stays, pose.position, {0, -1, 0}, 0, 100);
            const float ground = below.found ? pose.position.y - below.t : -1e9f;
            sunk_for = ground > w.feet.y + kStepUp ? sunk_for + 1 : 0;         // for a moment, on the ramp between two crates, he may be
            if (sunk_for >= 3) report.tell("he is in the ground", time, w, pose);
            float highest = ground;
            for (int k = 0; k < 96 && highest < w.feet.y - 0.45f; ++k) {
                const float a = static_cast<float>(k) * 2.399963f, r = 0.24f * std::sqrt(static_cast<float>(k + 1) / 96.0f);
                const RayHit there = ray_nearest(scene.felt.stays, w.feet + vec3(r * std::cos(a), 0.5f, r * std::sin(a)), {0, -1, 0}, 0, 100);
                if (there.found) highest = std::max(highest, w.feet.y + 0.5f - there.t);
            }
            if (highest < w.feet.y - 0.45f) report.tell("he stands on nothing", time, w, pose);
        }
        // book-end: never
        if (people && frame >= 2) {
            // And here they are now. None may be in his eyes.
            felt_scene_move(scene.felt, time + g_clock, w.feet, 4, make_way ? &round.each : nullptr);
            float closest = 0.4f;
            for (int k = 0; k < 32; ++k) {
                const float a = static_cast<float>(k) * 0.19634954f;
                if (const RayHit hit = ray_nearest(scene.felt.moves, pose.position, vec3(std::cos(a), 0, std::sin(a)), 0, closest); hit.found) closest = hit.t;
            }
            report.meetings += closest < 0.4f && report.apart >= 0.4f;
            report.apart = closest;
            report.nearest = std::min(report.nearest, closest);
            if (closest < 0.10f) report.tell("somebody walks through him", time, w, pose);
        }
        if (glm::distance(place, w.feet) > kPlace) place = w.feet, since = time;
        if (time - since > report.slowest) report.slowest = time - since, report.slowest_at = w.feet;
        if (time - since > kStuck) {
            report.tell("he is stuck", time, w, pose);
            ++report.freed;
            pose.position = from;
            w = walker_begin(pose);
            w.mistake = mistake;
            before = place = last = from, since = time;
        }
        report.seconds = time;
    }
    return report;
}

// He holds "forwards" and comes straight towards somebody who walks, at many places: how long does that hold him up? With people who step aside he must not get past them any
// later than with people who take no notice of him.
int run_into(Scene& scene, int times, bool make_way, bool fast, uint32_t mistake)
{
    const People& people = *scene.felt.model.animation.people;
    std::vector<size_t> walkers;
    for (size_t n = 0; n < people.persons.size(); ++n) if (!people.persons[n].ways.empty() && people.skeletons[people.persons[n].skeleton].legs.size() == 2) walkers.push_back(n);
    std::vector<double> held;
    for (int number = 0; number < times; ++number) {
        std::mt19937 dice(100 + static_cast<uint32_t>(number));
        const Person& p = people.persons[walkers[dice() % walkers.size()]];
        const double begin = 1 + 0.01 * (dice() % 14000);
        const OnWay then = person_on_way(people, p, begin);
        if (then.way == kNoNode || (!p.ways[then.way].closed && then.ahead + 9 > p.ways[then.way].length)) continue;
        const glm::vec4 before = p.ways[then.way](then.ahead + 7);
        const float aside = 0.01f * static_cast<float>(static_cast<int>(dice() % 30) - 15);
        const vec3 from = vec3(before) + aside * vec3(std::cos(before.w), 0, -std::sin(before.w));
        const glm::vec4 meets = p.ways[then.way](then.ahead + 2);
        const vec3 way = glm::normalize((vec3(meets) - from) * vec3(1, 0, 1));
        CameraPose pose = {.position = from + vec3(0, 1.65f, 0), .yaw = glm::degrees(std::atan2(-way.x, -way.z))};
        Walker w = walker_begin(pose);
        w.mistake = mistake;
        std::array<WorldRay, kWalkerRays> asked[2];
        std::vector<WorldHit> hits(kWalkerRays);
        GoingRound round;
        std::vector<Going> each[2];
        if (make_way) round = going_round(people);
        double slow = 0;
        for (uint32_t frame = 0; frame < 720; ++frame) {
            const double time = begin + frame * static_cast<double>(kDt);
            if (make_way) {
                vec3 below(0);
                going_round_step(round, people, time, visitor_below(people, pose.position, below) ? &below : nullptr, mistake);
            }
            FlyInput input;
            if (frame >= 2) {
                felt_scene_move(scene.felt, time - 2 * static_cast<double>(kDt), w.feet, 2.5f, make_way ? &each[frame % 2] : nullptr);
                for (uint32_t i = 0; i < kWalkerRays; ++i) hits[i] = felt_answer(scene.felt, asked[frame % 2][i]);
                walker_learn(w, asked[frame % 2], hits);
                input = {.move = {0, 0, 1}, .fast = fast};
            }
            walker_step(w, input, pose, kDt);
            walker_rays(w, asked[frame % 2]);
            each[frame % 2] = round.each;
            // Only what people do counts, not a wall that he has run against.
            const vec3 there = person_on_way(people, p, time - (make_way ? round.each[static_cast<size_t>(&p - people.persons.data())].late : 0)).at;
            const float on = glm::dot(w.feet - there, way), away = glm::length((w.feet - there) * vec3(1, 0, 1));
            const bool full_speed = glm::length(vec2(w.velocity.x, w.velocity.z)) > (fast ? 2.5f : 1.0f);
            if (away < 1.3f && on < 0.4f && !full_speed) slow += static_cast<double>(kDt);
            if (on > 0.6f || away > 8) break;
        }
        held.push_back(slow);
        if (slow > 1.5) std::printf("  %d: %s holds him up for %.1f s, from=%.2f,%.2f,%.2f yaw %.1f clock=%.2f\n", number, p.name.c_str(), slow, pose.position.x, pose.position.y, pose.position.z, pose.yaw, begin);
    }
    std::ranges::sort(held);
    if (held.size() < static_cast<size_t>(times) / 2) return std::printf("FAIL only %zu of %d places were any good\n", held.size(), times), 1;
    double sum = 0;
    for (const double h : held) sum += h;
    const bool ok = sum / static_cast<double>(held.size()) < 0.25;
    std::printf("%s ", ok ? "  ok" : "FAIL");
    std::printf("%s, people %s: at %zu places he is held up for %.2f s in the mean, %.2f s at the 9th of 10, %.2f s at most\n", fast ? "runs" : "walks", make_way ? "step aside" : "take no notice", held.size(), sum / static_cast<double>(held.size()), held[held.size() * 9 / 10], held.back());
    return ok ? 0 : 1;
}

// What app.cpp does without a window, with answers from the CPU.
int replay(Scene& scene, CameraPose pose, const CameraPath& path, uint32_t frames, bool trace, bool people, bool make_way, uint32_t mistake)
{
    Walker w = walker_begin(pose);
    w.mistake = mistake;
    GoingRound round;
    std::vector<Going> each[2];
    if (make_way) round = going_round(*scene.felt.model.animation.people);
    std::array<WorldRay, kWalkerRays> asked[2];
    std::vector<WorldHit> hits(kWalkerRays);
    int turns = 0;                      // how often he went back where he had just come from, by more than 5 mm
    vec3 before = {}, last_way = {};
    for (uint32_t frame = 0; frame < frames; ++frame) {
        const vec3 way = (pose.position - before) * vec3(1, 0, 1);
        turns += frame > 1 && glm::length(way) > 5e-3f && glm::length(last_way) > 5e-3f && glm::dot(way, last_way) < 0;
        before = pose.position, last_way = way;
        const double time = frame * static_cast<double>(kDt);
        if (make_way) {
            const People& everybody = *scene.felt.model.animation.people;
            vec3 below(0);
            going_round_step(round, everybody, time + g_clock, visitor_below(everybody, pose.position, below) ? &below : nullptr, mistake);
            if (g_trace_people && frame % 15 == 0) tell_people(everybody, round, time, w);
        }
        FlyInput input;
        if (frame >= 2) {
            if (people) felt_scene_move(scene.felt, time - 2 * kDt + g_clock, w.feet, 4, make_way ? &each[frame % 2] : nullptr);
            for (uint32_t i = 0; i < kWalkerRays; ++i) hits[i] = felt_answer(scene.felt, asked[frame % 2][i]);
            walker_learn(w, asked[frame % 2], hits);
            input = {.move = path.step, .look = {path.degrees, 0}, .fast = path.fast};
        }
        walker_step(w, input, pose, kDt);
        if (trace && frame > 0) {
            std::printf("frame %u: %.4f %.4f %.4f %s, %u ground;", frame, w.feet.x, w.feet.y, w.feet.z, w.stands ? "" : "in the air", w.ground_count);
            for (uint32_t i = 0; i < w.wall_count; ++i) {
                const Walker::Wall& wall = w.walls[i];
                const vec2 at = vec2(w.feet.x, w.feet.z) - wall.centre;
                const float half2 = glm::dot(wall.half, wall.half), along = half2 > 0 ? std::clamp(glm::dot(at, wall.half) / half2, -1.0f, 1.0f) : 0.0f;
                const vec2 there = wall.half * along - at;      // the closest point of it, from him
                if (const float away = glm::length(there); away < wall.radius + 0.004f) std::printf(" (%.3f %.3f %s r %.2f high %.2f top %.2f, %.3f)", there.x, there.y, half2 > 0 ? "piece" : "point", wall.radius, wall.height < -9 ? -9 : wall.height, wall.top > 9 ? 9 : wall.top, away);
            }
            for (uint32_t i = 0; i < w.moving_count; ++i) {
                const vec2 there = w.moving[i].centre - vec2(w.feet.x, w.feet.z);
                if (glm::length(there) < w.moving[i].radius) std::printf(" [%.3f %.3f high %.2f, %.3f]", there.x, there.y, w.moving[i].height, glm::length(there));
            }
            std::printf("\n");
        }
        walker_rays(w, asked[frame % 2]);
        each[frame % 2] = round.each;
    }
    if (trace) {
        for (uint32_t i = 0; i < w.wall_count; ++i) {
            const Walker::Wall& wall = w.walls[i];
            if (const float away = glm::distance(wall.centre, vec2(w.feet.x, w.feet.z)); away < wall.radius + 0.05f) std::printf("wall at %.3f %.3f, %.3f away, %.3f long, up to %.2f\n", wall.centre.x, wall.centre.y, away, 2 * glm::length(wall.half), wall.top);
        }
        for (uint32_t i = 0; i < kWalkerRays; ++i) {
            const WorldRay& r = asked[(frames + 1) % 2][i];
            const WorldHit hit = felt_answer(scene.felt, r);
            const ModelData& m = scene.felt.model;
            if (hit.t >= 0 && r.direction.y > 0) std::printf("%.2f high at %.2f %.2f, up: %.3f '%s'\n", r.from.y, r.from.x, r.from.z, hit.t, m.materials[m.primitives[m.instances[hit.instance].primitive].material].name.c_str());
        }
    }
    std::printf("he trembled %d times\n", turns);
    std::printf("he %s at %.4f %.4f %.4f\n", w.stands ? "stands" : "is in the air", w.feet.x, w.feet.y, w.feet.z);
    return 0;
}

}   // namespace

int main(int argc, char** argv)
{
    std::map<std::string, double> set = {{"minutes", 60}, {"seed", 1}, {"break", 0}, {"trace", -1}, {"after", 0}, {"frames", 120}, {"people", 0}, {"make_way", 0}, {"clock", 0}, {"tell", 0}, {"into", 0}, {"fast", 1}};
    std::vector<vec3> from;
    std::vector<CameraKey> way;
    CameraPose camera;
    CameraPath path;
    float area[4] = {};
    bool usage = argc < 3;
    for (int i = 2; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t eq = text.find('=');
        const std::string name = text.substr(0, eq), value = eq == std::string::npos ? "" : text.substr(eq + 1);
        vec3 p;
        if (name == "from" && std::sscanf(value.c_str(), "%f,%f,%f", &p.x, &p.y, &p.z) == 3) from.push_back(p);
        else if (name == "area" && std::sscanf(value.c_str(), "%f,%f,%f,%f", &area[0], &area[1], &area[2], &area[3]) == 4) continue;
        else if (name == "camera" && parse_camera_pose(value, camera)) from = {camera.position};
        else if (name == "path" && parse_camera_path(value, path)) continue;
        else if (name == "walk") {
            std::vector<uint8_t> bytes;
            uint32_t line = 0;
            if (!read_file(value, bytes) || !parse_camera_flight({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, way, line)) return std::printf("cannot use '%s', line %u\n", value.c_str(), line), 2;
            from = {way.front().pose.position};
        } else if (set.contains(name) && !value.empty()) set[name] = std::strtod(value.c_str(), nullptr);
        else usage = true;
    }
    if (usage || (from.empty() && set["into"] == 0)) {
        std::printf("usage: check_walk <scene.gltf> [minutes=60] [seed=1] [break=N] [trace=walker] from=x,y,z [from=x,y,z ...]\n");
        return 2;
    }
    ModelData model;
    const bool people = set["people"] > 0;
    g_clock = set["clock"], g_trace_people = set["tell"] > 0;
    WorldFile world;                    // several models: the people are those of the first
    if (is_world(argv[1]) ? !world_read(argv[1], VKPLAY_SOURCE_ASSETS, world) || !world_load(world, model, {}) : !model_load(argv[1], model)) return 1;
    if (people && !people_of_model(world.models.empty() ? std::filesystem::path(argv[1]) : world.models.front().file, model, {})) return 1;
    if (people && from.size() > 1) return std::printf("with people only one at a time can walk\n"), 2;
    const size_t all = model.instances.size();
    Scene scene;
    felt_scene_build(std::move(model), 0, scene.felt);
    std::printf("%zu of %zu objects can be felt\n", scene.felt.model.instances.size(), all);
    if (set["into"] > 0 && people) return run_into(scene, static_cast<int>(set["into"]), set["make_way"] > 0, set["fast"] > 0, static_cast<uint32_t>(set["break"]));
    if (path.kind == CameraPath::Kind::Walk) return replay(scene, camera, path, static_cast<uint32_t>(set["frames"]), set["trace"] >= 0, people, people && set["make_way"] > 0, static_cast<uint32_t>(set["break"]));
    for (vec3 p : from) scene.min = glm::min(scene.min, p - vec3(20, 0, 20)), scene.max = glm::max(scene.max, p + vec3(20, 0, 20));
    if (area[2] > area[0]) scene.min = {area[0], 0, area[1]}, scene.max = {area[2], 0, area[3]};

    g_trace_from = set["after"];
    std::vector<Report> reports(from.size());
    std::vector<std::thread> threads;
    const double each = way.empty() ? set["minutes"] * 60 / static_cast<double>(from.size()) : way.back().seconds + 0.5;
    for (size_t i = 0; i < from.size(); ++i) {
        threads.emplace_back([&, i, seed = static_cast<uint32_t>(set["seed"]) * 100 + static_cast<uint32_t>(i), mistake = static_cast<uint32_t>(set["break"]), trace = static_cast<int>(set["trace"]) == static_cast<int>(i)] {
            reports[i] = walk(scene, from[i], each, seed, mistake, trace, way, people, people && set["make_way"] > 0);
        });
    }
    for (std::thread& t : threads) t.join();
    int wrong = 0, trembles = 0;
    double hours = 0;
    for (size_t i = 0; i < reports.size(); ++i) {
        const Report& r = reports[i];
        std::printf("walker %zu: %.0f minutes, %.0f m, %zu square metres seen, up to %.2f m high, %d jumps, at most %.0f s in one place (%.2f %.2f %.2f), %d times thrown back, put back %d times\n", i, r.seconds / 60, r.metres,
                    r.places.size(), r.highest, r.jumps, r.slowest, r.slowest_at.x, r.slowest_at.y, r.slowest_at.z, r.turns, r.put_back);
        if (r.trembles > 0) std::printf("  he trembled in %d frames, first at %s\n", r.trembles, r.trembled_at.c_str());
        trembles += r.trembles, hours += r.seconds / 3600;
        if (r.meetings > 0) std::printf("  %d times somebody came closer than 40 cm to his eyes, at worst %.0f mm\n", r.meetings, 1000 * r.nearest);
        if (!r.what.empty()) std::printf("  in %d of %.0f looks something was close to his eyes, up to %.0f mm; the last one was '%s'\n", r.close, r.seconds * kRate / 4, 1000 * r.closest, r.what.c_str());
        for (const auto& [what, how] : r.wrong) std::printf("FAIL %s, %d times, first %s\n", what.c_str(), how.first, how.second.c_str()), wrong += how.first;
    }
    if (trembles > 60 * std::max(hours, 0.1)) std::printf("FAIL he trembles too often: in %d frames of %.1f hours\n", trembles, hours), ++wrong;
    std::printf("%d wrong\n", wrong);
    return wrong ? 1 : 0;
}
