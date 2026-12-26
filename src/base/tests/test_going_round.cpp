// People who go round a visitor (base/going_round.h), on the processor. The people are cats on a round of 40 metres, since everybody has those: their paws keep to prints as shoes do.
#include "base/free_ground.h"
#include "base/going_round.h"
#include "base/log.h"
#include "base/model_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>

using glm::vec2, glm::vec3;

static int g_failures = 0;
static void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

static ModelData g_scene;                    // a yard with one cat that goes round and round
static FreeGround g_wide, g_narrow;          // free everywhere, and only 30 cm to each side of the way

static void make_scene()
{
    std::vector<ModelData> cast(1);
    const std::string models = std::string(VKPLAY_SOURCE_ASSETS) + "/models/";
    if (!model_load(models + "cat/cat.gltf", cast[0], {}, kEveryAnimation) || !model_load(models + "yard/yard.gltf", g_scene)) std::exit(1);
    PeopleRead read{.lines = {}, .casts = cast};
    uint32_t line = 0;
    if (!parse_people("person tom cat\n tall 1.6\n round 0 0 0  15 0 0  15 0 5  0 0 5\n", read.lines, line)) std::exit(1);
    people_know(read);
    if (!people_join(g_scene, read) || !g_scene.animation.people) std::exit(1);
    g_wide = {.corner = {-20, -20}, .square = 0.2f, .width = 300, .depth = 300, .what = std::vector<uint8_t>(90000, kGroundZero)};
    g_narrow = g_wide;
    const Way& way = g_scene.animation.people->persons[0].ways[0];
    for (int z = 0; z < 300; ++z) for (int x = 0; x < 300; ++x) {
        const vec2 at = g_narrow.corner + 0.2f * (vec2(x, z) + 0.5f);
        float close = 9;
        for (const glm::vec4& p : way.at) close = std::min(close, glm::distance(at, vec2(p.x, p.z)));
        if (close > 0.3f) g_narrow.what[static_cast<size_t>(z * 300 + x)] = 0;
    }
}

// What happens to the cat while a visitor is about.
struct Seen {
    float closest = 9;                       // metres from the middle of one to the middle of the other
    float slide = 0, jump = 0;               // of a paw that stands; of any joint, from where it was heading
    float aside = 0;                         // from the way
    double late = 0, late_at_end = 0;
    double stood = 0;                        // seconds
    float different = 0;                     // from what the clock says, at the end
};
static std::shared_ptr<const People> with_ground(const FreeGround& ground)
{
    auto people = std::make_shared<People>(*g_scene.animation.people);
    people->ground = ground;
    return people;
}
static Seen follow(const std::function<vec3(double)>& visitor, double seconds, const FreeGround& ground, uint32_t mistake = 0)
{
    const AnimationData& a = g_scene.animation;
    g_scene.animation.people = with_ground(ground);
    const People& people = *a.people;
    const Person& p = people.persons[0];
    const Skeleton& s = people.skeletons[p.skeleton];
    GoingRound round = going_round(people);
    std::vector<NodePose> poses = a.rest, plain = a.rest;
    std::vector<glm::mat4> worlds(a.nodes.size());
    std::vector<vec3> one_ago, two_ago;
    std::vector<vec3> toes_ago(s.legs.size());
    std::vector<float> slid(s.legs.size());
    Seen seen;
    const auto place = [&](std::vector<NodePose>& of) {
        std::vector<vec3> here;
        for (uint32_t j = p.first_node; j < p.first_node + s.count; ++j) {
            const MovingNode& n = a.nodes[j];
            worlds[j] = (n.parent == kNoNode ? glm::mat4(1) : worlds[n.parent]) * n.fixed * pose_matrix(of[n.pose]);
            here.push_back(worlds[j][3]);
        }
        return here;
    };
    for (int k = 0; k < static_cast<int>(60 * seconds); ++k) {
        const double t = k / 60.0;
        const vec3 him = visitor(t);
        going_round_step(round, people, t, &him, mistake);
        person_poses(people, p, a.nodes, t, poses, &round.each[0]);
        const std::vector<vec3> here = place(poses);
        seen.closest = std::min(seen.closest, glm::distance(vec2(here[0].x, here[0].z), vec2(him.x, him.z)));
        for (size_t j = 0; j < here.size() && !two_ago.empty(); ++j) seen.jump = std::max(seen.jump, glm::distance(here[j], 2.0f * one_ago[j] - two_ago[j]));
        two_ago = one_ago, one_ago = here;
        const double now = std::fmod(t - round.each[0].late, p.length);
        for (size_t leg = 0; leg < s.legs.size(); ++leg) {
            const vec3 toes = here[s.legs[leg].toes];
            const bool stands = std::ranges::any_of(p.prints[leg], [&](const Print& q) { return now > q.from + 0.03 && now < q.to - 0.03; });
            // A step to the side lifts them, whatever the clock says; and on a step back they roll the other way.
            const bool steps = std::ranges::any_of(round.each[0].detours, [](const Detour& d) { return d.stepped < 1; });
            slid[leg] = stands && k && !steps && round.minds[0].back == 0 ? slid[leg] + glm::distance(toes, toes_ago[leg]) : 0.0f;
            seen.slide = std::max(seen.slide, slid[leg]);
            toes_ago[leg] = toes;
        }
        float off = 9;
        for (const glm::vec4& q : p.ways[0].at) off = std::min(off, glm::distance(vec2(q.x, q.z), vec2(here[0].x, here[0].z)));
        seen.aside = std::max(seen.aside, off);
        seen.late = std::max(seen.late, round.each[0].late), seen.late_at_end = round.each[0].late;
        seen.stood += round.minds[0].brakes > 0.95f ? 1 / 60.0 : 0;
        if (k + 1 < static_cast<int>(60 * seconds)) continue;
        person_poses(people, p, a.nodes, t, plain);
        const std::vector<vec3> clock = place(plain);
        for (size_t j = 0; j < here.size(); ++j) seen.different = std::max(seen.different, glm::distance(here[j], clock[j]));
    }
    return seen;
}
static std::string say(const Seen& s)
{
    char text[300];
    std::snprintf(text, sizeof text, "%.2f m apart at least, %.2f m from the way at most, paws slide %.0f mm, joints jump %.0f mm, stood for %.1f s, %.1f s late, %.2f at the end", static_cast<double>(s.closest), static_cast<double>(s.aside), 1000.0 * static_cast<double>(s.slide), 1000.0 * static_cast<double>(s.jump), s.stood, s.late, s.late_at_end);
    return text;
}

int main()
{
    make_scene();
    const Person p = g_scene.animation.people->persons[0];
    const double round_takes = p.length;
    std::printf("a round of %.1f m in %.1f s\n", static_cast<double>(p.ways[0].length), round_takes);
    const auto stands = [](vec3 at) { return [at](double) { return at; }; };
    const Seen alone = follow(stands({100, 0, 100}), round_takes, g_wide);
    expect(alone.different == 0 && alone.late == 0 && alone.stood == 0, "nobody is there: everything is as the clock says; " + say(alone));

    // He stands on the way, in the middle of it and a little to each side.
    for (const float side : {-0.4f, -0.1f, 0.0f, 0.2f, 0.5f}) {
        const Seen s = follow(stands({8, 0, side}), round_takes, g_wide);
        expect(s.closest > kTouches && s.aside > 0.1f && s.aside < 0.75f && s.stood == 0 && s.late == 0 && s.different == 0 && s.slide < alone.slide + 0.012f && s.jump < alone.jump + 0.02f, "he stands " + std::to_string(side) + " m beside the way: " + say(s));
    }
    // There is room on one side only: at the edge of the map.
    FreeGround half = g_wide;
    for (int z = 0; z < 300; ++z) for (int x = 0; x < 300; ++x) if (-20 + 0.2f * static_cast<float>(z) > 0.25f) half.what[static_cast<size_t>(z * 300 + x)] = 0;
    const Seen wall = follow(stands({8, 0, -0.15f}), 0.5 * round_takes, half);
    expect(wall.closest > kTouches && wall.stood == 0, "a wall on the side that is nearer: " + say(wall));

    // A gap that is too narrow: the cat waits until he goes away, after a while, and is on time again later.
    const auto leaves = [](double t) { return t < 25 ? vec3(8, 0, 0) : vec3(8, 0, 30); };
    const Seen gap = follow(leaves, 5 * round_takes, g_narrow);
    expect(gap.closest > kTouches - 0.02f && gap.stood > 5 && gap.late > 5 && gap.late_at_end == 0 && gap.different == 0 && gap.jump < alone.jump + 0.02f && gap.slide < alone.slide + 0.012f, "a gap that is too narrow: " + say(gap));

    // He is suddenly right before her, with room on both sides: she stops, steps aside where she stands, and goes on past him.
    for (const float side : {0.0f, 0.25f}) {
        const double there = 7.2 / static_cast<double>(p.ways[0].length) * round_takes;
        const Seen nose = follow([&](double t) { return t < there ? vec3(50, 0, 50) : vec3(8, 0, side); }, 3 * round_takes, g_wide);
        expect(nose.closest > 0.4f && nose.stood > 0.3 && nose.stood < 3 && nose.late_at_end == 0 && nose.different == 0 && nose.slide < alone.slide + 0.012f && nose.jump < alone.jump + 0.03f, "nose to nose: " + say(nose));
    }

    // Somebody runs across, so that both would be at the same place at the same moment.
    const auto runs = [&](double t) { return vec3(8, 0, static_cast<float>(3.5 * (t - 8.0 / static_cast<double>(p.ways[0].length) * round_takes))); };
    const Seen across = follow(runs, round_takes, g_wide);
    expect(across.closest > 0.3f && across.stood > 0 && across.jump < alone.jump + 0.03f, "somebody runs across: " + say(across));

    // He comes towards her, walking or running, straight at her or a little beside: she steps aside in time and does not stand still for it.
    const double at_once = 8.0 / static_cast<double>(p.ways[0].length) * round_takes;       // when she is 8 metres along the way
    for (const float speed : {1.6f, 4.2f}) for (const float side : {-0.3f, 0.0f, 0.3f}) {
        const auto comes = [&](double t) { return vec3(8 - speed * static_cast<float>(t - at_once), 0, side); };
        const Seen s = follow(comes, round_takes, g_wide);
        expect(s.closest > kTouches && s.stood == 0 && s.aside > 0.1f && s.different == 0 && s.slide < alone.slide + 0.012f && s.jump < alone.jump + 0.03f, "he comes towards her at " + std::to_string(speed) + " m/s, " + std::to_string(side) + " m beside the way: " + say(s));
    }
    // He crosses her way at a walk: behind him there is room.
    const Seen crosses = follow([&](double t) { return vec3(8, 0, static_cast<float>(1.4 * (t - at_once))); }, round_takes, g_wide);
    expect(crosses.closest > 0.45f && crosses.jump < alone.jump + 0.03f, "he walks across: " + say(crosses));

    // The clock stands: so does everything else. It jumps: everybody is where it says.
    const std::shared_ptr<const People> all = with_ground(g_wide);
    GoingRound round = going_round(*all);
    const auto step = [&](double t, vec3 him) { going_round_step(round, *all, t, &him); };
    step(5, {8, 0, 0});
    for (int k = 1; k < 60; ++k) step(5 + k / 60.0, {8, 0, 0});
    const double late = round.each[0].late;
    const size_t detours = round.each[0].detours.size();
    for (int k = 0; k < 60; ++k) step(5 + 59 / 60.0, {static_cast<float>(k), 0, 0});
    expect(round.each[0].late == late && round.each[0].detours.size() == detours, "while the clock stands nothing changes");
    step(500, {8, 0, 0});
    expect(round.each[0].late == 0 && round.each[0].detours.empty(), "after a jump of the clock nobody is late");

    // Chance: he walks to and fro near the way, stands, and walks on.
    std::mt19937 dice(5);
    float worst_jump = 0, worst_slide = 0;
    for (int n = 0; n < 40; ++n) {
        std::vector<vec3> stops;
        for (int k = 0; k < 12; ++k) stops.push_back({0.002f * static_cast<float>(dice() % 8000), 0, -1.5f + 0.001f * static_cast<float>(dice() % 3000)});
        const auto wanders = [&](double t) {
            const size_t k = std::min(static_cast<size_t>(t / 3), stops.size() - 2);
            const float share = std::clamp(static_cast<float>(t / 3 - static_cast<double>(k)) * 2, 0.0f, 1.0f);
            return glm::mix(stops[k], stops[k + 1], share);
        };
        const Seen s = follow(wanders, 30, n % 2 ? g_wide : g_narrow);
        worst_jump = std::max(worst_jump, s.jump), worst_slide = std::max(worst_slide, s.slide);
    }
    expect(worst_jump < alone.jump + 0.03f && worst_slide < alone.slide + 0.015f, "40 visitors who wander about: joints jump by " + std::to_string(1000 * worst_jump) + " mm at most, " + std::to_string(1000 * alone.jump) + " alone; paws slide by " + std::to_string(1000 * worst_slide) + " mm, " + std::to_string(1000 * alone.slide) + " alone");

    // ---- Deliberate mistakes, each of which must be seen.
    const Seen through = follow(leaves, round_takes, g_narrow, kBreakNobodyWaits), walls = follow(leaves, round_takes, g_narrow, kBreakThroughWalls), always = follow(leaves, 5 * round_takes, g_narrow, kBreakAlwaysLate);
    const Seen frozen = follow([&](double t) { return t < 7.2 / static_cast<double>(p.ways[0].length) * round_takes ? vec3(50, 0, 50) : vec3(8, 0, 0); }, round_takes, g_wide, kBreakFrozen);
    expect(frozen.stood > 10, "909, nose to nose for ever: " + say(frozen));
    expect(through.closest < 0.3f, "905, nobody waits: " + say(through));
    expect(walls.aside > 0.5f, "907, nobody asks whether there is room: " + say(walls));
    expect(always.late_at_end > 5, "908, whoever is late stays late: " + say(always));
    float slides = 0;
    for (int k = 0; k < 8; ++k) slides = std::max(slides, follow([k](double t) { return t < 7.4 + 0.13 * k ? vec3(50, 0, 50) : vec3(8, 0, 0.1f); }, 20, g_wide, kBreakPrintsMove).slide);
    expect(slides > alone.slide + 0.03f, "906, detours begin under a foot that stands: it slides by " + std::to_string(1000 * slides) + " mm");
    std::printf("%d failed\n", g_failures);
    return g_failures ? 1 : 0;
}
