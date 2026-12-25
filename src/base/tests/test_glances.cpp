// Faces that look at whoever comes close (base/glances.h), without a GPU: when a look begins and ends, how far eyes and head turn and in which order,
// that nothing jumps, and that the clock rules all of it. The face is made here: a head, two eyes, four lids, a nose, and joints that stand askew.
#include "base/animation.h"
#include "base/glances.h"
#include "base/model_data.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using glm::vec2, glm::vec3, glm::mat4, glm::quat;

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

constexpr uint32_t kFace = 9;              // joints per person: body, head, two times ball and lids, nose

// `count` people beside each other, two metres apart, who look along -z. How their joints stand has nothing to do with where they look.
static ModelData people(uint32_t count, float tall = 1)
{
    ModelData data;
    AnimationData& a = data.animation;
    for (uint32_t n = 0; n < count; ++n) {
        const auto first = static_cast<uint32_t>(a.nodes.size());
        std::vector<mat4> made;
        const auto joint = [&](const char* name, uint32_t above, vec3 at, vec3 askew) {
            const mat4 here = glm::translate(mat4(1), at) * glm::mat4_cast(quat(askew));
            const mat4 seen = above == kNoNode ? here : glm::inverse(made[above - first]) * here;
            made.push_back(here);
            a.nodes.push_back({.parent = above, .pose = static_cast<uint32_t>(a.rest.size())});
            a.names.emplace_back(name);
            a.rest.push_back({.translation = seen[3], .rotation = glm::quat_cast(glm::mat3(seen))});
        };
        joint("person", kNoNode, {0, 1, 0}, {0.3f, 0, 0});
        joint("Head", first, {0, 1.55f, 0}, {0, 0, 1.4f});
        for (const char* side : {"L", "R"}) {
            const float x = *side == 'L' ? -0.03f : 0.03f;
            joint((std::string(side) + "Eye").c_str(), first + 1, {x, 1.64f, -0.08f}, {0.2f, 1.1f, 0.4f});
            joint((std::string(side) + "EyeBlinkTop").c_str(), first + 1, {x, 1.647f, -0.095f}, {0, 0.7f, 0});
            joint((std::string(side) + "EyeBlinkBottom").c_str(), first + 1, {x, 1.633f, -0.095f}, {0, 0, -0.5f});
        }
        joint("MNose", first + 1, {0, 1.6f, -0.12f}, {});
        SkinData skin;
        for (uint32_t j = 0; j < kFace; ++j) skin.joints.push_back(first + j), skin.inverse_bind.push_back(glm::inverse(made[j]));
        data.skins.push_back(skin);
        a.rest[first].translation += vec3(2.0f * static_cast<float>(n), 0, 0);
        a.rest[first].scale = vec3(tall);
    }
    return data;
}

struct Moment {
    double time;
    vec2 eye, head;                        // where an eye looks, seen from the head; how the head is turned, seen from the body
    float off;                             // degrees between the look and the visitor
    vec3 visitor;
};
static vec2 seen(vec3 way) { return glm::degrees(vec2(std::atan2(-way.x, -way.z), std::atan2(way.y, std::hypot(way.x, way.z)))); }
static quat turn_of(const mat4& now, const mat4& made) { return glm::normalize(glm::quat_cast(glm::mat3(now) * glm::inverse(glm::mat3(made)))); }

struct Watch {
    ModelData data;
    Glances glances;
    std::vector<mat4> rest;                // as recorded
    explicit Watch(uint32_t count = 1) : data(people(count)), glances(glances_find(data))
    {
        std::vector<NodePose> poses;
        animation_worlds(data.animation, 0, poses, rest);
    }
    std::vector<mat4> step(double time, vec3 visitor, uint32_t mistake = 0)
    {
        std::vector<mat4> worlds = rest;
        glances_step(glances, time, visitor, worlds, mistake);
        return worlds;
    }
    // Follows person n while somebody goes along `way`.
    std::vector<Moment> follow(double seconds, const std::function<vec3(double)>& way, uint32_t mistake = 0, uint32_t n = 0)
    {
        std::vector<Moment> out;
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const double t = 10 + i / 60.0;
            const vec3 visitor = way(i / 60.0);
            const std::vector<mat4> now = step(t, visitor, mistake);
            const Face& face = glances.faces[n];
            const quat head = turn_of(now[face.head], rest[face.head]);
            const vec3 look = turn_of(now[face.eyes[0].ball], rest[face.eyes[0].ball]) * vec3(0, 0, -1), to = glm::normalize(visitor - vec3(now[face.eyes[0].ball][3]));
            out.push_back({i / 60.0, eye_direction(face, 0, now), seen(head * vec3(0, 0, -1)), glm::degrees(std::acos(std::clamp(glm::dot(look, to), -1.0f, 1.0f))), visitor});
        }
        return out;
    }
};

// Of a head, how much its speed changes from one picture to the next, in degrees per picture.
static float jerk(const std::vector<Moment>& film)
{
    float most = 0;
    for (size_t i = 2; i < film.size(); ++i) most = std::max(most, glm::length(film[i].head - 2.0f * film[i - 1].head + film[i - 2].head));
    return most;
}

// ---- One after the other ------------------------------------------------------------

static void test_find()
{
    const Watch w(3);
    CHECK(w.glances.faces.size() == 3 && w.glances.each.size() == 3);
    const Face& f = w.glances.faces[1];
    CHECK(f.head == kFace + 1 && f.end == 2 * kFace && f.eyes[0].ball == kFace + 2 && f.eyes[1].lower == kFace + 7 && std::ranges::count(f.on_head, true) == 8);
    CHECK(std::abs(f.eyes[0].open - 0.014f) < 1e-5f);
    // However askew the joints stand, a body as it was made looks straight ahead.
    CHECK(glm::length(eye_direction(f, 0, w.rest)) < 0.01f && glm::length(eye_direction(f, 1, w.rest)) < 0.01f);
    ModelData blind = people(1);
    blind.animation.names[2] = "eye";
    CHECK(glances_find(blind).faces.empty());
    blind.animation.names.clear();
    CHECK(glances_find(blind).faces.empty() && glances_find({}).faces.empty());
}

// Somebody comes towards him, a metre and a half to the side, and walks past.
static vec3 passes(double t) { return {1.5f, 1.65f, -8.0f + 1.4f * static_cast<float>(t)}; }

static void test_passing(uint32_t mistake, bool& noticed)
{
    Watch w;
    const std::vector<Moment> film = w.follow(12, passes, mistake);
    const auto away = [](const Moment& m) { return glm::length(vec2(m.eye) + m.head) > 0.5f; };      // from straight ahead
    const auto first = std::ranges::find_if(film, away), head = std::ranges::find_if(film, [](const Moment& m) { return glm::length(m.head) > 0.5f; });
    const auto met = std::ranges::find_if(film, [](const Moment& m) { return m.off < 1; });
    CHECK(first != film.end() && met != film.end() && head != film.end());
    if (met == film.end() || head == film.end()) return;
    const auto last = std::find_if(film.rbegin(), film.rend(), [](const Moment& m) { return m.off < 1; });
    const Moment& end = film.back();
    float most_eye = 0, most_head = 0;
    for (const Moment& m : film) most_eye = std::max(most_eye, glm::length(m.eye)), most_head = std::max(most_head, glm::length(m.head));
    const double lasts = last->time - met->time;
    const bool past = glm::length(end.head) + glm::length(end.eye) < 1e-3f;
    if (mistake == 0) {
        std::printf("somebody passes: noticed %.2f m away, the eyes arrive after %.0f ms, the head starts after %.0f ms, the look lasts %.2f s; eyes turn by %.1f degrees at most, the head by %.1f and its speed changes by %.2f a picture\n", static_cast<double>(glm::distance(first->visitor, vec3(0, 1.64f, 0))),
                    1000 * (met->time - first->time), 1000 * (head->time - first->time), lasts, static_cast<double>(most_eye), static_cast<double>(most_head), static_cast<double>(jerk(film)));
        CHECK(glm::distance(first->visitor, vec3(0, 1.64f, -0.08f)) < kNotices);
        CHECK(met->time - first->time < 0.1);
        CHECK(lasts > 0.7 && lasts < 1.85);
        // Then they look ahead again at once, although the head takes its time to come back.
        const Moment& after = *(last - 11);
        CHECK(after.time > last->time && glm::length(after.head) > 15 && glm::length(after.head + after.eye) < 1.5f);
    }
    const bool head_later = head->time - first->time > 0.2 && head->time - first->time < 0.45;
    noticed = !past || !head_later || jerk(film) > 0.6f || most_eye > kEyesTurn + 0.1f || most_head > glm::length(vec2(kHeadTurns, kHeadNods));
}

static void test_who_is_not_seen()
{
    const auto nothing = [](const char* what, const std::function<vec3(double)>& way) {
        Watch w;
        bool same = true;
        for (int i = 0; i < 60 * 40; ++i) same = same && w.step(10 + i / 60.0, way(i / 60.0)) == w.rest;
        std::printf("%s %s\n", same ? "  ok" : "FAIL", what);
        g_failures += !same;
    };
    nothing("somebody further away than four metres", [](double) { return vec3(0, 1.6f, -4.5f); });
    nothing("somebody behind the back", [](double t) { return vec3(std::sin(t), 1.6f, 1.5f); });
    nothing("somebody at the side", [](double) { return vec3(2, 1.6f, -1); });
    nothing("somebody who flies", [](double) { return vec3(0, 4, -2); });
}

// Around him at a metre and a half, as fast as one walks: ten times in a minute.
static void test_around(uint32_t mistake, bool& noticed)
{
    Watch w;
    const std::vector<Moment> film = w.follow(60, [](double t) { const double a = t * 1.0472; return vec3(1.5 * std::sin(a), 1.65, -1.5 * std::cos(a)); }, mistake);
    float most = 0;
    int looks = 0, behind = 0;
    for (const Moment& m : film) {
        most = std::max(most, glm::length(m.eye));
        looks += m.off < 1;
        behind += glm::length(m.head) > 10 && std::abs(seen(m.visitor - vec3(0, 1.64f, 0)).x) > 100;      // over the shoulder
    }
    if (mistake == 0) std::printf("somebody walks around him for a minute: %.1f s looked at; eyes turn by %.1f degrees at most, the head's speed changes by %.2f a picture\n", looks / 60.0, static_cast<double>(most), static_cast<double>(jerk(film)));
    CHECK(looks > 60 && most < kEyesTurn + 0.1f);
    noticed = behind > 0 || jerk(film) > 0.6f;
}

// Somebody stands before two people for three minutes and stares.
static void test_staring()
{
    std::vector<double> starts[2];
    for (uint32_t n = 0; n < 2; ++n) {
        Watch w(2);
        const std::vector<Moment> film = w.follow(180, [](double) { return vec3(1, 1.65f, -2); }, 0, n);
        double begins = -1, shortest = 99, longest = 0;
        for (const Moment& m : film) {
            if (m.off < 1 && begins < 0) begins = m.time, starts[n].push_back(m.time);
            if (m.off < 1 || begins < 0) continue;
            shortest = std::min(shortest, m.time - begins), longest = std::max(longest, m.time - begins), begins = -1;
        }
        std::printf("somebody stares: %zu looks in three minutes, %.2f to %.2f s long\n", starts[n].size(), shortest, longest);
        CHECK(starts[n].size() >= 9 && starts[n].size() <= 26 && shortest > 0.8 && longest < 1.85);
    }
    int together = 0;
    for (const double a : starts[0]) for (const double b : starts[1]) together += std::abs(a - b) < 0.5;
    CHECK(together < static_cast<int>(starts[0].size()) / 2);
}

static void test_clock(uint32_t mistake, bool& noticed)
{
    // The same clock and the same way: the same film.
    Watch a, b;
    bool same = true;
    for (int i = 0; i < 60 * 8; ++i) same = same && a.step(i / 60.0, passes(i / 60.0)) == b.step(i / 60.0, passes(i / 60.0));
    CHECK(same);
    // In the middle of a look the clock is stopped. Whoever walks around him then walks around a statue.
    Watch w;
    int i = 0;
    std::vector<mat4> then = w.rest;
    for (; i < 60 * 12 && then == w.rest; ++i) then = w.step(i / 60.0, passes(i / 60.0));
    for (const int end = i + 30; i < end; ++i) then = w.step(i / 60.0, passes(i / 60.0), mistake);
    const double stopped = (i - 1) / 60.0;
    CHECK(then != w.rest);
    noticed = false;
    for (int k = 0; k < 60; ++k) noticed = noticed || w.step(stopped, passes(i / 60.0) + vec3(0.02f * static_cast<float>(k), 0, 0), mistake) != then;
    // Set back, the film begins anew, and nobody finishes a look that belongs to later.
    CHECK(w.step(2, vec3(0, 1.6f, -30)) == w.rest);
    // Numbers that are none change nothing.
    CHECK(w.step(NAN, vec3(0, 1.6f, -2)) == w.rest && w.step(3, vec3(NAN, 1.6f, -2)) == w.rest);
    for (const vec3 odd : {vec3(0, 1.64f, -0.08f), vec3(0, 1.64f, 0)}) for (int k = 0; k < 200; ++k) for (const mat4& m : w.step(4 + k / 60.0, odd)) CHECK(std::isfinite(m[0].x + m[1].y + m[2].z + m[3].x));
}

// A cat's view, from below: eyes go down, and the lids with them.
static void test_lids(uint32_t mistake, bool& noticed)
{
    Watch w;
    const Face& face = w.glances.faces[0];
    const Face::Eye& eye = face.eyes[0];
    const vec3 visitor(0, 1.0f, -1.8f);
    std::vector<mat4> now;
    float lowest = 0;
    for (int i = 0; i < 90 && lowest > -8; ++i) now = w.step(5 + i / 60.0, visitor, mistake), lowest = std::min(lowest, eye_direction(face, 0, now).y);
    CHECK(lowest < -8);
    // The nose is part of the head, so what moves against it is the lid.
    const auto against = [&](const std::vector<mat4>& worlds, uint32_t lid) { return glm::length(vec3(glm::inverse(worlds[face.end - 1]) * worlds[lid][3]) - vec3(glm::inverse(w.rest[face.end - 1]) * w.rest[lid][3])); };
    const auto from_ball = [&](const std::vector<mat4>& worlds, uint32_t lid) { return glm::distance(vec3(worlds[lid][3]), vec3(worlds[eye.ball][3])); };
    const float upper = against(now, eye.upper), lower = against(now, eye.lower);
    if (mistake == 0) std::printf("eyes %.1f degrees down: the upper lid follows by %.1f mm, the lower one by %.1f\n", static_cast<double>(-lowest), 1000.0 * upper, 1000.0 * lower);
    noticed = !(upper > 0.0015f && lower > 0.0005f && lower < 0.6f * upper);
    CHECK(std::abs(from_ball(now, eye.upper) - from_ball(w.rest, eye.upper)) < 1e-5f);     // it slides, and does not cut into the ball
}

int main()
{
    test_find();
    bool noticed = false;
    for (const uint32_t mistake : {0u, kBreakHeadAtOnce}) {
        test_passing(mistake, noticed);
        CHECK(noticed == (mistake != 0));
    }
    test_who_is_not_seen();
    for (const uint32_t mistake : {0u, kBreakNeverLetsGo}) {
        test_around(mistake, noticed);
        CHECK(noticed == (mistake != 0));
    }
    test_staring();
    for (const uint32_t mistake : {0u, kBreakLooksOnHeldClock}) {
        test_clock(mistake, noticed);
        CHECK(noticed == (mistake != 0));
    }
    for (const uint32_t mistake : {0u, kBreakLidsStay}) {
        test_lids(mistake, noticed);
        CHECK(noticed == (mistake != 0));
    }
    std::printf("%d failures\n", g_failures);
    return g_failures ? 1 : 0;
}
