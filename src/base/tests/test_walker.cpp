// Somebody on foot among simple shapes with known answers, at four frame rates, without a GPU. The answers to
// his rays are two frames old, as those of the graphics card are.
//   test_walker                        all of it, and whether each deliberate mistake is noticed
//   test_walker 0 "a jump" 60          one of them, frame by frame
#include "base/walker.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using glm::vec2;
using glm::vec3;

namespace {

#ifdef NDEBUG
constexpr int kRates[] = {30, 60, 144, 240};
#else
constexpr int kRates[] = {30, 60};               // a debug build would need a quarter of an hour for all four
#endif
constexpr double kStart = 1.0 / 6;
uint32_t g_mistake = 0;
int g_wrong = 0;
bool g_quiet = false;
bool g_trace = false;
const char* g_trace_what = "";         // to look at one of them: test_walker 0 <its name> <frame rate>
int g_trace_rate = 60;

#define CHECK(cond, ...)                                             \
    do {                                                             \
        if (!(cond)) {                                               \
            ++g_wrong;                                               \
            if (!g_quiet) std::printf("FAIL %s:%d  %s   ", __FILE__, __LINE__, #cond), std::printf(__VA_ARGS__), std::printf("\n"); \
        }                                                            \
    } while (0)

// ---- A world of blocks ----------------------------------------------------------
struct Block {
    vec3 lo, hi;
    glm::mat4 place = glm::mat4(1);
    vec3 speed = {};            // metres per second; not 0: it moves
    glm::mat4 back = glm::inverse(place);
};
struct World {
    std::vector<Block> blocks;
    // What a ray meets at that moment.
    WorldHit ask(const WorldRay& ray, double time) const
    {
        WorldHit best;
        if (ray.length <= 0) return best;
        for (const Block& b : blocks) {
            const vec3 o = b.back * glm::vec4(ray.from - b.speed * static_cast<float>(time), 1), d = b.back * glm::vec4(ray.direction, 0);
            float in = -1e9f, out = 1e9f;
            int axis_in = 0, axis_out = 0;
            for (int k = 0; k < 3; ++k) {
                if (std::abs(d[k]) < 1e-9f) {
                    if (o[k] < b.lo[k] || o[k] > b.hi[k]) in = 1e9f;
                    continue;
                }
                const float a = (b.lo[k] - o[k]) / d[k], c = (b.hi[k] - o[k]) / d[k];
                if (std::min(a, c) > in) in = std::min(a, c), axis_in = k;
                if (std::max(a, c) < out) out = std::max(a, c), axis_out = k;
            }
            if (in > out || out < 0) continue;
            const float t = in >= 0 ? in : out;          // from inside: the way out, as with triangles
            if (t > ray.length) continue;
            if (b.speed != vec3(0)) {
                if (best.moving_t < 0 || t < best.moving_t) best.moving_t = t;
                continue;
            }
            if (best.t >= 0 && t >= best.t) continue;
            vec3 normal(0);
            const int axis = in >= 0 ? axis_in : axis_out;
            normal[axis] = d[axis] > 0 ? -1.0f : 1.0f;
            best.normal = glm::normalize(glm::mat3(b.place) * normal);
            best.t = t;
        }
        if (best.t >= 0 && best.moving_t > best.t) best.moving_t = -1;
        return best;
    }
};
World floor_and(std::vector<Block> more = {})
{
    more.push_back({{-100, -1, -100}, {100, 0, 100}});
    return {std::move(more)};
}

// ---- Somebody in it -----------------------------------------------------------------
struct Moment {
    double time;
    vec3 eyes, feet;
    bool stands;
};
struct Walk {
    Walker walker;
    CameraPose pose;
    std::vector<Moment> moments;
    int put_back = 0, no_ground = 0;
    vec3 end() const { return moments.back().feet; }
    float highest() const { return std::max_element(moments.begin(), moments.end(), [](auto& a, auto& b) { return a.eyes.y < b.eyes.y; })->eyes.y; }
};
using Keys = std::function<FlyInput(double time, const Walker&)>;
FlyInput forward(bool fast = false, bool jump = false) { return {.move = {0, 0, 1}, .fast = fast, .jump = jump}; }

Walk walk(const World& world, CameraPose from, int rate, double seconds, const Keys& keys)      // `seconds`: of keys
{
    Walk w;
    w.pose = from;
    w.walker = walker_begin(from);
    w.walker.mistake = g_mistake;
    std::array<WorldRay, kWalkerRays> asked[2];
    std::vector<WorldHit> hits(kWalkerRays);
    const float dt = 1.0f / static_cast<float>(rate);
    const int frames = static_cast<int>(std::lround((seconds + kStart) * rate));
    for (int frame = 0; frame < frames; ++frame) {
        const double time = static_cast<double>(frame) / rate;
        auto& slot = asked[frame % 2];
        if (frame >= 2) {
            for (uint32_t i = 0; i < kWalkerRays; ++i) hits[i] = world.ask(slot[i], time - 2.0 / rate);
            walker_learn(w.walker, slot, hits);
        }
        // Nobody presses a key before he knows where he is. All times here are sixths of a second, the longest step
        // that is a whole number of frames at every rate: then all of them get the same.
        const FlyInput input = time < kStart ? FlyInput{} : keys(time + 1e-6, w.walker);
        const WalkerFate fate = walker_step(w.walker, input, w.pose, dt);
        w.put_back += fate == WalkerFate::PutBack, w.no_ground += fate == WalkerFate::NoGround;
        walker_rays(w.walker, slot);
        if (g_trace) std::printf("%.3f feet %.3f %.3f %.3f v %.2f %.2f stands %d walls %u ground %u eyes %.3f\n", time, w.walker.feet.x, w.walker.feet.y, w.walker.feet.z, w.walker.velocity.y, w.walker.velocity.z, w.walker.stands, w.walker.wall_count, w.walker.ground_count, w.pose.position.y);
        if (time >= kStart) w.moments.push_back({time, w.pose.position, w.walker.feet, w.walker.stands});
    }
    return w;
}
CameraPose at(float x, float z, float yaw = 0, float feet = 0) { return {.position = {x, feet + kEyeHeight, z}, .yaw = yaw}; }

// The same at four frame rates; calls check(walk, rate) for each, and compares where they end.
void at_all_rates(const char* what, const World& world, CameraPose from, double seconds, const Keys& keys, float apart, const std::function<void(const Walk&, int)>& check)
{
    vec3 lo(1e9f), hi(-1e9f);
    for (int rate : kRates) {
        g_trace = std::string(what) == g_trace_what && rate == g_trace_rate;
        const Walk w = walk(world, from, rate, seconds, keys);
        g_trace = false;
        lo = glm::min(lo, w.end()), hi = glm::max(hi, w.end());
        check(w, rate);
    }
    CHECK(glm::distance(lo, hi) < apart, "%s: ends %.1f cm apart at different frame rates", what, 100 * glm::distance(lo, hi));
    if (!g_quiet) std::printf("%-34s ends at %6.2f %5.2f %6.2f, within %.1f cm\n", what, hi.x, hi.y, hi.z, 100 * glm::distance(lo, hi));
}

// How much the eyes jerk: the greatest change of their upward speed within a tenth of a second, in m/s, and that speed.
struct Ride {
    float jerk = 0, speed = 0, jump = 0;
};
Ride ride(const Walk& w, int rate)
{
    Ride r;
    const size_t span = static_cast<size_t>(rate) / 10;
    std::vector<float> speeds;
    for (size_t i = 1; i < w.moments.size(); ++i) {
        const float step = w.moments[i].eyes.y - w.moments[i - 1].eyes.y;
        r.jump = std::max(r.jump, std::abs(step));
        speeds.push_back(step * static_cast<float>(rate));
        r.speed = std::max(r.speed, std::abs(speeds.back()));
        if (i > span) r.jerk = std::max(r.jerk, std::abs(speeds.back() - speeds[speeds.size() - 1 - span]));
    }
    return r;
}

// Answers that stop coming, as when a frame cannot be drawn: he does not walk on blindly.
void without_answers()
{
    const World world = floor_and({{{-9, 0, -4}, {9, 4, -3}}});
    CameraPose pose = at(0, 0);
    Walker w = walker_begin(pose);
    std::array<WorldRay, kWalkerRays> rays;
    std::vector<WorldHit> hits;
    walker_rays(w, rays);
    for (const WorldRay& ray : rays) hits.push_back(world.ask(ray, 0));
    walker_learn(w, rays, hits);
    for (int frame = 0; frame < 300; ++frame) walker_learn(w, rays, {}), walker_step(w, forward(true), pose, 1.0f / 60);
    CHECK(w.stands && w.feet.z < -0.3f && w.feet.z > -0.6f, "%.3f", w.feet.z);
}

// ---- What should happen --------------------------------------------------------------
void open_floor()
{
    at_all_rates("floor", floor_and(), at(0, 0), 5, [](double t, const Walker&) { return t < 4 + kStart ? forward() : FlyInput{}; }, 0.01f, [](const Walk& w, int) {
        CHECK(std::abs(w.end().z + kWalkSpeed * 4.0f) < 0.03f && std::abs(w.end().x) < 1e-3f, "%.3f", w.end().z);     // the way lost while he gets going comes back while he stops
        CHECK(std::abs(w.pose.position.y - kEyeHeight) < 1e-3f && w.highest() < kEyeHeight + 1e-3f, "%.3f", w.pose.position.y);
        CHECK(glm::length(w.walker.velocity) < 1e-3f, "still %.3f m/s", glm::length(w.walker.velocity));
    });
    // Two keys at once are not faster than one, and looking at the ground does not press him into it.
    CameraPose down = at(0, 0);
    down.pitch = -80;
    at_all_rates("floor, slantwise, running", floor_and(), down, 3, [](double, const Walker&) { return FlyInput{.move = {1, 0, 1}, .fast = true}; }, 0.01f, [](const Walk& w, int) {
        CHECK(std::abs(glm::length(w.end()) - kRunSpeed * (3.0f - 0.09f)) < 0.04f, "%.3f", glm::length(w.end()));
        CHECK(std::abs(w.end().x + w.end().z) < 0.01f && w.end().y == 0, "%.3f %.3f %.3f", w.end().x, w.end().y, w.end().z);
    });
}

void kerbs()
{
    for (const float high : {0.112f, 0.20f, 0.34f}) {
        const World world = floor_and({{{-9, -1, -30}, {9, high, -2}}});
        at_all_rates(("kerb of " + std::to_string(static_cast<int>(std::lround(high * 100))) + " cm").c_str(), world, at(0, 0), 3, [](double, const Walker&) { return forward(); }, 0.04f, [&](const Walk& w, int rate) {
            CHECK(std::abs(w.end().y - high) < 1e-3f && w.end().z < -4.3f, "%.3f %.3f", w.end().y, w.end().z);
            const Ride r = ride(w, rate);
            CHECK(r.speed < 5.0f * high + 0.1f, "the eyes rise with %.2f m/s", r.speed);
            CHECK(r.jump < 0.06f * 60 / static_cast<float>(rate) * (high + 0.02f) / 0.36f + 0.004f, "by %.1f cm in one frame", 100 * r.jump);
            for (const Moment& m : w.moments) CHECK(m.stands, "in the air at %.2f", m.time);
        });
        // And down again.
        at_all_rates("  and down", world, at(0, -4, 180, high), 3, [](double, const Walker&) { return forward(true); }, 0.05f, [&](const Walk& w, int) {
            CHECK(std::abs(w.end().y) < 1e-3f && w.end().z > 4, "%.3f %.3f", w.end().y, w.end().z);
        });
    }
    // Too high: he stands before it, and does not climb. Running as well. With a jump he gets onto something of 80 cm, but not of 95.
    const World block = floor_and({{{-9, -1, -30}, {9, 0.45f, -2}}}), table = floor_and({{{-9, -1, -30}, {9, 0.80f, -2}}}), wall = floor_and({{{-9, -1, -30}, {9, 0.95f, -2}}});
    for (bool fast : {false, true}) {
        at_all_rates("a block of 45 cm", block, at(0, 0), 3, [&](double, const Walker&) { return forward(fast); }, 0.03f, [](const Walk& w, int) {
            CHECK(w.end().y < 0.05f && w.end().z > -1.80f && w.end().z < -1.65f, "%.3f %.3f", w.end().y, w.end().z);
        });
    }
    const Keys jump = [](double t, const Walker&) { return forward(false, t > 2 && t < 2.5); };
    at_all_rates("  with a jump", block, at(0, 0), 5, jump, 0.09f, [](const Walk& w, int) { CHECK(std::abs(w.end().y - 0.45f) < 1e-3f && w.end().z < -4, "%.3f %.3f", w.end().y, w.end().z); });
    at_all_rates("  onto 80 cm", table, at(0, 0), 5, jump, 0.12f, [](const Walk& w, int) { CHECK(std::abs(w.end().y - 0.80f) < 1e-3f && w.end().z < -4, "%.3f %.3f", w.end().y, w.end().z); });
    at_all_rates("  onto 95 cm", wall, at(0, 0), 5, jump, 0.03f, [](const Walk& w, int) { CHECK(w.end().y == 0 && w.end().z > -1.8f, "%.3f %.3f", w.end().y, w.end().z); });
}

// One crate beside another. Whether the second is too high for a step must not depend on how he happens to stand: he would
// tremble between the two answers.
void crates()
{
    for (const float second : {0.58f, 0.62f, 0.64f, 0.66f, 0.70f, 0.80f}) {
        const World world = floor_and({{{-0.4f, 0, -2.45f}, {0.4f, 0.30f, -2}}, {{-0.4f, 0, -2.9f}, {0.4f, second, -2.45f}}});
        for (int stops = 100; stops < 140; ++stops) {          // wherever he stops
            const Walk w = walk(world, at(0.05f, 0), 60, 3.5, [&](double t, const Walker&) { return t < stops / 60.0 ? forward() : FlyInput{}; });
            float trembles = 0;
            for (size_t i = w.moments.size() - 30; i < w.moments.size(); ++i) trembles = std::max(trembles, glm::distance(w.moments[i].eyes, w.moments[i - 1].eyes));
            CHECK(trembles < 1e-3f, "before a crate of %.0f cm he trembles by %.1f mm, at %.3f %.3f", 100 * second, 1000 * trembles, w.end().y, w.end().z);
        }
        // And while he goes on pushing against it.
        const Walk w = walk(world, at(0.05f, 0), 60, 4, [](double, const Walker&) { return forward(); });
        float back = 0;
        for (size_t i = 60; i < w.moments.size(); ++i) back = std::max(back, w.moments[i].feet.z - w.moments[i - 1].feet.z);
        CHECK(back < 2e-3f, "before a crate of %.0f cm he is thrown back by %.1f mm", 100 * second, 1000 * back);
    }
}

void stairs()
{
    // Ordinary ones, and those of the lane: iron treads with nothing between them, 50 degrees steep.
    struct Kind {
        const char* name;
        float rise, tread;
        int count;
        bool open;
    };
    for (const Kind& s : {Kind{"stairs, 18 by 28 cm", 0.18f, 0.28f, 12, false}, Kind{"iron stairs, 20 by 17 cm", 0.20f, 0.167f, 15, true}}) {
        std::vector<Block> blocks;
        for (int i = 0; i < s.count; ++i) {
            const float z = -2 - s.tread * static_cast<float>(i), top = s.rise * static_cast<float>(i + 1);
            blocks.push_back({{-1, s.open ? top - 0.03f : -1, z - s.tread - (s.open ? 0.03f : 0)}, {1, top, z + (s.open ? 0.03f : 0)}});
        }
        const float top = s.rise * static_cast<float>(s.count), last = -2 - s.tread * static_cast<float>(s.count);
        blocks.push_back({{-1, top - 0.1f, last - 20}, {1, top, last}});
        const World world = floor_and(blocks);
        at_all_rates(s.name, world, at(0, 0), 9, [](double, const Walker&) { return forward(); }, 0.10f, [&](const Walk& w, int rate) {
            CHECK(std::abs(w.end().y - top) < 1e-3f && w.end().z < last - 0.5f, "%.3f %.3f", w.end().y, w.end().z);
            const Ride r = ride(w, rate);
            CHECK(r.speed < kWalkSpeed && r.jerk < 0.95f, "the eyes rise with %.2f m/s, changing by %.2f in a tenth of a second", r.speed, r.jerk);
            if (!g_quiet && rate == 60) std::printf("   the eyes rise with %.2f m/s, changing by %.2f in a tenth of a second\n", r.speed, r.jerk);
        });
        at_all_rates("  and down", world, at(0, last - 1.5f, 180, top), 6.5, [](double, const Walker&) { return forward(); }, 0.10f, [&](const Walk& w, int rate) {
            CHECK(std::abs(w.end().y) < 1e-3f && w.end().z > -1, "%.3f %.3f", w.end().y, w.end().z);
            CHECK(ride(w, rate).speed < kWalkSpeed, "%.2f", ride(w, rate).speed);
            for (const Moment& m : w.moments) CHECK(m.stands, "in the air at %.2f", m.time);
        });
    }
}

void walls()
{
    // At every angle, walking and running: not through it, not too close, and along it as fast as the rest of the speed allows.
    for (int angle = -80; angle <= 80; angle += 20) {
        for (bool fast : {false, true}) {
            const World world = floor_and({{{-60, -1, -3}, {60, 4, -2}, glm::rotate(glm::mat4(1), 0.0f, vec3(0, 1, 0))}});
            const float a = glm::radians(static_cast<float>(angle)), speed = fast ? kRunSpeed : kWalkSpeed;
            at_all_rates(("wall, " + std::to_string(angle) + " degrees" + (fast ? ", running" : "")).c_str(), world, at(0, 0, static_cast<float>(angle)), 8, [&](double, const Walker&) { return forward(fast); }, 0.05f,
                         [&](const Walk& w, int rate) {
                             float closest = 9;
                             for (const Moment& m : w.moments) closest = std::min(closest, m.eyes.z + 2);
                             CHECK(closest > 0.27f, "%.3f from the wall", closest);
                             CHECK(w.end().z < -1.68f || std::cos(a) * speed * 8 < 1.7f, "%.3f", w.end().z);
                             const Moment& before = w.moments[w.moments.size() - 1 - static_cast<size_t>(rate)];
                             CHECK(std::abs(w.end().x - before.feet.x + std::sin(a) * speed) < 0.02f, "he slides with %.2f m/s, not %.2f", w.end().x - before.feet.x, -std::sin(a) * speed);
                             CHECK(std::abs(w.end().y) < 1e-3f, "%.3f", w.end().y);
                         });
        }
    }
    // What lies behind a wall as thin as paper does not count: he stands beside it as high as anywhere.
    at_all_rates("a pit behind a wall", World{{{{-9, -1, -2}, {9, 0.2f, 9}}, {{-9, -1, -9}, {9, 0, 9}}, {{-9, 0, -2.01f}, {9, 4, -2}}}}, at(0, 0, 40, 0.2f), 4, [](double, const Walker&) { return forward(); }, 0.02f, [](const Walk& w, int) {
        for (const Moment& m : w.moments) CHECK(std::abs(m.feet.y - 0.2f) < 1e-3f, "%.3f at %.3f", m.feet.y, m.feet.z);
    });
    // Into a corner, and along a wall around the outside of one.
    const World inside = floor_and({{{-9, 0, -3}, {9, 4, -2}}, {{2, 0, -9}, {3, 4, 9}}});
    at_all_rates("a corner", inside, at(0, 0, -45), 5, [](double, const Walker&) { return forward(true); }, 0.02f, [](const Walk& w, int) {
        CHECK(glm::distance(vec2(w.end().x, w.end().z), vec2(1.7f, -1.7f)) < 0.03f, "%.3f %.3f", w.end().x, w.end().z);
    });
    const World outside = floor_and({{{-9, 0, -3}, {-0.10f, 4, -2}}});
    at_all_rates("the edge of a wall", outside, at(0, 0), 5, [](double, const Walker&) { return forward(); }, 0.10f, [](const Walk& w, int) {
        CHECK(w.end().z < -4 && w.end().x > 0.15f && w.end().x < 0.25f, "%.3f %.3f", w.end().x, w.end().z);
    });
    // Between two walls: through 70 cm, not through 45. Whether through 50 is a matter of patience, but out again always.
    for (const float wide : {0.70f, 0.50f, 0.45f, 0.35f}) {
        const World passage = floor_and({{{-9, 0, -4}, {-wide / 2, 4, -2}}, {{wide / 2, 0, -4}, {9, 4, -2}}});
        const bool easy = wide > 0.6f;
        at_all_rates(("a passage of " + std::to_string(static_cast<int>(std::lround(wide * 100))) + " cm").c_str(), passage, at(0.1f, 0), 8, [](double t, const Walker&) { return FlyInput{.move = {0, 0, t < 5 ? 1.0f : -1.0f}}; }, easy ? 0.06f : 1.5f, [&](const Walk& w, int) {
            float furthest = 0, closest = 9;
            for (const Moment& m : w.moments) {
                furthest = std::min(furthest, m.feet.z);
                if (m.feet.z < -2 && m.feet.z > -4) closest = std::min(closest, wide / 2 - std::abs(m.feet.x));
            }
            CHECK(easy ? furthest < -5 : wide > 0.47f || furthest > -2, "he got to %.3f", furthest);
            CHECK(closest > 0.18f, "%.3f from a wall", closest);
            CHECK(w.end().z > furthest + 2, "he is stuck at %.3f, and was at %.3f", w.end().z, furthest);
        });
    }
    // Whoever falls into a gap that he could not walk into gets out of it again. Its sides are not quite even.
    for (const float ahead : {1.0f, -1.0f}) {
        const World gap = floor_and({{{-9, 0, -4}, {-0.234f, 4, 4}}, {{0.247f, 0, -4}, {9, 1.23f, -0.1f}}, {{0.236f, 0, -0.1f}, {9, 1.23f, 0.1f}}, {{0.247f, 0, 0.1f}, {9, 1.23f, 4}}});
        at_all_rates(ahead > 0 ? "out of a gap" : "and backwards", gap, at(0, 0), 12, [=](double, const Walker&) { return FlyInput{.move = {0, 0, ahead}}; }, 1.5f, [](const Walk& w, int) {
            float closest = 9;
            for (const Moment& m : w.moments) if (std::abs(m.feet.z) < 4) closest = std::min(closest, 0.234f - std::abs(m.feet.x));
            CHECK(std::abs(w.end().z) > 4.2f, "he got to %.3f", w.end().z);
            CHECK(closest > 0.18f, "%.3f from a wall", closest);
        });
    }
}

void thin_things()
{
    const Keys on = [](double, const Walker&) { return forward(); };
    const auto stops = [](float before, float after) { return [=](const Walk& w, int) { CHECK(w.end().z > before && w.end().z < after, "%.3f", w.end().z); }; };
    at_all_rates("a hand rail", floor_and({{{-9, 0.98f, -2.04f}, {9, 1.02f, -2}}}), at(0, 0), 4, on, 0.15f, stops(-1.75f, -1.60f));      // he may slide along it a little: each ray sees one point of it
    at_all_rates("a table", floor_and({{{-9, 0.86f, -3}, {9, 0.89f, -2}}}), at(0, 0), 4, on, 0.05f, stops(-1.75f, -1.60f));
    at_all_rates("an awning at 1.60 m", floor_and({{{-9, 1.58f, -3}, {9, 1.60f, -2}}}), at(0, 0), 4, on, 0.05f, stops(-1.75f, -1.60f));
    at_all_rates("an awning at 1.90 m", floor_and({{{-9, 1.88f, -3}, {9, 1.90f, -2}}}), at(0, 0), 4, on, 0.02f, stops(-9, -6));
    const auto kneeling = [](double t, const Walker&) { return FlyInput{.move = {0, 0, 1}, .kneel = t < 5}; };
    at_all_rates("  kneeling", floor_and({{{-9, 1.58f, -3}, {9, 1.60f, -2}}}), at(0, 0), 8, kneeling, 0.02f, [](const Walk& w, int) {
        for (const Moment& m : w.moments) CHECK(m.eyes.z > -1.8f || m.eyes.z < -3.2f || m.eyes.y < 1.3f, "%.3f at %.3f", m.eyes.y, m.eyes.z);
        CHECK(w.end().z < -6 && std::abs(w.pose.position.y - kEyeHeight) < 1e-3f, "%.3f %.3f", w.end().z, w.pose.position.y);
    });
    // Under something that is long, he gets up only when there is room.
    at_all_rates("  under a long one", floor_and({{{-9, 1.58f, -8}, {9, 1.60f, -2}}}), at(0, 0), 8, kneeling, 0.10f, [](const Walk& w, int) {
        for (const Moment& m : w.moments) CHECK(m.eyes.z > -1.8f || m.eyes.z < -8.2f || m.eyes.y < 1.45f, "%.3f at %.3f", m.eyes.y, m.eyes.z);
        CHECK(w.end().z < -5, "%.3f", w.end().z);
    });
    // A post as thin as an arm: around it, whichever way he comes.
    for (float beside : {0.06f, 0.11f}) {
        at_all_rates("a post", floor_and({{{-0.04f + beside, 0, -2.04f}, {0.04f + beside, 3, -1.96f}}}), at(0, 0), 5, on, 0.30f, [&](const Walk& w, int) {
            float closest = 9;
            for (const Moment& m : w.moments) closest = std::min(closest, glm::distance(vec2(m.feet.x, m.feet.z), vec2(beside, -2)));
            CHECK(closest > 0.25f && w.end().z < -4, "%.3f, he got to %.3f", closest, w.end().z);
        });
    }
    // A low ceiling: he does not go in, and does not jump through one that is higher.
    at_all_rates("a ceiling at 1.60 m", floor_and({{{-9, 1.60f, -9}, {9, 4, -2}}}), at(0, 0), 4, on, 0.03f, stops(-1.75f, -1.60f));
    at_all_rates("up a kerb, under one at 1.95 m", floor_and({{{-9, 1.95f, -9}, {9, 4, 9}}, {{-9, -1, -9}, {9, 0.30f, -2}}}), at(0, 0), 4, on, 0.05f, [](const Walk& w, int) {
        CHECK(w.highest() < 1.95f - 0.12f && w.end().z > -2.2f, "%.3f %.3f", w.highest(), w.end().z);
    });
    std::vector<Block> steps = {{{-9, 2.6f, -9}, {9, 4, 9}}};           // stairs that end below a ceiling: up to where his head has room, and not on his knees
    for (int i = 0; i < 12; ++i) steps.push_back({{-1, 0, -2.25f - 0.25f * static_cast<float>(i)}, {1, 0.18f * static_cast<float>(i + 1), -2 - 0.25f * static_cast<float>(i)}});
    at_all_rates("up stairs, under one at 2.6 m", floor_and(steps), at(0, 0), 6, on, 0.05f, [](const Walk& w, int) {
        CHECK(w.highest() < 2.6f - 0.15f && w.highest() > 2.1f && w.pose.position.y - w.end().y > 1.6f, "%.3f, feet %.3f", w.highest(), w.end().y);
    });
    // And up a slope, where every step is a small one: he must not get a little higher with each. Once walking, once jumping.
    const World below = floor_and({{{-9, 2.4f, -30}, {9, 4, 9}}, {{-9, -1, -30}, {9, 0, 0}, glm::translate(glm::mat4(1), vec3(0, 0, -2)) * glm::rotate(glm::mat4(1), 0.35f, vec3(1, 0, 0))}});
    const auto stays_below = [](const Walk& w, int) {
        float feet = 0;
        for (const Moment& m : w.moments) feet = std::max(feet, m.feet.y);
        CHECK(feet > 0.3f && feet < 0.95f && w.highest() < 2.4f - 0.05f && w.end().y < 0.70f, "feet up to %.3f, at the end %.3f, eyes up to %.3f", feet, w.end().y, w.highest());
    };
    at_all_rates("a slope, under one at 2.4 m", below, at(0, 0), 8, on, 0.10f, stays_below);
    World narrow = below;
    narrow.blocks.push_back({{-9, 0, -30}, {-0.27f, 4, -1}});
    narrow.blocks.push_back({{0.27f, 0, -30}, {9, 4, -1}});
    at_all_rates("and between two walls", narrow, at(0, -1.5f), 20, on, 0.10f, stays_below);
    at_all_rates("jumping up that slope", below, at(0, 0), 8, [](double t, const Walker&) { return FlyInput{.move = {0, 0, 1}, .jump = std::fmod(t, 0.5) < 0.25}; }, 0.5f, stays_below);
    at_all_rates("a jump under one at 1.95 m", floor_and({{{-9, 1.95f, -9}, {9, 4, 9}}}), at(0, 0), 2, [](double t, const Walker&) { return FlyInput{.jump = t > 0.5 && t < 1}; }, 0.01f, [](const Walk& w, int) {
        CHECK(w.highest() < 1.95f - 0.09f && w.highest() > kEyeHeight + 0.02f, "%.3f", w.highest());
    });
}

void ground()
{
    const Keys on = [](double, const Walker&) { return forward(); };
    // Over a gap of a hand's breadth, but not over one of a metre.
    const auto gap = [](float wide) { return World{{{{-9, -1, -2}, {9, 0, 9}}, {{-9, -1, -30}, {9, 0, -2 - wide}}, {{-9, -3, -30}, {9, -2, 9}}}}; };
    at_all_rates("a gap of 15 cm", gap(0.15f), at(0, 0), 4, on, 0.02f, [](const Walk& w, int) { CHECK(w.end().y == 0 && w.end().z < -5, "%.3f %.3f", w.end().y, w.end().z); });
    at_all_rates("a gap of 1 m", gap(1.0f), at(0, 0), 4, on, 0.10f, [](const Walk& w, int) { CHECK(std::abs(w.end().y + 2) < 1e-3f && w.end().z < -2, "%.3f %.3f", w.end().y, w.end().z); });
    // Uphill he is slower. Not at all up something as steep as a ladder.
    for (const float angle : {30.0f, 65.0f}) {
        const float a = glm::radians(angle);
        const World hill = floor_and({{{-9, -1, -30}, {9, 0, 0}, glm::translate(glm::mat4(1), vec3(0, 0, -2)) * glm::rotate(glm::mat4(1), a, vec3(1, 0, 0))}});
        at_all_rates(angle < 45 ? "a hill of 30 degrees" : "a hill of 65 degrees", hill, at(0, 0), 5, on, 0.10f, [&](const Walk& w, int) {
            if (angle > 45) {
                CHECK(w.end().y < 0.40f, "he is %.3f up", w.end().y);         // one step, and no further
                return;
            }
            const float along = (5 - 2 / kWalkSpeed) * kWalkSpeed * std::cos(a) * std::exp(-0.5f * std::tan(a));
            CHECK(std::abs(-2 - along - w.end().z) < 0.20f && std::abs(w.end().y - (-2 - w.end().z) * std::tan(a)) < 0.06f, "%.3f %.3f", w.end().y, w.end().z);
        });
    }
}

void falling()
{
    // Off a ledge: a fall takes as long as it takes, and the eyes never jump.
    for (const float high : {1.0f, 5.0f}) {
        const World ledge = floor_and({{{-9, -1, -2}, {9, high, 9}}});
        at_all_rates(high < 2 ? "a ledge of 1 m" : "a ledge of 5 m", ledge, at(0, 0, 0, high), 6, [](double t, const Walker&) { return t < 3 ? forward() : FlyInput{}; }, 0.08f, [&](const Walk& w, int rate) {
            CHECK(std::abs(w.end().y) < 1e-3f && std::abs(w.pose.position.y - kEyeHeight) < 0.01f, "%.3f %.3f", w.end().y, w.pose.position.y);
            double left = 0, landed = 0;
            float before = 0, worst = 0, lowest = 9;
            for (size_t i = 1; i < w.moments.size(); ++i) {
                const Moment& m = w.moments[i];
                if (!m.stands && left == 0) left = m.time;
                if (m.stands && left > 0 && landed == 0) landed = m.time;
                const float speed = (m.eyes.y - w.moments[i - 1].eyes.y) * static_cast<float>(rate);
                worst = std::max(worst, std::abs(speed - before) * static_cast<float>(rate));
                before = speed, lowest = std::min(lowest, m.eyes.y);
            }
            CHECK(std::abs(landed - left - std::sqrt(2 * high / 9.81)) < 0.06, "fell for %.3f s, not %.3f", landed - left, std::sqrt(2 * high / 9.81));
            // The knees brake him within a tenth of a second or so, not at once.
            const float arrives = std::sqrt(2 * 9.81f * high);
            CHECK(worst < 22 * arrives + 10, "a jolt of %.0f m/s2 with %.1f m/s", worst, arrives);
            CHECK(lowest < kEyeHeight - 0.03f * arrives && lowest > 1.2f, "the eyes come down to %.2f", lowest);
        });
    }
    // A jump: how high, and that it can come a little late or early.
    const Keys once = [](double t, const Walker&) { return FlyInput{.jump = t > 0.5 && t < 1.5}; };
    at_all_rates("a jump", floor_and(), at(0, 0), 2, once, 0.001f, [](const Walk& w, int) {
        CHECK(std::abs(w.highest() - kEyeHeight - kJumpSpeed * kJumpSpeed / 19.62f) < 0.012f, "%.3f", w.highest() - kEyeHeight);
        int times = 0;
        for (size_t i = 1; i < w.moments.size(); ++i) times += w.moments[i - 1].stands && !w.moments[i].stands;
        CHECK(times == 1, "%d jumps while the key was held", times);
    });
    const World ledge = floor_and({{{-9, -1, -2}, {9, 1, 9}}});
    for (const double late : {0.05, 0.25}) {
        for (int rate : kRates) {
            double left = 0;
            const Walk w = walk(ledge, at(0, 0, 0, 1), rate, 3, [&](double t, const Walker& walker) {
                if (!walker.stands && left == 0 && t > 0.2) left = t;
                return forward(false, left > 0 && t >= left + late);
            });
            CHECK((w.highest() > 1 + kEyeHeight + 0.2f) == (late < 0.1), "%.2f s after the edge, at %d: up to %.2f", late, rate, w.highest());
        }
    }
    for (int rate : kRates) {      // pressed shortly before he lands
        const Walk w = walk(floor_and(), at(0, 0, 0, 1), rate, 2.5, [](double, const Walker& walker) { return FlyInput{.jump = !walker.stands && walker.feet.y < 0.35f && walker.velocity.y < 0}; });
        float again = 0;
        for (const Moment& m : w.moments) if (m.time > 0.7) again = std::max(again, m.feet.y);
        CHECK(again > 0.3f, "he only gets %.2f high at %d", again, rate);
    }
    // Over the edge of the world, and back.
    const World island = {{{{-5, -1, -5}, {5, 0, 5}}}};
    at_all_rates("the edge of the world", island, at(0, 0), 9, [](double t, const Walker&) { return t < 5 ? forward() : FlyInput{}; }, 0.10f, [](const Walk& w, int) {
        CHECK(w.put_back == 1 && w.end().y == 0 && w.end().z < -2.9f && w.end().z > -4.6f, "%d times; %.3f %.3f", w.put_back, w.end().y, w.end().z);
    });
    const Walk nothing = walk({}, at(0, 0), 60, 5, [](double, const Walker&) { return FlyInput{}; });
    CHECK(nothing.no_ground > 0 && nothing.put_back == 0, "%d %d", nothing.no_ground, nothing.put_back);
}

void beginning()
{
    // The camera was put somewhere on purpose: it stays there until a key is pressed, then he gets up.
    const World world = floor_and();
    CameraPose low = at(0, 0);
    low.position.y = 1.15f;
    at_all_rates("kneeling", world, low, 3, [](double t, const Walker&) { return t > 1 ? forward() : FlyInput{}; }, 0.02f, [](const Walk& w, int rate) {
        for (const Moment& m : w.moments) CHECK(m.time > 0.999 || m.eyes == vec3(0, 1.15f, 0), "%.3f at %.2f", m.eyes.y, m.time);
        CHECK(std::abs(w.pose.position.y - kEyeHeight) < 0.01f, "%.3f", w.pose.position.y);
        CHECK(ride(w, rate).speed < 2.2f, "gets up with %.2f m/s", ride(w, rate).speed);
    });
    const Walk turns = walk(world, low, 60, 1, [](double, const Walker&) { return FlyInput{.look = {1, 0.5f}}; });
    CHECK(turns.pose.yaw > 50 && turns.pose.pitch > 25 && turns.pose.position == low.position, "%.1f %.1f", turns.pose.yaw, turns.pose.pitch);
    // From a flight over the roofs he falls at once.
    at_all_rates("from 8 m up", world, at(0, 0, 0, 8), 3, [](double, const Walker&) { return FlyInput{}; }, 0.001f, [](const Walk& w, int) {
        CHECK(w.end().y == 0 && w.walker.stands, "%.3f", w.end().y);
    });
}

void somebody()
{
    // Who walks into him pushes him along, and nobody gets into his eyes.
    const auto body = [](vec3 from, vec3 speed) { return Block{{-0.22f, 0, -0.15f}, {0.22f, 1.75f, 0.15f}, glm::translate(glm::mat4(1), from), speed}; };
    const Keys none = [](double t, const Walker&) { return t < 0.2 ? forward() : FlyInput{}; };
    const auto closest = [](const Walk& w, vec3 from, vec3 speed, int) {
        float least = 9;
        for (const Moment& m : w.moments) {
            const vec3 p = m.feet - (from + speed * static_cast<float>(m.time));
            least = std::min(least, glm::length(glm::max(glm::abs(vec2(p.x, p.z)) - vec2(0.22f, 0.15f), vec2(0))));
        }
        return least;
    };
    const vec3 from = {0.10f, 0, -4}, speed = {0, 0, 1.4f};
    at_all_rates("somebody walks into him", floor_and({body(from, speed)}), at(0, 0), 5, none, 0.50f, [&](const Walk& w, int rate) {
        CHECK(closest(w, from, speed, rate) > 0.155f, "%.3f between them", closest(w, from, speed, rate));
        CHECK(std::abs(w.end().x) > 0.3f || w.end().z > 1, "%.3f %.3f", w.end().x, w.end().z);
    });
    // In a hurry, straight on or beside him, while he stands or walks towards him: whoever comes along is never in his eyes.
    // At 30 frames a second somebody who runs is 20 cm further than the answers say.
    for (const float fast : {1.4f, 2.2f, 3.0f}) {
        for (const float beside : {0.0f, 0.10f, 0.25f}) {
            for (const bool walks : {false, true}) {
                for (int rate : kRates) {
                    const vec3 start = {beside, 0, -2 - 2 * fast}, way = {0, 0, fast};
                    const Walk w = walk(floor_and({body(start, way)}), at(0, 0), rate, 5, [&](double t, const Walker&) { return walks || t < 0.2 ? forward() : FlyInput{}; });
                    CHECK(closest(w, start, way, rate) > (rate == 30 ? 0.05f : 0.10f), "%.3f from somebody with %.1f m/s, %.2f beside, at %d, he %s", closest(w, start, way, rate), fast, beside, rate, walks ? "walks" : "stands");
                }
            }
        }
    }
    // With his back to a wall he gets away to the side. In a niche there is no room: the walls win.
    at_all_rates("  with his back to a wall", floor_and({body(from, speed), {{-9, 0, 0.4f}, {9, 4, 1}}}), at(0, 0), 5, none, 0.10f, [&](const Walk& w, int) {
        for (const Moment& m : w.moments) CHECK(0.4f - m.feet.z > 0.25f, "%.3f from the wall at %.2f", 0.4f - m.feet.z, m.time);
    });
    at_all_rates("  in a niche", floor_and({body(from, speed), {{-9, 0, 0.4f}, {9, 4, 1}}, {{-1, 0, -0.8f}, {-0.4f, 4, 0.4f}}, {{0.4f, 0, -0.8f}, {1, 4, 0.4f}}}), at(0, 0), 5, none, 0.60f, [&](const Walk& w, int) {
        for (const Moment& m : w.moments) CHECK(0.4f - m.feet.z > 0.20f && (m.feet.z < -0.8f || std::abs(m.feet.x) < 0.15f), "%.3f %.3f at %.2f", m.feet.x, m.feet.z, m.time);
    });
    // He walks around somebody who stands there.
    at_all_rates("around somebody", floor_and({body({0.30f, 0, -2}, {0, 1e-9f, 0})}), at(0, 0), 5, [](double, const Walker&) { return forward(); }, 0.40f, [&](const Walk& w, int) {
        CHECK(w.end().z < -4 && w.end().y == 0, "%.3f %.3f", w.end().y, w.end().z);
    });
}

// What it takes of a frame: between two walls, running, where there is the most to do.
void how_long()
{
    const World world = floor_and({{{-9, 0, -3}, {9, 4, -2}}, {{1, 0, -9}, {2, 4, 9}}, {{-2, 0.8f, -9}, {-1, 0.83f, 9}}});
    Walk w = walk(world, at(0, 0, -45), 60, 3, [](double, const Walker&) { return forward(true); });
    std::array<WorldRay, kWalkerRays> rays;
    walker_rays(w.walker, rays);
    std::vector<WorldHit> hits;
    for (const WorldRay& ray : rays) hits.push_back(world.ask(ray, 0));
    double us = 1e9;                    // the quickest of many rounds: others may be using the processor as well
    for (int round = 0; round < 100; ++round) {
        constexpr int kTimes = 20;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < kTimes; ++i) {
            walker_learn(w.walker, rays, hits);
            walker_step(w.walker, forward(true), w.pose, 1.0f / 60);
            walker_rays(w.walker, rays);
        }
        us = std::min(us, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / kTimes);
    }
    std::printf("%.1f microseconds a frame at 60 a second, %u pieces of wall, %u of ground\n", us, w.walker.wall_count, w.walker.ground_count);
#ifdef NDEBUG
    CHECK(us < 100, "%.1f microseconds", us);        // 20 on a computer that has nothing else to do
#endif
}

}   // namespace

int main(int argc, char** argv)
{
    struct Scene {
        const char* name;
        void (*run)();
    };
    constexpr Scene kScenes[] = {{"floor", open_floor}, {"kerbs", kerbs}, {"crates", crates}, {"stairs", stairs}, {"walls", walls}, {"thin things", thin_things},
                                 {"ground", ground}, {"falling", falling}, {"beginning", beginning}, {"somebody", somebody}};
    if (argc > 2) g_trace_what = argv[2], g_trace_rate = argc > 3 ? std::atoi(argv[3]) : 60;
    for (const Scene& s : kScenes) s.run();
    without_answers();
    how_long();
    if (g_wrong) std::printf("%d wrong\n", g_wrong);
    if (g_wrong || argc > 1) return g_wrong ? 1 : 0;
    // Each deliberate mistake must be noticed by the scene that is there for it.
    struct Expected {
        uint32_t mistake;
        const char* scene;
    };
    for (const Expected& e : {Expected{kBreakAnswersAreDistances, "walls"}, {kBreakNoRamp, "stairs"}, {kBreakSticks, "walls"}, {kBreakPerFrame, "floor"}, {kBreakWallsFirst, "somebody"},
                              {kBreakNoHeights, "thin things"}, {kBreakStiffKnees, "falling"}, {kBreakNeverBack, "falling"}}) {
        g_mistake = e.mistake;
        g_quiet = true;
        g_wrong = 0;
        for (const Scene& s : kScenes) if (std::string(s.name) == e.scene) s.run();
        const bool noticed = g_wrong > 0;
        std::printf("%s mistake %u: %d wrong in '%s'\n", noticed ? "  ok" : "FAIL", e.mistake, g_wrong, e.scene);
        if (!noticed) return 1;
    }
    return 0;
}
