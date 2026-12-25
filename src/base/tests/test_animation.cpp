// Unit tests for movement written down as keys (base/animation.h): values
// with known answers, hierarchies, and files, honest and damaged. No GPU.
#include "base/animation.h"
#include "base/tests/gltf_file.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool close_to(glm::vec4 a, glm::vec4 b, float limit = 1e-5f) { return glm::length(a - b) < limit; }
static bool close_to(const glm::mat4& a, const glm::mat4& b, float limit = 1e-5f)
{
    float worst = 0;
    for (int i = 0; i < 4; ++i) worst = std::max(worst, glm::length(a[i] - b[i]));
    return worst < limit;   // NaN fails too
}

// A quarter turn about y and the like, as x, y, z, w.
static glm::vec4 turn(glm::vec3 axis, float degrees)
{
    const float half = glm::radians(degrees) / 2;
    return glm::vec4(axis * std::sin(half), std::cos(half));
}
static const glm::vec3 kY = {0, 1, 0};

static AnimationData one_channel(KeyTarget target, KeyStep step, std::vector<float> times, std::vector<glm::vec4> values)
{
    AnimationData d;
    const uint32_t count = static_cast<uint32_t>(times.size());
    d.clips.push_back({"test", times.back(), {{.pose = 0, .target = target, .step = step, .key_count = count}}});
    d.times = std::move(times);
    d.values = std::move(values);
    d.rest.push_back({});
    d.nodes.push_back({.pose = 0});
    CHECK(animation_problem(d).empty());
    return d;
}

static void test_values()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const auto at = [](const AnimationData& d, float t) { return animation_value(d, d.clips[0].channels[0], t); };
    const std::vector<glm::vec4> three = {{1, 2, 3, 0}, {3, 2, 1, 0}, {3, 6, 1, 0}};

    // Linear: exactly the keys at the keys, half way in between, still outside.
    const AnimationData linear = one_channel(KeyTarget::Translation, KeyStep::Linear, {1, 2, 4}, three);
    CHECK(at(linear, 1) == three[0] && at(linear, 2) == three[1] && at(linear, 4) == three[2]);
    CHECK(close_to(at(linear, 1.5f), {2, 2, 2, 0}) && close_to(at(linear, 2.5f), {3, 3, 1, 0}));
    CHECK(at(linear, 0) == three[0] && at(linear, -7) == three[0] && at(linear, 5) == three[2] && at(linear, inf) == three[2]);
    CHECK(at(linear, nan) == three[0]);

    // Step: the old value until the next key's moment.
    const AnimationData step = one_channel(KeyTarget::Translation, KeyStep::Step, {1, 2, 4}, three);
    CHECK(at(step, 1.999f) == three[0] && at(step, 2) == three[1] && at(step, 3.999f) == three[1] && at(step, 4) == three[2] && at(step, 9) == three[2]);

    // One key: that one, always.
    for (const KeyStep s : {KeyStep::Step, KeyStep::Linear}) {
        const AnimationData one = one_channel(KeyTarget::Scale, s, {2}, {{5, 6, 7, 0}});
        for (const float t : {-1.0f, 2.0f, 3.0f}) CHECK(at(one, t) == glm::vec4(5, 6, 7, 0));
    }
    const AnimationData one_cubic = one_channel(KeyTarget::Scale, KeyStep::Cubic, {2}, {{9, 9, 9, 0}, {5, 6, 7, 0}, {8, 8, 8, 0}});
    for (const float t : {-1.0f, 2.0f, 3.0f}) CHECK(at(one_cubic, t) == glm::vec4(5, 6, 7, 0));

    // Two keys at the same moment: a jump. Nothing is divided by zero.
    const AnimationData jump = one_channel(KeyTarget::Translation, KeyStep::Linear, {0, 1, 1, 2}, {glm::vec4(0), glm::vec4(1), glm::vec4(5), glm::vec4(6)});
    CHECK(close_to(at(jump, 0.5f), glm::vec4(0.5f)) && at(jump, 1) == glm::vec4(5) && close_to(at(jump, 1.5f), glm::vec4(5.5f)));
    const AnimationData same = one_channel(KeyTarget::Translation, KeyStep::Linear, {3, 3, 3}, three);
    CHECK(at(same, 2) == three[0] && at(same, 3) == three[2] && at(same, 4) == three[2]);

    // Cubic: x(t) = t^3 between 1 and 3 is met exactly, for its slopes are given.
    const auto cube = [](float t) { return glm::vec4(t * t * t); };
    const auto slope = [](float t) { return glm::vec4(3 * t * t); };
    const AnimationData cubic = one_channel(KeyTarget::Translation, KeyStep::Cubic, {1, 1.5f, 3},
                                            {slope(1), cube(1), slope(1), slope(1.5f), cube(1.5f), slope(1.5f), slope(3), cube(3), slope(3)});
    for (const float t : {1.0f, 1.2f, 1.5f, 2.0f, 2.9f, 3.0f}) CHECK(close_to(at(cubic, t), cube(t), 2e-5f));
    CHECK(at(cubic, 0) == cube(1) && at(cubic, 4) == cube(3));
}

static void test_rotations()
{
    const auto at = [](const AnimationData& d, float t) { return animation_value(d, d.clips[0].channels[0], t); };
    const auto same_turn = [](glm::vec4 a, glm::vec4 b) { return std::abs(std::abs(glm::dot(a, b)) - 1) < 1e-6f; };

    // Even speed along the arc: 30 of 90 degrees after a third of the time.
    // Mixing the numbers instead would give 28.
    const AnimationData quarter = one_channel(KeyTarget::Rotation, KeyStep::Linear, {0, 3}, {turn(kY, 0), turn(kY, 90)});
    CHECK(close_to(at(quarter, 1), turn(kY, 30)) && close_to(at(quarter, 2), turn(kY, 60)));

    // The same rotation has two quaternions of opposite sign. The shorter way
    // is meant: 40 degrees on, not 320 back.
    const AnimationData opposite = one_channel(KeyTarget::Rotation, KeyStep::Linear, {0, 1}, {turn(kY, 10), -turn(kY, 50)});
    CHECK(same_turn(at(opposite, 0.5f), turn(kY, 30)) && same_turn(at(opposite, 1), turn(kY, 50)) && same_turn(at(opposite, 0.25f), turn(kY, 20)));

    // Very close, equal and exactly opposite rotations: always a rotation.
    for (const float degrees : {0.0f, 1e-4f, 0.5f, 179.99f, 180.0f, 360.0f}) {
        const AnimationData d = one_channel(KeyTarget::Rotation, KeyStep::Linear, {0, 1}, {turn(kY, 0), turn(kY, degrees)});
        for (int i = 0; i <= 10; ++i) CHECK(std::abs(glm::length(at(d, static_cast<float>(i) / 10)) - 1) < 1e-6f);
        const float shortest = degrees > 180 ? degrees - 360 : degrees;
        if (degrees == 180.0f) continue;          // both ways are equally short
        CHECK(std::abs(std::abs(glm::dot(at(d, 0.5f), turn(kY, shortest / 2))) - 1) < 1e-6f);
    }
    // Cubic: the curve leaves the rotations and is brought back; and where it
    // passes through nothing at all, there is still an answer.
    const glm::vec4 none(0);
    const AnimationData cubic = one_channel(KeyTarget::Rotation, KeyStep::Cubic, {0, 1}, {none, turn(kY, 0), none, none, turn(kY, 90), none});
    CHECK(same_turn(at(cubic, 0.5f), turn(kY, 45)));
    const AnimationData through = one_channel(KeyTarget::Rotation, KeyStep::Cubic, {0, 1}, {none, turn(kY, 10), none, none, -turn(kY, 10), none});
    CHECK(std::abs(glm::length(at(through, 0.5f)) - 1) < 1e-6f);
}

static void test_worlds()
{
    // A turntable: its axis stands at (10, 0, 0). On it, two metres out, a box
    // that slides; on the box a thing without keys of its own.
    AnimationData d;
    d.times = {0, 4, 0, 2};
    d.values = {turn(kY, 0), turn(kY, 90), {0, 0, 0, 0}, {0, 1, 0, 0}};
    d.rest = {{.translation = {10, 0, 0}, .scale = glm::vec3(2)}, {}};
    d.nodes = {{.pose = 0},
               {.parent = 0, .pose = 1, .fixed = glm::translate(glm::mat4(1), glm::vec3(1, 0, 0))},
               {.parent = 1, .fixed = glm::translate(glm::mat4(1), glm::vec3(0, 0, 3))}};
    d.clips = {{"table", 4, {{.pose = 0, .target = KeyTarget::Rotation, .first_key = 0, .key_count = 2, .first_value = 0}}},
               {"box", 2, {{.pose = 1, .target = KeyTarget::Translation, .first_key = 2, .key_count = 2, .first_value = 2}}}};
    CHECK(animation_problem(d).empty());
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    const auto place = [&](size_t node) { return worlds[node] * glm::vec4(0, 0, 0, 1); };
    animation_worlds(d, 0, poses, worlds);
    CHECK(worlds.size() == 3 && close_to(place(0), {10, 0, 0, 1}) && close_to(place(1), {12, 0, 0, 1}) && close_to(place(2), {12, 0, 6, 1}));
    // After 1 s: 22.5 degrees, +x turned towards -z; the box is half way up.
    animation_worlds(d, 1, poses, worlds);
    const float s = std::sin(glm::radians(22.5f)), c = std::cos(glm::radians(22.5f));
    CHECK(close_to(place(1), {10 + 2 * c, 1, -2 * s, 1}) && close_to(place(2), {10 + 2 * c + 6 * s, 1, -2 * s + 6 * c, 1}));
    CHECK(std::abs(glm::length(glm::vec3(worlds[2][0])) - 2) < 1e-5f);    // the table's size reaches everything on it
    // Each clip begins again after its own length: the box after 2 s.
    animation_worlds(d, 3, poses, worlds);
    CHECK(close_to(worlds[1] * glm::vec4(0, 0, 0, 1), {10 + 2 * std::cos(glm::radians(67.5f)), 1, -2 * std::sin(glm::radians(67.5f)), 1}));
    std::vector<glm::mat4> later;
    animation_worlds(d, 3 + 4 * 1000000.0, poses, later);                 // 46 days on, still to the millimetre
    CHECK(close_to(worlds[2], later[2], 1e-3f));
    for (const double odd : {-1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        animation_worlds(d, odd, poses, worlds);
        CHECK(worlds.size() == 3 && std::isfinite(worlds[2][3].x));
    }
    // A clip of no length is a pose.
    d.clips[0].length = d.clips[1].length = 0;
    animation_worlds(d, 5, poses, worlds);
    CHECK(close_to(place(1), {12, 0, 0, 1}));
}

// Each way in which the numbers can be unusable is found.
static void test_problems()
{
    const AnimationData good = one_channel(KeyTarget::Rotation, KeyStep::Linear, {0, 1, 2}, {turn(kY, 0), turn(kY, 90), turn(kY, 45)});
    const auto refuses = [&](const char* what, const std::function<void(AnimationData&)>& spoil) {
        AnimationData d = good;
        spoil(d);
        const std::string problem = animation_problem(d);
        if (problem.find(what) != std::string::npos) return;
        std::printf("FAIL expected '%s', got '%s'\n", what, problem.c_str());
        ++g_failures;
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    refuses("order", [](AnimationData& d) { d.times = {0, 2, 1}; });
    refuses("order", [&](AnimationData& d) { d.times[1] = nan; });
    refuses("order", [&](AnimationData& d) { d.times[2] = std::numeric_limits<float>::infinity(); });
    refuses("order", [&](AnimationData& d) { d.times[0] = -std::numeric_limits<float>::infinity(); });
    refuses("impossible value", [&](AnimationData& d) { d.values[2].y = nan; });
    refuses("impossible value", [&](AnimationData& d) { d.values[2].y = 1e30f; });
    refuses("no direction", [](AnimationData& d) { d.values[1] = glm::vec4(0); });
    refuses("keys that do not exist", [](AnimationData& d) { d.clips[0].channels[0].key_count = 4; });
    refuses("keys that do not exist", [](AnimationData& d) { d.clips[0].channels[0].key_count = 0; });
    refuses("keys that do not exist", [](AnimationData& d) { d.clips[0].channels[0].first_key = UINT32_MAX; });
    refuses("keys that do not exist", [](AnimationData& d) { d.clips[0].channels[0].first_value = 1; });
    refuses("keys that do not exist", [](AnimationData& d) { d.clips[0].channels[0].step = KeyStep::Cubic; });   // needs nine
    refuses("node that does not exist", [](AnimationData& d) { d.clips[0].channels[0].pose = 1; });
    refuses("node that does not exist", [](AnimationData& d) { d.nodes[0].pose = 1; });
    refuses("before its parent", [](AnimationData& d) { d.nodes[0].parent = 0; });
    refuses("before its parent", [](AnimationData& d) { d.nodes.push_back({.parent = 5}); });
    refuses("length", [&](AnimationData& d) { d.clips[0].length = nan; });
    refuses("length", [](AnimationData& d) { d.clips[0].length = -1; });
    refuses("impossible place", [&](AnimationData& d) { d.nodes[0].fixed[3].x = nan; });
    refuses("impossible place", [&](AnimationData& d) { d.rest[0].scale.x = nan; });
}

// ---- Files ---------------------------------------------------------------------

static void test_file()
{
    // Node 0 stands still, 1 turns, 2 hangs on 1 and slides, 3 hangs on 2, 4
    // stands still beside, 5 hangs on 3 and shows nothing. Mentioned in an
    // order that puts still things last.
    MovingFile f;
    f.nodes = R"({"children":[1,4],"translation":[10,0,0]},{"mesh":0,"children":[2],"translation":[1,0,0],"rotation":[0,0,0,1]},
{"mesh":0,"children":[3]},{"mesh":0,"children":[5],"translation":[0,0,3]},{"mesh":0,"translation":[0,7,0]},{"scale":[2,2,2]})";
    const int times = f.floats({0, 1, 2}, 1), late = f.floats({0.5f, 1.5f}, 1);
    const int turns = f.floats({0, 0, 0, 1, 0, 0.70710678f, 0, 0.70710678f, 0, 1, 0, 0}, 4), slides = f.floats({0, 0, 0, 0, 2, 0}, 3);
    f.keys(1, "rotation", times, turns).keys(2, "translation", late, slides, "STEP").clip("dance");
    ModelData m;
    CHECK(f.load(m) && !says("[warn]"));
    CHECK(m.nodes.size() == 4 && m.instances.size() == 4 && m.moving_instances == 3);
    if (m.nodes.size() != 4 || m.moving_instances != 3) return;
    // Still ones first, and each still knows its instances.
    CHECK(m.nodes[0].moving == kNoNode && close_to(m.instances[0].world[3], {10, 7, 0, 1}));
    for (uint32_t i = 0; i < 4; ++i) CHECK(m.nodes[i].first_instance == i && m.nodes[i].world == m.instances[i].world);
    CHECK(m.animation.nodes.size() == 3 && m.animation.clips.size() == 1 && m.animation.clips[0].name == "dance" && m.animation.clips[0].length == 2);
    // At rest, animation and loader agree on where everything is.
    AnimationData rest = m.animation;
    rest.clips.clear();
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    animation_worlds(rest, 0, poses, worlds);
    for (uint32_t i = 1; i < 4; ++i) CHECK(close_to(worlds[m.nodes[i].moving], m.nodes[i].world));
    // After a second and a half: turned by 135 degrees, slid up.
    animation_worlds(m.animation, 1.5, poses, worlds);
    const float r = 3 * std::sqrt(0.5f);
    CHECK(close_to(worlds[m.nodes[3].moving][3], {11 + r, 2, -r, 1}));

    // Normalised numbers for rotations.
    MovingFile bytes;
    bytes.nodes = R"({"mesh":0})";
    const int16_t packed[8] = {0, 0, 0, 32767, 0, 32767, 0, 0};
    bytes.keys(0, "rotation", bytes.floats({0, 1}, 1), bytes.data(packed, 16, 2, "VEC4", 5122, true)).clip("bytes");
    CHECK(bytes.load(m) && m.moving_instances == 1);
    animation_worlds(m.animation, 0.5, poses, worlds);
    CHECK(close_to(worlds[0][0], {0, 0, -1, 0}));

    // The same node placed twice moves twice.
    MovingFile twice = f;
    twice.scene = "0,0";
    CHECK(twice.load(m) && m.instances.size() == 8 && m.moving_instances == 6 && m.animation.nodes.size() == 6 && m.animation.rest.size() == 2);
}

// Who leaves their place, and who only sways there?
static void test_travellers()
{
    // The first slides by 60 cm, the second by 40, the third hangs on the first and has no keys, the last stands still.
    MovingFile f;
    f.nodes = R"({"mesh":0,"children":[2]},{"mesh":0},{"mesh":0},{"mesh":0})";
    f.scene = "0,1,3";
    const int times = f.floats({0, 1, 2}, 1);
    f.keys(0, "translation", times, f.floats({0, 0, 0, 0, 0.6f, 0, 0, 0, 0}, 3)).keys(1, "translation", times, f.floats({0, 0, 0, 0.4f, 0, 0, 0, 0, 0}, 3)).clip("slide");
    ModelData m;
    CHECK(f.load(m) && m.nodes.size() == 4 && m.moving_instances == 3 && m.travelling_instances == 2);
    if (m.nodes.size() != 4) return;
    // Those that leave come last, also here, where the file has one of them first.
    CHECK(m.nodes[0].moving == kNoNode && !m.nodes[0].travels && !m.nodes[1].travels && m.nodes[1].moving != kNoNode && m.nodes[2].travels && m.nodes[3].travels);
}

static void test_choices()
{
    ModelData m;
    const auto one_mesh = [] {
        MovingFile f;
        f.nodes = R"({"mesh":0},{"mesh":0},{"translation":[1,1,1]})";
        f.scene = "0,1,2";
        return f;
    };
    // Two clips of different nodes play together; a third that moves a node
    // which moves already is left out, and that is said.
    MovingFile f = one_mesh();
    const int t = f.floats({0, 1}, 1), v = f.floats({0, 0, 0, 1, 1, 1}, 3);
    f.keys(0, "translation", t, v).clip("walk").keys(1, "scale", t, v).clip("grow").keys(0, "scale", t, v).keys(1, "translation", t, v).clip("run");
    CHECK(f.load(m) && m.animation.clips.size() == 2 && m.moving_instances == 2);
    CHECK(says("only the first of several animations of an object is played") && says("'run'"));
    // Or one is chosen by its number, and nobody is told of the others.
    const auto play = [&](uint32_t number) {
        ModelData chosen;
        CHECK(model_load(g_out / "ldr_file.gltf", chosen, {}, number));
        std::string names;
        for (const AnimationClip& c : chosen.animation.clips) names += c.name + ' ';
        return names;
    };
    CHECK(play(kAllAnimations) == "walk grow " && play(0) == "walk " && play(2) == "run " && play(3) == "walk grow ");
    // What moves without showing anything is no concern of ours.
    MovingFile empty = one_mesh();
    empty.keys(2, "translation", empty.floats({0, 1}, 1), empty.floats({0, 0, 0, 1, 1, 1}, 3)).clip("ghost");
    CHECK(empty.load(m) && m.moving_instances == 0 && m.animation.nodes.empty() && m.animation.clips.empty() && m.animation.times.empty());
    // Morph targets, extensions' targets and nodes given as a matrix: said, not done.
    MovingFile other = one_mesh();
    other.nodes = R"({"mesh":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,3,0,0,1]},{"mesh":0},{"translation":[1,1,1]})";
    const int t2 = other.floats({0, 1}, 1), v2 = other.floats({0, 0, 0, 1, 1, 1}, 3);
    other.keys(0, "translation", t2, v2).keys(-1, "translation", t2, v2).keys(1, "pointer", t2, v2).clip("odd");
    CHECK(other.load(m) && m.moving_instances == 0 && says("is ignored") && says("'odd'"));
    CHECK(close_to(m.instances[0].world[3], {3, 0, 0, 1}));
    // Many keys cost hardly more than a few: looking at each of them would
    // take thousands of times as long. Compared with each other, because a
    // limit in microseconds would judge the machine and the build.
    const auto time_for = [&](int keys) {
        MovingFile many;
        many.nodes = R"({"mesh":0})";
        many.scene = "0";
        std::vector<float> times, places;
        for (int i = 0; i < keys; ++i) times.push_back(static_cast<float>(i)), places.insert(places.end(), {0, static_cast<float>(i), 0});
        const int all_times = many.floats(times, 1), all_places = many.floats(places, 3);
        for (int i = 1; i < 300; ++i) {
            many.nodes += R"(,{"mesh":0})";
            many.scene += std::format(",{}", i);
            many.keys(i, "translation", all_times, all_places);
        }
        many.clip("many");
        CHECK(many.load(m) && m.moving_instances == 299);
        const size_t stored = static_cast<size_t>(keys);
        CHECK(m.animation.times.size() == stored && m.animation.values.size() == stored);   // shared, as in the file
        std::vector<NodePose> poses;
        std::vector<glm::mat4> worlds;
        double best = 1e30;                    // of several: whatever else runs only makes it slower
        for (int n = 0; n < 20; ++n) {
            const auto start = std::chrono::steady_clock::now();
            // Late in the animation, where many keys lie before the right one.
            for (int i = 0; i < 5; ++i) animation_worlds(m.animation, (0.9 + 0.001 * (n + i)) * (keys - 1), poses, worlds);
            best = std::min(best, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 5);
        }
        std::printf("299 moving nodes, %d keys: %.1f us per frame\n", keys, best);
        return best;
    };
    const double few = time_for(2), many = time_for(100000);
    CHECK(many < 20 * few);
}

static void test_damaged()
{
    ModelData m;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const auto with = [](std::vector<float> times, std::vector<float> values, int components, const char* path, const char* step = nullptr) {
        MovingFile f;
        const int t = f.floats(times, 1), v = f.floats(values, components);
        f.keys(0, path, t, v, step).clip("bad");
        return f;
    };
    const std::vector<float> places = {0, 0, 0, 1, 1, 1};
    CHECK(with({0, 1}, places, 3, "translation").load(m) && m.moving_instances > 0);
    // Damaged keys: the model is shown, only that part of it does not move.
    const auto stands_still = [&](const MovingFile& f, const std::string& why) {
        const bool loaded = f.load(m);
        CHECK(loaded && m.moving_instances == 0 && m.animation.clips.empty() && !m.instances.empty());
        CHECK(says("a damaged part of an animation is left out") && says(why));
    };
    stands_still(with({0, nan}, places, 3, "translation"), "times cannot be read");
    stands_still(with({1, 0}, places, 3, "translation"), "order");
    stands_still(with({0, 1}, {0, 0, 0, nan, 1, 1}, 3, "translation"), "keys cannot be read");
    stands_still(with({0, 1}, {0, 0, 0, 1e20f, 1, 1}, 3, "translation"), "keys cannot be read");
    stands_still(with({}, {}, 3, "translation"), "no keys");
    stands_still(with({0, 1}, places, 3, "rotation"), "keys cannot be read");                       // three numbers are no rotation
    stands_still(with({0, 1}, {0, 0, 0, 0, 0, 0, 0, 1}, 4, "rotation"), "no direction");
    stands_still(with({0, 1}, {0, 0, 0, 0, 0, 0, 0, 1}, 4, "translation"), "keys cannot be read");
    // One bad part takes no other with it. A slope may be zero, a value not.
    MovingFile half = with({0, 1}, places, 3, "translation");
    half.keys(0, "rotation", half.floats({1, 0}, 1), half.floats({0, 0, 0, 1, 0, 0, 0, 1}, 4)).clip("half");
    half.animations.clear();
    const int t = half.floats({0, 1}, 1);
    half.keys(0, "translation", t, half.floats(places, 3)).keys(0, "rotation", t, half.floats({0, 0, 0, 1, 0, 0, 0, 0}, 4));
    half.keys(0, "scale", t, half.floats({0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0}, 3), "CUBICSPLINE").clip("half");
    CHECK(half.load(m) && m.moving_instances > 0 && m.animation.clips.size() == 1 && m.animation.clips[0].channels.size() == 2 && says("no direction"));
    const auto turning = [&](const std::vector<float>& values) { return with({0, 1}, values, 4, "rotation", "CUBICSPLINE"); };
    CHECK(turning({0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0}).load(m) && m.moving_instances > 0);
    stands_still(turning({0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1}), "no direction");
    // Nor does one of a node that shows nothing.
    MovingFile ghost;
    ghost.nodes = R"({"mesh":0},{"translation":[1,1,1]})";
    ghost.scene = "0,1";
    ghost.keys(1, "rotation", ghost.floats({1, 0}, 1), ghost.floats({0, 0, 0, 0, 0, 0, 0, 0}, 4)).clip("ghost");
    CHECK(ghost.load(m) && m.instances.size() == 1);
    // Fewer values than keys: refused by the reader of glTF files itself.
    CHECK(!with({0, 1, 2}, places, 3, "translation").load(m));                 // three times, two places
    CHECK(!with({0, 1}, places, 3, "translation", "CUBICSPLINE").load(m));     // needs six
    MovingFile outside = with({0, 1}, places, 3, "translation");
    outside.accessors += R"(,{"bufferView":0,"componentType":5126,"count":1000000,"type":"VEC3"})";
    CHECK(!outside.keys(0, "scale", outside.count - 2, outside.count).clip("outside").load(m));
    MovingFile nowhere = with({0, 1}, places, 3, "translation");
    CHECK(!nowhere.keys(99, "scale", nowhere.count - 2, nowhere.count - 1).clip("nowhere").load(m));
    CHECK(!nowhere.keys(0, "scale", 77, nowhere.count - 1).clip("nowhere").load(m));
    // Small in the file, huge in memory: nothing but zeros, many times over.
    MovingFile huge;
    huge.accessors += R"(,{"componentType":5126,"count":1000000,"type":"SCALAR"})";
    for (int i = 0; i < 20; ++i) {
        huge.accessors += R"(,{"componentType":5126,"count":1000000,"type":"VEC3"})";
        huge.nodes += R"(,{"mesh":0})";
        huge.scene += std::format(",{}", i + 1);
        huge.keys(i, "translation", huge.count, huge.count + 1 + i);
    }
    CHECK(huge.clip("huge").load(m) && says("too many keys") && m.instances.size() == 21 && m.moving_instances == 12);     // 12 million values fit

    // The same million keys named by one channel or by two thousand: they are
    // checked once. (An outside reader measured 2.2 s for 400 and 28 s for 5000.)
    const auto time_for = [&](int channels) {
        MovingFile f;
        f.nodes = R"({"mesh":0})";
        f.scene = "0";
        f.accessors += R"(,{"componentType":5126,"count":1000000,"type":"SCALAR"},{"componentType":5126,"count":1000000,"type":"VEC3"})";
        for (int i = 1; i <= channels; ++i) {
            f.nodes += R"(,{"mesh":0})";
            f.scene += std::format(",{}", i);
            f.keys(i, "translation", f.count, f.count + 1);
        }
        f.clip("shared");
        const auto start = std::chrono::steady_clock::now();
        CHECK(f.load(m) && m.moving_instances == static_cast<uint32_t>(channels));
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    const double one = time_for(1), many = time_for(2000);
    std::printf("a million keys: named by 1 channel %.0f ms, by 2000 %.0f ms\n", one, many);
    CHECK(many < 5 * one + 200);
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_animation <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    test_values();
    test_rotations();
    test_worlds();
    test_problems();
    test_file();
    test_travellers();
    test_choices();
    test_damaged();
    std::printf(g_failures == 0 ? "animation tests passed\n" : "%d animation tests FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
