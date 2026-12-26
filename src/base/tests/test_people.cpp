// People in the streets (base/people.h), without a GPU: the text that says what they do, honest and damaged; what feet do in a movement;
// rounds that begin again without a jump; kerbs; arms that hold something; and what becomes of a scene when they join it. The people are cats:
// they are the only ones that everybody has. A person of eleven joints is made here.
#include "base/log.h"
#include "base/model_data.h"
#include "base/moving.h"
#include "base/people.h"
#include "base/vertex_pack.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>

using glm::vec3;

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// ---- The text -----------------------------------------------------------------

static const char* const kText = R"(# somebody with an umbrella, somebody who goes in circles
cast downloaded/people/people.gltf
person anna woman_coat     # a remark
  gait walk_stroll_01 0.9
  tall 0.97
  begins 12
  takes 40
  tint 1 0.5 0.25
  drenched
  carries umbrella_red hand_left umbrella_idle_01
  from 1 0.112 -2 90
  stands idle_neutral_01 idle_look_around_01
  walks 2 0.112 -2, 3 0 -2
  turns -45
person ben man_suit
  round 0 0 0  5 0 0  5 0 5
)";

static void test_text()
{
    PeopleLines lines;
    uint32_t line = 99;
    CHECK(parse_people(kText, lines, line) && line == 0);
    CHECK(lines.casts.size() == 1 && lines.people.size() == 2);
    const PersonLine &anna = lines.people[0], &ben = lines.people[1];
    CHECK(anna.name == "anna" && anna.body == "woman_coat" && anna.gait == "walk_stroll_01" && anna.speed == 0.9f && anna.tall == 0.97f);
    CHECK(anna.begins == 12 && anna.takes == 40 && anna.tint == vec3(1, 0.5f, 0.25f) && anna.drenched && !ben.drenched);
    CHECK(anna.carries == "umbrella_red" && anna.hand == "hand_left" && anna.held == "umbrella_idle_01");
    CHECK(anna.from == vec3(1, 0.112f, -2) && anna.yaw == 90 && anna.acts.size() == 3);
    CHECK(anna.acts[0].does.size() == 2 && anna.acts[1].through.size() == 2 && anna.acts[1].through[1] == vec3(3, 0, -2) && anna.acts[2].yaw == -45);
    CHECK(ben.gait == "walk_neutral" && ben.round.size() == 3 && ben.acts.empty());
    CHECK(parse_people("", lines, line) && lines.people.empty() && lines.casts.empty());

    // Weather, somebody to talk to, a high stool.
    CHECK(parse_people("person a b\n comes rain\n carries u h m\n carries v h n rain\n carries w h o dry\n talks chats -0.5 1\n feet 0.1 0.2\n trousers 1 2 3\n hair 3 2 1\n stands x\nperson c d\n carries v h n rain\n stands x\n", lines, line));
    const PersonLine &a = lines.people[0], &c = lines.people[1];
    CHECK(!a.comes[0] && a.comes[1] && c.comes[0] && c.comes[1] && a.talks == "chats" && a.beside == glm::vec2(-0.5f, 1) && a.rests && a.feet == glm::vec2(0.1f, 0.2f) && !c.rests);
    CHECK(a.trousers == vec3(1, 2, 3) && a.hair == vec3(3, 2, 1) && a.tint == vec3(1));
    CHECK(a.carries == "u" && line_today(a, true).carries == "v" && line_today(a, true).held == "n" && line_today(a, false).carries == "w");
    CHECK(c.carries.empty() && line_today(c, false).carries.empty() && line_today(c, true).carries == "v" && line_today(c, true).hand == "h");
    CHECK(parse_people(kText, lines, line));

    // What is wrong is refused, with its line, and nothing changes.
    CHECK(parse_people(kText, lines, line));
    const std::string head = "person a b\n";
    const std::vector<std::pair<std::string, uint32_t>> wrong = {
        {"stands x\n", 1},                              // nobody is there yet
        {"cast ../secret.gltf\n", 1}, {"cast /etc/x.gltf\n", 1}, {"cast C:\\x.gltf\n", 1}, {"cast\n", 1}, {"cast a b\n", 1},
        {"person a\n", 1}, {"person a b c\n", 1},
        {head, 1},                                      // does nothing
        {head + "stands x\nround 0 0 0 1 0 0 1 0 1\n", 1},      // both
        {head + "person c d\nstands x\n", 1},
        {head + "walks 1 2\n", 2}, {head + "walks\n", 2}, {head + "walks 1 0 nan\n", 2}, {head + "walks 1 0 1e30\n", 2}, {head + "walks 1 0 x\n", 2},
        {head + "round 0 0 0 1 0 0\n", 2}, {head + "tall 0\n", 2}, {head + "tall 1 2\n", 2}, {head + "takes 0\n", 2}, {head + "begins -1\n", 2},
        {head + "gait\n", 2}, {head + "gait x 0\n", 2}, {head + "gait x -1\n", 2}, {head + "carries u hand\n", 2}, {head + "drenched yes\n", 2},
        {head + "dances\n", 2}, {head + "from 1 2 3\n", 2}, {head + "tint 1 1 -1\n", 2}, {head + "hair 1 1\n", 2}, {head + "trousers 1 1 11\n", 2},
        {head + "comes snow\n", 2}, {head + "comes\n", 2}, {head + "comes rain dry\n", 2}, {head + "carries u h m snow\n", 2}, {head + "talks\n", 2}, {head + "talks x 1\n", 2}, {head + "feet 0.1\n", 2}, {head + "feet 0.1 3\n", 2}, {head + "stands x\nturns\n", 3},
    };
    for (const auto& [text, where] : wrong) {
        const bool refused = !parse_people(text, lines, line);
        if (!refused || line != where || lines.people.size() != 2) std::printf("FAIL accepted, or the wrong line (%u): %s\n", line, text.c_str()), ++g_failures;
    }
    // Any other damage: refused or not, nothing breaks.
    std::mt19937 dice(7);
    for (int i = 0; i < 3000; ++i) {
        std::string text = kText;
        for (int k = 0; k < 4; ++k) {
            const size_t at = dice() % text.size();
            if (dice() % 3 == 0) text.erase(at, dice() % 20);
            else text[at] = static_cast<char>(dice() % 256);
        }
        PeopleLines out;
        if (parse_people(text, out, line)) for (const PersonLine& p : out.people) CHECK(p.round.empty() != p.acts.empty());
    }
}

// ---- Places on the ground --------------------------------------------------------

static void test_footings()
{
    const Footing a{{1, 0.5f, 2}, 0.7f}, b{{-3, 0, 4}, -2.1f};
    const vec3 p(0.3f, 0.2f, -0.9f);
    CHECK(glm::distance((a * b)(p), a(b(p))) < 1e-5f);
    CHECK(glm::distance(a.inverse()(a(p)), p) < 1e-5f && glm::distance((a * a.inverse())(p), p) < 1e-5f);
    // To the left is positive, and 0 looks along -z, as for cameras.
    const Footing left{{}, glm::radians(90.0f)};
    CHECK(glm::distance(left(vec3(0, 0, -1)), vec3(-1, 0, 0)) < 1e-6f);
}

// ---- A person of eleven joints ----------------------------------------------------

struct Made {
    People people;
    void joint(const std::string& name, uint32_t above, vec3 at)
    {
        AnimationData& a = people.moves;
        a.nodes.push_back({.parent = above, .pose = static_cast<uint32_t>(a.rest.size())});
        a.names.push_back(name);
        a.rest.push_back({.translation = at});
    }
    // At each of these moments so much is added to a joint's place, or it is turned around x by so many degrees.
    void channel(AnimationClip& clip, uint32_t joint, KeyTarget target, const std::vector<float>& times, const std::vector<glm::vec4>& values)
    {
        AnimationData& a = people.moves;
        clip.channels.push_back({.pose = joint, .target = target, .step = KeyStep::Linear, .first_key = static_cast<uint32_t>(a.times.size()), .key_count = static_cast<uint32_t>(times.size()), .first_value = static_cast<uint32_t>(a.values.size())});
        a.times.insert(a.times.end(), times.begin(), times.end());
        for (const glm::vec4& v : values) a.values.push_back(target == KeyTarget::Translation ? v + glm::vec4(a.rest[joint].translation, 0) : glm::vec4(std::sin(glm::radians(v.x) / 2), 0, 0, std::cos(glm::radians(v.x) / 2)));
        clip.length = std::max(clip.length, times.back());
    }
};
static Made stick_figure()
{
    Made m;
    m.joint("stick", kNoNode, {0, 1, 0});
    for (const float side : {-1.0f, 1.0f}) {
        const std::string s = side < 0 ? "left" : "right";
        const auto first = static_cast<uint32_t>(m.people.moves.nodes.size());
        m.joint("thigh_" + s, 0, {side * 0.1f, 0, 0});
        m.joint("shin_" + s, first, {0, -0.45f, -0.05f});
        m.joint("foot_" + s, first + 1, {0, -0.45f, 0.05f});
        m.joint("toes_" + s, first + 2, {0, -0.09f, -0.15f});
    }
    m.joint("arm_left", 0, {-0.2f, 0.4f, 0});
    m.joint("hand_left", 9, {0, -0.5f, 0});
    AnimationClip rest{.name = "rest"}, holds{.name = "holds"};
    m.channel(rest, 0, KeyTarget::Translation, {0, 1, 2}, {glm::vec4(0), glm::vec4(0.02f, 0, 0, 0), glm::vec4(0)});
    m.channel(rest, 9, KeyTarget::Rotation, {0, 2}, {glm::vec4(5), glm::vec4(5)});
    m.channel(holds, 0, KeyTarget::Translation, {0, 3}, {glm::vec4(0.3f, 0, 0, 0), glm::vec4(0.3f, 0, 0, 0)});
    m.channel(holds, 9, KeyTarget::Rotation, {0, 1.5f, 3}, {glm::vec4(80), glm::vec4(100), glm::vec4(80)});
    m.people.moves.clips = {rest, holds};
    return m;
}

static void test_arms(uint32_t mistake, bool& arm_noticed)
{
    Made m = stick_figure();
    CHECK(animation_problem(m.people.moves).empty());
    CHECK(skeletons_find(m.people).empty() && m.people.skeletons.size() == 1 && m.people.skeletons[0].legs.size() == 2);
    const Skeleton& s = m.people.skeletons[0];
    CHECK(s.count == 11 && s.legs[0].thigh == 1 && s.legs[0].shin == 2 && s.legs[0].foot == 3 && s.legs[0].toes == 4 && s.movements.size() == 2);
    for (const auto& [name, movement] : s.movements) {
        CHECK(!movement.strides && movement.feet.size() == 2);
        for (const auto& stands : movement.feet) CHECK(stands.size() == 1 && stands[0].from == 0 && std::abs(stands[0].to - movement.length) < 1e-4f && stands[0].flat);
    }
    PersonLine line{.name = "a", .body = "stick", .tall = 1.1f, .carries = "umbrella", .held = "holds", .hand = "hand_left", .from = {3, 0.5f, 4}, .yaw = 90, .acts = {{.does = {"rest"}}}};
    Person p;
    CHECK(person_plan(m.people, line, 0, p, mistake).empty() && std::abs(p.length - 2) < 1e-6);
    p.first_node = 0;
    std::vector<NodePose> poses = m.people.moves.rest;
    bool arm = true, body = true;
    for (const double t : {0.0, 0.7, 1.5, 1.99, 2.0, 5.3}) {
        person_poses(m.people, p, m.people.moves.nodes, t, poses);
        // The arm is that of "holds", at the same moment of the clock; hips and legs are those of "rest", where the round has them.
        const double held = std::fmod(t, 3.0);
        const float angle = static_cast<float>(80 + 20 * (held < 1.5 ? held / 1.5 : 2 - held / 1.5));
        arm = arm && std::abs(glm::degrees(glm::angle(poses[9].rotation)) - angle) < 0.05f;
        const float x = 0.02f * static_cast<float>(1 - std::abs(1 - std::fmod(t, 2.0)));
        // Looking along -x: what was to the right is now away from us, and 10 % larger. y: the ground, and no part of "holds".
        body = body && glm::distance(poses[0].translation, vec3(3, 0.5f + 1.1f, 4 - 1.1f * x)) < 1e-4f && poses[0].scale == vec3(1.1f);
    }
    if (mistake == 0) CHECK(arm && body);
    arm_noticed = !arm;
    // Names that nobody has.
    for (const auto& change : std::vector<std::function<void(PersonLine&)>>{[](PersonLine& l) { l.held = "waves"; }, [](PersonLine& l) { l.hand = "hand_right"; }, [](PersonLine& l) { l.hand = "foot_left"; },
             [](PersonLine& l) { l.acts[0].does = {"jumps"}; }, [](PersonLine& l) { l.acts.push_back({.kind = ActLine::Kind::Walks, .through = {{9, 0, 9}}}); }, [](PersonLine& l) { l.acts.push_back({.kind = ActLine::Kind::Turns, .yaw = 0}); }}) {
        PersonLine other = line;
        change(other);
        Person nobody;
        CHECK(!person_plan(m.people, other, 0, nobody).empty());
    }
    CHECK(!person_plan(m.people, line, 7, p).empty());
}

// A high stool: hips and arms are those of the recording, the feet are on its ring.
static void test_stool()
{
    Made m = stick_figure();
    CHECK(skeletons_find(m.people).empty());
    for (const bool wrong : {false, true}) {
        Person p;
        const PersonLine line{.name = "a", .body = "stick", .from = {3, 0.5f, 4}, .yaw = 90, .rests = true, .feet = {0.2f, 0.15f}, .acts = {{.does = {"rest"}}}};
        CHECK(person_plan(m.people, line, 0, p, wrong ? kBreakHangingFeet : 0).empty());
        p.first_node = 0;
        std::vector<NodePose> poses = m.people.moves.rest;
        std::vector<glm::mat4> worlds(poses.size());
        bool there = true;
        for (const double t : {0.0, 0.4, 1.3, 1.99}) {
            person_poses(m.people, p, m.people.moves.nodes, t, poses);
            for (size_t j = 0; j < worlds.size(); ++j) worlds[j] = (m.people.moves.nodes[j].parent == kNoNode ? glm::mat4(1) : worlds[m.people.moves.nodes[j].parent]) * pose_matrix(poses[j]);
            // Looking along -x. An ankle is 10 cm above its sole, and in the recording the feet sway by 2 cm with the hips.
            for (const auto& [foot, side] : {std::pair{3, 1.0f}, {7, -1.0f}}) there = there && glm::distance(vec3(worlds[static_cast<size_t>(foot)][3]), vec3(3 - 0.2f, 0.5f + 0.15f + 0.1f, 4 + side * 0.1f)) < 0.023f;
        }
        CHECK(there == !wrong);
    }
}

// ---- Faces ------------------------------------------------------------------------

// The same with a head on it that has two eyes and lids. Three movements: "rest", in which nothing in the face moves; "talks", in which the eyes
// are closed for a moment after half a second; and the one from which still faces borrow, with a glance and two moments of closed eyes.
static Made stick_with_face()
{
    Made m = stick_figure();
    AnimationData& a = m.people.moves;
    const auto head = static_cast<uint32_t>(a.nodes.size());
    m.joint("Head", 0, {0, 0.6f, 0});
    for (const char* side : {"L", "R"}) {
        const float x = *side == 'L' ? -0.03f : 0.03f;
        m.joint(std::string(side) + "Eye", head, {x, 0.08f, -0.08f});
        m.joint(std::string(side) + "EyeBlinkTop", head, {x, 0.085f, -0.1f});
        m.joint(std::string(side) + "EyeBlinkBottom", head, {x, 0.075f, -0.1f});
    }
    const glm::vec4 shut(0, -0.01f, 0, 0);
    AnimationClip talks{.name = "talks"}, idle{.name = kFaceMovement};
    m.channel(talks, 0, KeyTarget::Translation, {0, 3}, {glm::vec4(0), glm::vec4(0)});
    m.channel(talks, 9, KeyTarget::Rotation, {0, 3}, {glm::vec4(5), glm::vec4(5)});        // as in "rest", or it would not go on from there
    m.channel(idle, 0, KeyTarget::Translation, {0, 5}, {glm::vec4(0.4f, 0, 0, 0), glm::vec4(0.4f, 0, 0, 0)});
    for (const uint32_t eye : {head + 1, head + 4}) {
        m.channel(talks, eye + 1, KeyTarget::Translation, {0, 0.4f, 0.5f, 0.7f, 3}, {glm::vec4(0), glm::vec4(0), shut, glm::vec4(0), glm::vec4(0)});
        m.channel(idle, eye + 1, KeyTarget::Translation, {0, 1.0f, 1.1f, 1.3f, 3.8f, 3.9f, 4.1f, 5}, {glm::vec4(0), glm::vec4(0), shut, glm::vec4(0), glm::vec4(0), shut, glm::vec4(0), glm::vec4(0)});
        m.channel(idle, eye, KeyTarget::Rotation, {0, 5}, {glm::vec4(20), glm::vec4(20)});
    }
    a.clips.push_back(talks), a.clips.push_back(idle);
    return m;
}

static void test_faces(uint32_t mistake, bool& noticed)
{
    Made m = stick_with_face();
    CHECK(animation_problem(m.people.moves).empty() && skeletons_find(m.people).empty());
    const Skeleton& s = m.people.skeletons[0];
    CHECK(std::ranges::count(s.face, true) == 6 && !s.face[0] && !s.face[11] && s.face[12] && s.face[17]);
    CHECK(!s.movement("rest")->blinks && !s.movement("holds")->blinks && s.movement("talks")->blinks && s.movement(kFaceMovement)->blinks);
    // Of two who do the same, each has a face of their own.
    Person people[2];
    const PersonLine line{.name = "a", .body = "stick", .acts = {{.does = {"rest", "talks"}}}};
    for (uint32_t n = 0; n < 2; ++n) {
        people[n].number = n;
        const std::string problem = person_plan(m.people, line, 0, people[n], mistake);
        CHECK(problem.empty() && std::abs(people[n].length - 5) < 1e-6);
        if (!problem.empty()) { std::printf("%s\n", problem.c_str()); return; }
        people[n].first_node = 0;
    }
    std::vector<NodePose> poses[2] = {m.people.moves.rest, m.people.moves.rest}, idle = m.people.moves.rest;
    const auto lid = [](const std::vector<NodePose>& pose) { return pose[13].translation.y - pose[14].translation.y; };
    const auto turned = [](const std::vector<NodePose>& pose) { return glm::degrees(glm::angle(pose[12].rotation)); };
    int alone[2] = {}, together = 0;       // sixtieths of a second with closed eyes, while "rest" is played
    float quickest = 0, before = -1;
    bool hips = true, talks = true;
    for (int i = 0; i < 60 * 50; ++i) {
        const double t = i / 60.0, in_round = std::fmod(t, 5.0);
        bool shut[2];
        for (int n = 0; n < 2; ++n) {
            person_poses(m.people, people[n], m.people.moves.nodes, t, poses[n]);
            shut[n] = in_round < 2 && lid(poses[n]) < 0.005f;
            alone[n] += shut[n];
            hips = hips && std::abs(poses[n][0].translation.x) < 0.021f;        // 0.4 if the whole body were borrowed
            if (in_round > 2 && in_round < 5) talks = talks && turned(poses[n]) < 0.01f && (std::abs(in_round - 2.5) > 0.01 || lid(poses[n]) < 0.002f);
        }
        together += shut[0] && shut[1];
        if (before >= 0) quickest = std::max(quickest, std::abs(turned(poses[0]) - before));
        before = turned(poses[0]);
    }
    CHECK(hips && talks);
    // One face changes into the other within a third of a second: 20 degrees in 18 pictures, at most half as fast again as on average.
    CHECK(quickest < 20.0f / 18 * 1.6f);
    noticed = alone[0] == 0 || alone[1] == 0 || together > alone[0] / 3;
    if (mistake == 0) std::printf("closed eyes: %d and %d pictures, %d of them together; an eye turns by %.1f degrees at most\n", alone[0], alone[1], together, static_cast<double>(quickest));
    // Whoever holds something borrows an arm as well.
    PersonLine both = line;
    both.carries = "umbrella", both.held = "holds", both.hand = "hand_left";
    Person p;
    CHECK(person_plan(m.people, both, 0, p).empty() && p.loans.size() == 2);
    p.first_node = 0;
    person_poses(m.people, p, m.people.moves.nodes, 1.1, poses[0]);
    CHECK(lid(poses[0]) < 0.002f && glm::degrees(glm::angle(poses[0][9].rotation)) > 80);
    // Whoever closes their eyes in all they do borrows nothing.
    PersonLine alive = line;
    alive.acts[0].does = {"talks"};
    Person q;
    CHECK(person_plan(m.people, alive, 0, q).empty() && q.loans.empty());
}

// Whoever talks to somebody beside them has the arms and the head of another recording, and looks aside now and then.
static void test_talking()
{
    Made m = stick_figure();
    m.joint("Neck", 0, {0, 0.5f, 0});
    m.joint("Head", 11, {0, 0.1f, 0});
    m.people.moves.nodes[9].parent = 0;
    AnimationClip chats{.name = "chats"};
    m.channel(chats, 0, KeyTarget::Translation, {0, 3}, {glm::vec4(0.3f, 0, 0, 0), glm::vec4(0.3f, 0, 0, 0)});
    m.channel(chats, 12, KeyTarget::Rotation, {0, 3}, {glm::vec4(20), glm::vec4(20)});
    m.people.moves.clips.push_back(chats);
    CHECK(skeletons_find(m.people).empty());
    for (const bool wrong : {false, true}) {
        Person p;
        const PersonLine line{.name = "a", .body = "stick", .talks = "chats", .beside = {-0.6f, 0}, .acts = {{.does = {"rest"}}}};
        CHECK(person_plan(m.people, line, 0, p, wrong ? kBreakTalksToNobody : 0).empty() && p.loans.size() == 1);
        p.first_node = 0;
        std::vector<NodePose> poses = m.people.moves.rest;
        float left = 0, right = 0, least = 90, quickest = 0, before = 0;
        bool hips = true;
        for (int i = 0; i < 60 * 30; ++i) {
            person_poses(m.people, p, m.people.moves.nodes, i / 60.0, poses);
            const vec3 ahead = poses[0].rotation * poses[11].rotation * poses[12].rotation * vec3(0, 0, -1);
            const float yaw = glm::degrees(std::atan2(-ahead.x, -ahead.z));
            left = std::max(left, yaw), right = std::min(right, yaw), least = std::min(least, std::abs(yaw)), hips = hips && std::abs(poses[0].translation.x) < 0.021f;
            if (i > 0) quickest = std::max(quickest, std::abs(yaw - before));
            before = yaw;
        }
        CHECK(hips && right > -0.5f && least < 0.5f && quickest < 2);
        CHECK((left > 40 && left < 45) == !wrong);       // three quarters of a radian: somebody is on the left
    }
}

// ---- Cats in a yard -----------------------------------------------------------------

struct Yard {
    ModelData model;
    bool ok = false;
    const People& people() const { return *model.animation.people; }
};
static ModelData g_yard;
static std::vector<ModelData> g_cast;
static PeopleRead with_cast(const PeopleLines& lines)
{
    PeopleRead read{.lines = lines, .casts = g_cast};
    people_know(read);
    return read;
}
static Yard yard_with(const std::string& text, uint32_t mistake = 0, bool rains = false)
{
    Yard y{g_yard};
    PeopleLines lines;
    uint32_t line = 0;
    CHECK(parse_people(text, lines, line));
    y.ok = people_join(y.model, with_cast(lines), rains, mistake) && y.model.animation.people;
    return y;
}
static const char* const kCats = R"(person sits cat
  from 0 0 0 0
  stands sit_still
person walks cat
  from 1.0 0 0.5 0
  stands sit_look
  walks 0.9 0 -1.6
  stands sit_wash
  walks 1.0 0 0.5
person climbs cat
  takes 12.5
  begins 3
  round 0.6 0 2  1.44 0 2  1.56 0.112 2  2.6 0.112 2  3.2 0.112 2.6  2.6 0.112 3.2  1.56 0.112 3.2  1.44 0 3.2  0.6 0 3.2  0 0 2.6
)";

static void test_movements()
{
    People people;
    people.moves = g_cast[0].animation;
    CHECK(skeletons_find(people).empty() && people.skeletons.size() == 1);
    const Skeleton& s = people.skeletons[0];
    CHECK(s.name == "cat" && s.legs.size() == 4 && s.movements.size() >= 12);
    const Movement* walk = s.movement("walk_neutral");
    CHECK(walk && walk->strides && std::abs(glm::distance(walk->begin.at, walk->end.at) - 0.40f) < 1e-3f && std::abs(walk->length - 0.8f) < 1e-3f);
    CHECK(!s.movement("walk_start")->strides && !s.movement("sit_look")->strides && !s.movement("swims"));
    // Each paw is on the ground for two thirds of the stride, and they come down one after the other: behind, before it, and the other side.
    std::vector<std::pair<float, std::string>> down;
    for (size_t leg = 0; walk && leg < 4; ++leg) {
        float stands = 0, comes = 0;
        for (const Stand& stand : walk->feet[leg]) {
            stands += stand.to - stand.from;
            if (stand.from > 0) comes = stand.from;
        }
        CHECK(stands / walk->length > 0.60f && stands / walk->length < 0.75f);
        down.push_back({comes, people.moves.names[s.legs[leg].foot]});
    }
    std::ranges::sort(down);
    size_t first = 0;
    while (first < 3 && down[first].second != "foot_fore_right") ++first;
    for (const char* name : {"foot_fore_right", "foot_hind_left", "foot_fore_left", "foot_hind_right"}) CHECK(down[first++ % 4].second == name);
}

// Follows everybody for a round and a bit: how far a joint is ever from where it was heading, how far the resting part of a sole slides in a step, and how
// far the feet are from the ground that the yard really has.
struct Walked {
    float jump = 0, slide = 0, off_ground = 0;
};
static float yard_ground(vec3 at) { return at.x > 1.5f ? 0.112f : 0.0f; }
static Walked follow(const Yard& y, const char* name)
{
    Walked w;
    const auto found = std::ranges::find(y.people().persons, name, &Person::name);
    if (found == y.people().persons.end()) { CHECK(!"nobody of that name"); return w; }
    const Person& p = *found;
    const Skeleton& s = y.people().skeletons[p.skeleton];
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    std::vector<vec3> one_ago, two_ago;
    std::vector<vec3> toes_ago(s.legs.size());
    std::vector<float> slid(s.legs.size());
    for (int k = 0; k < static_cast<int>(60 * (p.length + 1)); ++k) {
        const double t = k / 60.0, now = std::fmod(t + p.begins, p.length);
        animation_worlds(y.model.animation, t, poses, worlds);
        std::vector<vec3> here;
        for (uint32_t j = 0; j < s.count; ++j) here.push_back(worlds[p.first_node + j][3]);
        for (size_t j = 0; j < here.size() && !two_ago.empty(); ++j) w.jump = std::max(w.jump, glm::distance(here[j], 2.0f * one_ago[j] - two_ago[j]));
        two_ago = one_ago, one_ago = here;
        for (size_t leg = 0; leg < s.legs.size(); ++leg) {
            // A cat stands on its toes: their joint is the same height above the ground all the time.
            const vec3 toes = here[s.legs[leg].toes];
            const auto& prints = p.prints[leg];
            const bool stands = std::ranges::any_of(prints, [&](const Print& q) { return now > q.from + 0.03 && now < q.to - 0.03; });
            slid[leg] = stands && k ? slid[leg] + glm::distance(toes, toes_ago[leg]) : 0.0f;
            if (std::fmod(t, 1.5) < 1 / 60.0) slid[leg] = 0;
            w.slide = std::max(w.slide, slid[leg]);
            const float made = s.places[s.legs[leg].toes].y;
            if (stands) w.off_ground = std::max(w.off_ground, std::abs(toes.y - made - yard_ground(toes)));
            toes_ago[leg] = toes;
        }
    }
    return w;
}

static void test_rounds()
{
    Yard y = yard_with(kCats);
    CHECK(y.ok && y.people().persons.size() == 3);
    if (!y.ok) return;
    CHECK(std::abs(y.people().persons[2].length - 12.5) < 1e-6);
    for (const char* name : {"sits", "walks", "climbs"}) {
        const Walked w = follow(y, name);
        std::printf("%s: jumps %.0f mm, slides %.1f mm, %.1f mm off the ground\n", name, 1000.0 * w.jump, 1000.0 * w.slide, 1000.0 * w.off_ground);
        CHECK(w.jump < 0.055f);
        CHECK(w.slide < 0.030f);        // most of it while "walks" turns on its paws
        CHECK(w.off_ground < 0.012f);
    }
    // Only the time counts, not what was asked before; and a round is a round.
    std::vector<NodePose> a, b;
    std::vector<glm::mat4> first, again;
    animation_worlds(y.model.animation, 7.3, a, first);
    animation_worlds(y.model.animation, 1234.5, b, again);
    animation_worlds(y.model.animation, 7.3, b, again);
    CHECK(first == again);
    for (const Person& p : y.people().persons) {
        animation_worlds(y.model.animation, 7.3 + 4 * p.length, b, again);
        float off = 0;
        for (uint32_t j = 0; j < 30; ++j) off = std::max(off, glm::distance(first[p.first_node + j][3], again[p.first_node + j][3]));
        CHECK(off < 2e-3f);
    }
    for (const double odd : {-3.0, 1e12, static_cast<double>(NAN), static_cast<double>(INFINITY)}) {
        animation_worlds(y.model.animation, odd, b, again);
        CHECK(std::ranges::all_of(again, [](const glm::mat4& m) { return std::isfinite(m[3].x + m[0].x + m[1].y); }));
    }
    // Where they are at a known moment: "walks" sits at its place until it has looked round.
    animation_worlds(y.model.animation, 5, b, again);
    const vec3 there = again[y.people().persons[1].first_node][3];
    CHECK(std::abs(there.x - 1.0f) < 1e-3f && std::abs(there.z - 0.5f) < 1e-3f);

    // ---- Deliberate mistakes, each of which must be seen.
    Yard no_prints = yard_with(kCats, kBreakNoPrints), kerbs = yard_with(kCats, kBreakKerbs), open = yard_with(kCats, kBreakOpenRounds), alike = yard_with(kCats, kBreakOneForAll);
    CHECK(follow(no_prints, "climbs").slide > 0.03f);
    CHECK(follow(kerbs, "climbs").off_ground > 0.10f);
    CHECK(!open.ok || open.people().persons.size() < 3 || follow(open, "walks").jump > 0.055f);
    CHECK(glm::distance(alike.model.vertices[alike.model.primitives[alike.model.skinned[0].primitive].first_vertex].position, y.model.vertices[y.model.primitives[y.model.skinned[0].primitive].first_vertex].position) < 1e-6f);
    MovingScene right = moving_scene(y.model, std::vector<GpuInstance>(y.model.moving_instances), {}), wrong = moving_scene(alike.model, std::vector<GpuInstance>(alike.model.moving_instances), {});
    CHECK(right.skins[0].nodes != right.skins[1].nodes && wrong.skins[0].nodes == wrong.skins[1].nodes);
}

// Who comes, by dry weather and by rain; and a cast that is older than the text: whoever it does not know stays away, and nobody else.
static void test_weather_and_old_casts()
{
    const std::string text = std::string(kCats) + "person sunny cat\n comes dry\n from -1 0 0 0\n stands sit_wash\nperson soaked cat\n comes rain\n from -1 0 0 0\n stands sit_wash\n";
    const auto names = [](const Yard& y) { std::string all; for (const Person& p : y.people().persons) all += p.name + " "; return all; };
    CHECK(names(yard_with(text)) == "sits walks climbs sunny " && names(yard_with(text, 0, true)) == "sits walks climbs soaked ");
    CHECK(names(yard_with(text, kBreakAllWeathers)) == "sits walks climbs sunny soaked ");
    // A body, a movement, and a thing that came later. The thing alone is no reason to stay at home.
    const std::string later = std::string(kCats) + "person new dog\n stands sit_still\nperson dances cat\n stands tango\nperson talks cat\n talks tango\n stands sit_wash\nperson bag cat\n from -1 0 0 0\n carries basket mouth sit_still\n stands sit_wash\n";
    CHECK(names(yard_with(later)) == "sits walks climbs bag ");
}

static void test_joining()
{
    const size_t nodes = g_yard.nodes.size(), materials = g_yard.materials.size();
    Yard y = yard_with(std::string(kCats) + "person ginger cat\n tint 2 1 0.5\n from -1 0 0 0\n stands sit_wash\nperson nobody dog\n stands sit_still\nperson lost cat\n stands flies\n");
    CHECK(y.ok && y.people().persons.size() == 4);          // the dog and the one that cannot fly stay away
    if (!y.ok) return;
    ModelData& m = y.model;
    CHECK(m.nodes.size() == nodes + 4 && m.skins.size() == 4 && m.skinned.size() == 8 && m.moving_instances == 8 && m.travelling_instances == 8);
    CHECK(m.instances.size() == g_yard.instances.size() + 8 && m.materials.size() == materials + 8);
    // What stood there stands there still, first.
    for (size_t i = 0; i < nodes; ++i) CHECK(m.nodes[i].name == g_yard.nodes[i].name && m.nodes[i].mesh == g_yard.nodes[i].mesh && m.nodes[i].world == g_yard.nodes[i].world);
    // One picture for all of them, and one coat of another colour.
    CHECK(m.textures.size() == g_yard.textures.size() + 2);
    int tinted = 0;
    for (const MaterialData& material : m.materials) tinted += material.name == "cat fur" && material.base_color.x > 1.9f;
    CHECK(tinted == 1);
    // The GPU may be given all of it.
    PackedVertices packed;
    CHECK(vertices_pack(m, packed));
    MovingScene scene = moving_scene(m, std::vector<GpuInstance>(m.moving_instances), {});
    const std::string problem = skin_problem(m, packed, skin_pack(m), skin_jobs(m, packed), static_cast<uint32_t>(scene.joints.size()), 65535);
    if (!problem.empty()) std::printf("%s\n", problem.c_str());
    CHECK(problem.empty() && scene.objects.size() == 4 && scene.skins.size() == 4);
    // Nobody comes: nothing changes.
    ModelData same = g_yard;
    PeopleLines lines;
    uint32_t line = 0;
    CHECK(parse_people("person nobody dog\n stands sit_still\n", lines, line));
    people_join(same, with_cast(lines));
    CHECK(same.nodes.size() == nodes && same.moving_instances == 0 && !same.animation.people && same.animation.nodes.empty());
}

// ---- Damaged files ------------------------------------------------------------------

// Numbers that no recording and no street has. Each of these crashed, or kept the loader busy for half a minute, or wanted 38 GB.
static void test_damage()
{
    const auto start = std::chrono::steady_clock::now();
    const auto refused = [](const std::function<void(Made&)>& damage) {
        Made m = stick_figure();
        damage(m);
        const std::string problem = skeletons_find(m.people);
        std::printf("%s\n", problem.empty() ? "FAIL accepted" : problem.c_str());
        return !problem.empty();
    };
    using Keys = std::vector<glm::vec4>;
    CHECK(refused([](Made& m) { AnimationClip c{.name = "for ever"}; m.channel(c, 0, KeyTarget::Translation, {0, 1e7f}, Keys(2)); m.people.moves.clips.push_back(c); }));
    CHECK(refused([](Made& m) { AnimationClip c{.name = "far"}; m.channel(c, 0, KeyTarget::Translation, {0, 1}, Keys{{}, {0, 0, -5e8f, 0}}); m.people.moves.clips.push_back(c); }));
    CHECK(refused([](Made& m) { AnimationClip c{.name = "far foot"}; m.channel(c, 3, KeyTarget::Translation, {0, 1}, Keys{{}, {0, 5e8f, 0, 0}}); m.people.moves.clips.push_back(c); }));
    // Ten minutes and a kilometre are allowed.
    Made longest = stick_figure();
    AnimationClip c{.name = "slow"};
    longest.channel(c, 0, KeyTarget::Translation, {0, 600}, Keys{{}, {0, 0, -999, 0}});
    longest.people.moves.clips = {c};
    CHECK(skeletons_find(longest.people).empty() && longest.people.skeletons[0].movements.size() == 1);

    // Ways that nobody can walk: a round of three nanometres, one to and fro between the ends of the world, a gait of a kilometre in each step.
    const auto plan = [](const People& people, const PersonLine& line) {
        Person nobody;
        const std::string problem = person_plan(people, line, 0, nobody);
        std::printf("%s\n", problem.empty() ? "FAIL planned" : problem.c_str());
        return problem;
    };
    People cats;
    cats.moves = g_cast[0].animation;
    CHECK(skeletons_find(cats).empty());
    CHECK(!plan(cats, {.name = "still", .body = "cat", .round = {{0, 0, 0}, {1e-9f, 0, 0}, {0, 0, 1e-9f}}}).empty());
    PersonLine far_away{.name = "far", .body = "cat"};
    for (int i = 0; i < 250; ++i) far_away.round.push_back({i % 2 ? 1e4f : -1e4f, 0, i % 4 < 2 ? 1e4f : -1e4f});
    CHECK(!plan(cats, far_away).empty());
    Made giant = stick_figure();
    AnimationClip stride{.name = "walk_neutral"};
    giant.channel(stride, 0, KeyTarget::Translation, {0, 0.1f}, Keys{{}, {0, 0, -900, 0}});
    giant.people.moves.clips = {stride};
    CHECK(skeletons_find(giant.people).empty());
    CHECK(!plan(giant.people, {.name = "giant", .body = "stick", .round = {{0, 0, 0}, {9000, 0, 0}, {9000, 0, 4500}}}).empty());
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("damaged casts and ways: %.2f s for all of them\n", seconds);
    CHECK(seconds < 5);
}

// A body whose skin names a joint that is not its own: of somebody else, or a bone that hangs on nothing.
static void test_foreign_joint()
{
    PeopleLines lines;
    uint32_t line = 0;
    CHECK(parse_people(kCats, lines, line));
    ModelData cast = g_cast[0];
    const auto lonely = static_cast<uint32_t>(cast.animation.nodes.size());
    cast.animation.nodes.push_back({});
    cast.animation.names.emplace_back("lonely bone");
    for (const bool foreign : {false, true}) {
        ModelData damaged = cast;
        if (foreign) damaged.skins[0].joints.back() = lonely;
        PeopleRead read{.lines = lines, .casts = {damaged}};
        people_know(read);
        CHECK(!read.damaged);
        ModelData yard = g_yard;
        people_join(yard, read);
        CHECK((yard.animation.people ? yard.animation.people->persons.size() : 0) == (foreign ? 0 : 3));
    }
}

// How long everybody's poses take: they are found anew in every frame.
static void test_speed()
{
    std::string text;
    for (int i = 0; i < 50; ++i) text += "person c" + std::to_string(i) + " cat\n takes 12.5\n begins " + std::to_string(i) + "\n round 0.6 0 2  2.6 0 2  3.2 0 2.6  2.6 0 3.2  0.6 0 3.2  0 0 2.6\n";
    const Yard y = yard_with(text);
    if (!y.ok) return;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 200; ++i) animation_worlds(y.model.animation, i / 60.0, poses, worlds);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 200;
    std::printf("50 cats: %.3f ms a frame on the processor\n", ms);
}

int main()
{
    test_text();
    test_footings();
    bool noticed = false;
    test_arms(0, noticed);
    CHECK(!noticed);
    test_arms(kBreakArmNotBorrowed, noticed);
    CHECK(noticed);
    for (const uint32_t mistake : {0u, kBreakStillFaces, kBreakOneClock}) {
        test_faces(mistake, noticed);
        CHECK(noticed == (mistake != 0));
    }
    test_stool();
    test_talking();
    const std::string models = std::string(VKPLAY_SOURCE_ASSETS) + "/models/";
    g_cast.resize(1);
    if (!model_load(models + "cat/cat.gltf", g_cast[0], {}, kEveryAnimation) || !model_load(models + "yard/yard.gltf", g_yard)) return 1;
    test_movements();
    test_rounds();
    test_joining();
    test_weather_and_old_casts();
    test_damage();
    test_foreign_joint();
    test_speed();
    std::printf("%d failures\n", g_failures);
    return g_failures ? 1 : 0;
}
