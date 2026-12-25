// A person of flesh and blood walks home through the lane, in night_alley_person.gltf:
// body, face and walk are made by others (person.h; scripts/fetch-person.cmake), the raincoat,
// the boots and the umbrella are ours.
//
// The walk is one stride recorded from somebody who went straight ahead. The street
// bends, so the recording is bent along with it; every step is put down a little
// differently; the right arm holds the umbrella; the eyes look where people look. Then
// the coat falls over all that for thirty seconds (cloth.h), and joints are found that
// move it the same way (cloth_joints.h).
#include "oilskin.h"
#include "walker.h"

#include "../cloth_joints.h"
#include "../paint.h"
#include "../person.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

namespace alley {

using glm::mat3, glm::mat4, glm::quat, glm::vec2, glm::vec3;

namespace {

constexpr float kSeconds = 30;         // as long as the flight in flight.txt
constexpr int kRate = 30;              // keys a second, as recorded
constexpr int kKeys = static_cast<int>(kSeconds) * kRate;
constexpr int kRunUp = 60, kDress = 36;                       // poses before the start: the coat swings in, and before that it is put on
constexpr float kLidCloses = 42;       // degrees; the skin of the lid follows its joint only in part
const vec3 kUp(0, 1, 0), kRight(1, 0, 0), kAhead(0, 0, -1);

quat about(vec3 axis, float degrees) { return glm::angleAxis(glm::radians(degrees), axis); }
// Slow noise around 0, up to 1 either way: nobody walks twice alike.
float drift(float time, float period, uint32_t seed) { return 1.6f * noise3(vec3(time / period, 0.37f, 0.81f), seed); }
float chance(int number, uint32_t seed) { return Rng(static_cast<uint64_t>(number + 1000) * 7919 + seed).unit(); }

enum Side { Left, Right };
constexpr const char* kSides[] = {"L", "R"};

struct Walker : Poser {
    const Recording& walk;
    uint32_t mistake;                  // deliberate ones: PersonOptions
    int stride;                        // poses to a stride
    float metres;                      // that it covers

    Walker(const Person& p, const Recording& w, uint32_t wrong) : Poser(p), walk(w), mistake(wrong), stride(static_cast<int>(w.poses.size()) - 1), metres(glm::dot(vec3(w.poses.back()[0][3]) - vec3(w.poses[0][0][3]), kAhead)) {}
    size_t joint(const std::string& name) const { return static_cast<size_t>(person.joint("Bip01 " + name)); }
    size_t joint(Side side, const std::string& name) const { return joint(std::string(kSides[side]) + " " + name); }
};

// ---- Along the way -------------------------------------------------------------------------
// The street as the recording knows it is straight; ours bends. A point of the recording, so many metres ahead, goes to
// the same number of metres along our way, turned as the way turns there. What stands still in the recording stands still here.
struct Bent {
    vec3 at;
    quat turn;
    vec3 operator()(vec3 p, float metres_ahead) const { return at + turn * vec3(p.x, p.y, p.z + metres_ahead); }
};
Bent bent_at(float metres) { return {way_place(metres), about(kUp, way_heading(metres))}; }

// A rubber boot (walker.h) on the foot, in the pose the person was made in.
BentPart boot_on(const Walker& w, Side side)
{
    const size_t calf = w.joint(side, "Calf"), foot = w.joint(side, "Foot"), toes = w.joint(side, "Toe0");
    const vec3 ankle = w.person.joints[foot].bind[3], to_toes = vec3(w.person.joints[toes].bind[3]) - ankle, ahead = glm::normalize(vec3(to_toes.x, 0, to_toes.z));
    const mat4 place = at(ankle.x, 0.085f, ankle.z) * turn_y(glm::degrees(std::atan2(-ahead.x, -ahead.z))) * glm::scale(mat4(1), vec3(1.03f, 1, 1.03f));
    BentPart one{"boots", moved(grown([](vec3 p) { return boot(p, 0.285f); }, {-0.085f, -0.11f, -0.235f}, {0.085f, 0.31f, 0.095f}, 0.0165f), place), {}};
    set_normals(one.mesh);
    for (const Vertex& v : one.mesh.vertices) {
        const float low = ramp(0.185f, 0.095f, v.position.y), front = low * ramp(0.108f, 0.150f, glm::dot(v.position - ankle, ahead));
        one.holds.push_back({{static_cast<int>(calf), static_cast<int>(foot), static_cast<int>(toes), 0}, {1 - low, low - front, front, 0}});
    }
    return one;
}
// When a foot is on the ground, in poses of the stride: ankle or toes hardly move.
struct Contact {
    int lifted, down;                  // it is in the air from the first to the second (which may lie in the next stride)
};
Contact contact(const Walker& w, Side side)
{
    const size_t ankle = w.joint(side, "Foot"), toes = w.joint(side, "Toe0");
    std::vector<bool> still;
    for (int k = 0; k < w.stride; ++k) {
        const JointPlaces &a = w.walk.poses[static_cast<size_t>(k)], &b = w.walk.poses[static_cast<size_t>(k) + 1];
        const float speed = std::min(glm::distance(vec3(a[ankle][3]), vec3(b[ankle][3])), glm::distance(vec3(a[toes][3]), vec3(b[toes][3]))) * w.walk.rate;
        still.push_back(speed < 0.20f);
    }
    int best = 0, longest = 0;
    for (int from = 0; from < w.stride; ++from) {
        int length = 0;
        while (length < w.stride && !still[static_cast<size_t>((from + length) % w.stride)]) ++length;
        if (length > longest) longest = length, best = from;
    }
    return {best, best + longest};
}

// ---- One pose ----------------------------------------------------------------------------------
struct Umbrella {
    vec3 grip;
    quat turn;
};
struct Moment {
    JointPlaces joints;
    Umbrella umbrella;
    float short_by = 0;                // metres that a leg is too short for its step
};

// book-begin: step-by-step
// How far a foot of this stride is put down from where the recording has it: x to the side, z back. Every step has its own.
vec3 misstep(int stride, Side side) { return {0.012f * (2 * chance(2 * stride + side, 11) - 1), 0, 0.018f * (2 * chance(2 * stride + side, 12) - 1)}; }
// book-end: step-by-step

// A foot in the lane, before anybody looks at its sole.
struct Step {
    mat4 foot, toes;
    vec3 knee;                         // which way it points
};
Step step_at(const Walker& w, int frame, Side side, const Contact& c)
{
    const int number = static_cast<int>(std::floor(static_cast<float>(frame) / static_cast<float>(w.stride))), k = frame - number * w.stride;
    const JointPlaces& at = w.walk.poses[static_cast<size_t>(k)];
    const size_t hip = w.joint(side, "Thigh"), knee = w.joint(side, "Calf"), ankle = w.joint(side, "Foot"), toe = w.joint(side, "Toe0");
    // Which step this is: the one it stands in, or on the way from one to the next.
    const int since = ((k - c.lifted) % w.stride + w.stride) % w.stride, step = number + (k < c.lifted ? -1 : 0);
    const vec3 off = glm::mix(misstep(step, side), misstep(step + 1, side), ramp(0, 1, static_cast<float>(since) / static_cast<float>(c.down - c.lifted)));
    const float there = -at[ankle][3].z;
    const Bent bend = bent_at(static_cast<float>(number) * w.metres + (w.mistake == 325 ? -at[w.joint("Pelvis")][3].z : there));
    const mat4 move = glm::translate(mat4(1), bend(vec3(0), there) + bend.turn * off) * glm::mat4_cast(bend.turn);   // where the recording's origin comes to lie
    return {move * at[ankle], move * at[toe], bend.turn * (vec3(at[knee][3]) - 0.5f * (vec3(at[ankle][3]) + vec3(at[hip][3])))};
}

// book-begin: soles
// He was recorded in other shoes. So that rubber boots neither slide nor sink, whatever part of the sole is lowest is held
// where it is, from one pose to the next, and exactly on the ground. In the air the foot goes back to its own way.
struct Soles {
    std::array<Contact, 2> contacts;
    std::array<std::vector<vec3>, 2> shifts;   // from pose -kRunUp on

    vec3 shift(Side side, int frame) const { return shifts[side][static_cast<size_t>(frame + kRunUp)]; }
    explicit Soles(const Walker& w) : contacts{contact(w, Left), contact(w, Right)}
    {
        for (const Side side : {Left, Right}) {
            const BentPart boot = boot_on(w, side);
            std::vector<std::pair<vec3, Hold>> sole;
            for (size_t v = 0; v < boot.holds.size(); ++v) if (boot.mesh.vertices[v].position.y < 0.02f) sole.push_back({boot.mesh.vertices[v].position, boot.holds[v]});
            JointPlaces places(w.person.joints.size(), mat4(1));
            const auto corners = [&](int frame) {
                const Step s = step_at(w, frame, side, contacts[side]);
                places[w.joint(side, "Foot")] = s.foot, places[w.joint(side, "Toe0")] = s.toes;
                std::vector<vec3> all;
                for (const auto& [at, hold] : sole) all.push_back(bent(w.person, places, hold, at));
                return all;
            };
            vec3 held(0);
            std::vector<vec3> before;
            for (int f = -kRunUp; f <= kKeys; ++f) {
                const std::vector<vec3> now = corners(f);
                const size_t lowest = static_cast<size_t>(std::min_element(now.begin(), now.end(), [](vec3 a, vec3 b) { return a.y < b.y; }) - now.begin());
                const int k = ((f - contacts[side].down) % w.stride + w.stride) % w.stride, down = w.stride - (contacts[side].down - contacts[side].lifted);
                // 1 while it stands, 0 in the middle of its flight.
                const float stands = k <= down ? 1 : std::max(1 - static_cast<float>(k - down) / 2.6f, 1 - static_cast<float>(w.stride - k) / 2.4f);
                if (!before.empty() && k >= 1 && k <= down) held -= vec3(now[lowest].x - before[lowest].x, 0, now[lowest].z - before[lowest].z);
                else if (k > down) held *= 0.75f;
                shifts[side].push_back(w.mistake == 326 ? vec3(0) : held + kUp * (-now[lowest].y * ramp(0, 1, stands)));
                before = now;
            }
        }
    }
};
// book-end: soles

float look_aside(float time) { return 30 * ramp(5.6f, 6.5f, time) * (1 - ramp(8.6f, 9.6f, time)); }   // passing the bar

// How far the lids are closed: every few seconds, down in a tenth of a second and up in two.
float blink(float time)
{
    const int slot = static_cast<int>(std::floor(time / 3.1f));
    const float t = time - 3.1f * (static_cast<float>(slot) + 0.75f * chance(slot, 21));
    return t < 0 ? 0 : ramp(0, 0.09f, t) * (1 - ramp(0.12f, 0.33f, t));
}

Moment moment_at(const Walker& w, int frame, const Soles& soles, float hips_down)
{
    const float time = static_cast<float>(frame) / kRate;
    const int number = static_cast<int>(std::floor(static_cast<float>(frame) / static_cast<float>(w.stride))), k = frame - number * w.stride;
    Moment m;
    JointPlaces& at = m.joints;
    at = w.walk.poses[static_cast<size_t>(k)];
    const float covered = static_cast<float>(number) * w.metres;           // before this stride
    const size_t hips = w.joint("Pelvis"), spine = w.joint("Spine"), chest = w.joint("Spine2"), neck = w.joint("Neck"), head = w.joint("Head");

    // book-begin: bend-the-street
    const float ahead = -at[hips][3].z;
    std::array<Step, 2> steps;
    for (const Side side : {Left, Right}) {
        steps[side] = step_at(w, frame, side, soles.contacts[side]);
        for (mat4* place : {&steps[side].foot, &steps[side].toes}) (*place)[3] += glm::vec4(soles.shift(side, frame), 0);
    }
    const Bent bend = bent_at(covered + ahead);
    const mat4 move = glm::translate(mat4(1), bend(vec3(0.008f * drift(time, 1.9f, 31), -hips_down, 0), ahead)) * glm::mat4_cast(bend.turn);
    for (mat4& place : at) place = move * place;
    // book-end: bend-the-street
    const vec3 across = bend.turn * kRight, front = bend.turn * kAhead;
    w.turn(at, spine, about(kUp, 2.2f * drift(time, 2.3f, 32)) * about(front, 1.0f * drift(time, 1.7f, 33)) * about(across, -1.5f + 1.0f * drift(time, 2.9f, 34)));
    for (const Side side : {Left, Right}) {
        w.reach(at, w.joint(side, "Thigh"), w.joint(side, "Calf"), w.joint(side, "Foot"), steps[side].foot[3], steps[side].knee);
        m.short_by = std::max(m.short_by, glm::distance(vec3(at[w.joint(side, "Foot")][3]), vec3(steps[side].foot[3])));
        at[w.joint(side, "Foot")] = steps[side].foot, at[w.joint(side, "Toe0")] = steps[side].toes;
    }

    // The umbrella, nearly upright whatever the arm does, and the hand around it.
    const float swing = static_cast<float>(frame) / static_cast<float>(w.stride) * 2 * kPi;
    const vec3 stick = glm::normalize(vec3(-0.055f, 0.745f, 0.125f));
    m.umbrella.turn = bend.turn * about(kRight, 1.0f * std::sin(2 * swing + 0.5f) + 1.4f * drift(time, 1.6f, 35)) * about(kAhead, 1.2f * std::sin(swing + 0.8f) + 1.0f * drift(time, 2.1f, 36)) * quat(kUp, stick);
    const vec3 along = m.umbrella.turn * kUp, chest_at = at[chest][3], hips_at = at[hips][3];
    const vec3 wrist = vec3(hips_at.x, 0, hips_at.z) + bend.turn * vec3(0.205f, 0, -0.225f) + kUp * (1.255f + 0.5f * (chest_at.y - 1.32f));
    w.reach(at, w.joint(Right, "UpperArm"), w.joint(Right, "Forearm"), w.joint(Right, "Hand"), wrist, bend.turn * vec3(0.55f, -0.7f, 0.45f));
    {
        const size_t hand = w.joint(Right, "Hand");
        const vec3 fingers = bend.turn * vec3(-0.35f, 0.05f, -0.93f), x = glm::normalize(fingers - along * glm::dot(fingers, along));
        const mat3 wanted(x, glm::cross(along, x), along);                 // the bone of the hand: along the fingers, out of the palm, towards the thumb
        w.turn(at, hand, glm::quat_cast(wanted * glm::transpose(mat3(at[hand]))));
        for (int finger = 0; finger < 5; ++finger) {
            constexpr float kBend[5][3] = {{18, 25, 35}, {62, 70, 45}, {64, 72, 45}, {66, 72, 45}, {68, 70, 45}};
            for (int part = 0; part < 3; ++part) {
                const size_t j = w.joint(Right, "Finger" + std::to_string(finger) + (part ? std::to_string(part) : ""));
                w.turn(at, j, about(vec3(at[j][2]), kBend[finger][part]));
            }
        }
        m.umbrella.grip = vec3(at[hand][3]) + 0.088f * vec3(at[hand][0]) + 0.029f * vec3(at[hand][1]);
    }

    // The head looks about a little, and at who sits in the bar; the eyes are there first.
    const float look = look_aside(time);
    w.turn(at, neck, about(kUp, 0.4f * look + 1.5f * drift(time, 2.7f, 37)));
    w.turn(at, head, about(kUp, 0.6f * look + 2.5f * drift(time, 2.2f, 38)) * about(across, 2.0f * drift(time, 2.6f, 39) - 2.0f));
    // book-begin: eyes
    // The gaze rests, then jumps to the next thing: ahead on the ground, sometimes to a side. It does not nod with the head.
    const int glance = static_cast<int>(std::floor(time / 1.3f));
    const auto target = [&](int n) { return vec2(9 * (2 * chance(n, 22) - 1) * chance(n, 23), -5 - 7 * chance(n, 24)); };
    const vec2 gaze = glm::mix(target(glance), target(glance + 1), ramp(1.22f, 1.27f, time - 1.3f * static_cast<float>(glance)));
    const quat eyes_to = bend.turn * about(kUp, look_aside(time + 0.18f) * 1.15f + gaze.x) * about(kRight, gaze.y);
    const mat3 skull = mat3(at[head]) * glm::transpose(mat3(w.person.joints[head].bind));   // how the head is turned out of the pose it was made in
    const quat straight = glm::quat_cast(skull);
    for (const Side side : {Left, Right}) {
        const std::string s = kSides[side];
        const size_t eye = w.joint(s + "Eye");
        quat turn = eyes_to * glm::inverse(straight);
        if (turn.w < 0) turn = -turn;
        const float angle = glm::degrees(glm::angle(turn));
        if (angle > 0.01f) w.turn(at, eye, glm::angleAxis(glm::radians(std::min(angle, 28.0f)), glm::axis(turn)));
        // The upper lid follows the eye down, and closes.
        const float closed = blink(time), down = std::clamp(-gaze.y - 5, 0.0f, 10.0f);
        const vec3 middle = at[eye][3], hinge = skull * kRight;
        w.turn(at, w.joint(s + "EyeBlinkTop"), about(hinge, -(0.5f * down + kLidCloses * closed)), middle);
        w.turn(at, w.joint(s + "EyeBlinkBottom"), about(hinge, 4 * closed), middle);
    }
    // book-end: eyes
    return m;
}

// ---- What the coat lies on ---------------------------------------------------------------------------
// A body of rods, each firmly on a joint, a little thicker than the person: there are clothes under the coat.
struct OnJoint {
    size_t joint;
    Rod rod;                           // in the pose the person was made in
};
struct Mannequin {
    std::vector<OnJoint> parts;
    std::array<std::array<size_t, 3>, 2> legs;
    uint32_t head = 0;                 // number of the rod that carries the hood,
    std::array<uint32_t, 2> hands{};   // and of those that start at the wrists

    explicit Mannequin(const Walker& w)
    {
        const auto add = [&](size_t joint, vec3 a, vec3 b, float ra, float rb) { parts.push_back({joint, {a, b, ra, rb}}); };
        const auto place = [&](size_t joint) { return vec3(w.person.joints[joint].bind[3]); };
        add(w.joint("Pelvis"), {-0.055f, 0.93f, -0.015f}, {0.055f, 0.93f, -0.015f}, 0.150f, 0.150f);
        add(w.joint("Spine"), {-0.05f, 1.07f, -0.018f}, {0.05f, 1.07f, -0.018f}, 0.146f, 0.146f);
        add(w.joint("Spine1"), {-0.05f, 1.20f, -0.020f}, {0.05f, 1.20f, -0.020f}, 0.142f, 0.142f);
        add(w.joint("Spine2"), {-0.085f, 1.31f, 0.004f}, {0.085f, 1.31f, 0.004f}, 0.142f, 0.142f);
        add(w.joint("Spine2"), {-0.09f, 1.40f, 0.015f}, {0.09f, 1.40f, 0.015f}, 0.118f, 0.118f);
        add(w.joint("Neck"), {0, 1.47f, 0}, {0, 1.57f, -0.005f}, 0.078f, 0.075f);
        head = static_cast<uint32_t>(parts.size());
        add(w.joint("Head"), {0, 1.705f, 0}, {0, 1.705f, -0.035f}, 0.104f, 0.100f);
        add(w.joint("Head"), {0, 1.62f, -0.03f}, {0, 1.60f, -0.06f}, 0.085f, 0.072f);
        for (const Side side : {Left, Right}) {
            const float s = side == Right ? 1.0f : -1.0f;
            const vec3 elbow = place(w.joint(side, "Forearm")), wrist = place(w.joint(side, "Hand")), knuckle = place(w.joint(side, "Finger2")), hip = place(w.joint(side, "Thigh")), knee = place(w.joint(side, "Calf")), ankle = place(w.joint(side, "Foot")), toe = place(w.joint(side, "Toe0"));
            add(w.joint(side, "Clavicle"), {s * 0.05f, 1.455f, 0.012f}, {s * 0.195f, 1.408f, 0.022f}, 0.082f, 0.080f);
            add(w.joint(side, "Clavicle"), {s * 0.05f, 1.44f, -0.02f}, {s * 0.16f, 1.38f, -0.02f}, 0.080f, 0.076f);
            add(w.joint(side, "UpperArm"), {s * 0.21f, 1.40f, 0.022f}, elbow, 0.074f, 0.056f);
            add(w.joint(side, "Forearm"), elbow, wrist, 0.056f, 0.042f);
            hands[side] = static_cast<uint32_t>(parts.size());
            add(w.joint(side, "Hand"), wrist, knuckle, 0.040f, 0.044f);
            add(w.joint(side, "Thigh"), hip + vec3(s * 0.012f, -0.02f, 0), knee, 0.114f, 0.100f);
            add(w.joint(side, "Calf"), knee, ankle + vec3(0, 0.03f, 0), 0.100f, 0.084f);
            add(w.joint(side, "Foot"), ankle, toe, 0.064f, 0.050f);
            legs[side] = {w.joint(side, "Thigh"), w.joint(side, "Calf"), w.joint(side, "Foot")};
        }
    }
    std::vector<Rod> at(const Walker& w, const JointPlaces& places) const
    {
        std::vector<Rod> rods;
        for (const OnJoint& p : parts) {
            const mat4 move = places[p.joint] * glm::inverse(w.person.joints[p.joint].bind);
            rods.push_back({vec3(move * glm::vec4(p.rod.a, 1)), vec3(move * glm::vec4(p.rod.b, 1)), p.rod.radius_a, p.rod.radius_b});
        }
        // Stiff cloth does not get in between the legs: rods from one to the other.
        const auto between = [&](size_t upper, size_t lower, float t, float radius) {
            const auto on = [&](Side s) { return glm::mix(vec3(places[legs[s][upper]][3]), vec3(places[legs[s][lower]][3]), t); };
            rods.push_back({on(Left), on(Right), radius, radius});
        };
        for (const float t : {0.35f, 0.7f, 1.0f}) between(0, 1, t, 0.10f - 0.03f * t);
        for (const float t : {0.3f, 0.6f}) between(1, 2, t, 0.065f);
        return rods;
    }
};

// Between two poses, each joint turning the short way about the one above it.
JointPlaces between(const Walker& w, const JointPlaces& a, const JointPlaces& b, float t)
{
    JointPlaces out(a.size());
    for (size_t j = 0; j < a.size(); ++j) {
        const int above = w.person.joints[j].above;
        const auto seen = [&](const JointPlaces& p) { return above < 0 ? p[j] : glm::inverse(p[static_cast<size_t>(above)]) * p[j]; };
        const mat4 x = seen(a), y = seen(b);
        mat4 m = glm::mat4_cast(glm::slerp(glm::quat_cast(mat3(x)), glm::quat_cast(mat3(y)), t));
        m[3] = glm::mix(x[3], y[3], t);
        out[j] = above < 0 ? m : out[static_cast<size_t>(above)] * m;
    }
    return out;
}

// book-begin: wear-the-coat
// Where every point of `drawn` is at every key, seen from the hips, while the finer `coat` falls; and all of `coat` at key `rest_at`.
// Empty: it has slipped off.
Moments wear(const Walker& w, const Oilskin& coat, const Oilskin& drawn, const std::vector<Moment>& run_up, const std::vector<Moment>& way, size_t rest_at, std::vector<vec3>& rest, float falls)
{
    const Mannequin mannequin(w);
    const size_t hips = w.joint("Pelvis");
    // Put on in the pose it was cut for, standing where the walk begins.
    JointPlaces standing;
    const JointPlaces& start = run_up[0].joints;
    const vec3 there = start[hips][3], here = w.person.joints[hips].bind[3];
    const mat4 move = glm::translate(mat4(1), vec3(there.x, 0, there.z)) * glm::mat4_cast(about(kUp, way_heading(-w.metres * kRunUp / static_cast<float>(w.stride)))) * glm::translate(mat4(1), -vec3(here.x, 0, here.z));
    for (const PersonJoint& j : w.person.joints) standing.push_back(move * j.bind);
    ClothCut placed = coat.cut;
    for (vec3& p : placed.points) p = vec3(move * glm::vec4(p, 1));

    Cloth cloth(placed, {.weight = 0.42f, .stiffness = 1.6e-4f, .thick = 0.007f, .grip = 0.10f, .creased = 4.2f, .steps = 36, .mistake = w.mistake});
    const std::vector<Sewn> places = lie_on(drawn.cut, coat.cut);
    for (const uint32_t p : coat.crown) cloth.pin(p, mannequin.head);
    for (const Side side : {Left, Right}) for (const uint32_t p : coat.cuffs[side]) cloth.leash(p, mannequin.hands[side], 0.075f);
    std::vector<Rod> before = mannequin.at(w, standing);
    const auto go_on = [&](const JointPlaces& pose) {
        const std::vector<Rod> now = mannequin.at(w, pose);
        cloth.go_on(before, now, 1.0f / kRate);
        before = now;
    };
    for (int i = 1; i <= kDress; ++i) {
        const float t = ramp(0, 1, static_cast<float>(i) / kDress);
        cloth.loosen(t);
        go_on(between(w, standing, start, t));
    }
    for (int i = 0; i < 12; ++i) go_on(start);
    cloth.creases(18);                 // from now on what is bent to a radius of 5 cm or less remembers it
    for (const Moment& m : run_up) go_on(m.joints);
    Moments moments;
    vec3 before_face(0);               // where the middle of the hood's opening is, seen from the head
    float slips = 0;
    for (const Moment& m : way) {
        if (static_cast<float>(moments.size()) > falls * kRate) {
            moments.push_back(moments.back());
            continue;
        }
        go_on(m.joints);
        const mat4 seen = w.person.joints[hips].bind * glm::inverse(m.joints[hips]);
        // Is it still on? The middle of each cuff must be near the wrist.
        for (const Side side : {Left, Right}) {
            vec3 middle(0);
            for (const uint32_t p : coat.cuffs[side]) middle += cloth.points()[p] / static_cast<float>(coat.cuffs[side].size());
            if (const float away = glm::distance(middle, vec3(m.joints[w.joint(side, "Hand")][3])); away > 0.09f) {
                std::printf("after %.1f s the %s sleeve has slipped off: its cuff is %.0f cm from the wrist\n", static_cast<double>(moments.size()) / kRate, side == Left ? "left" : "right", 100 * away);
                return {};
            }
        }
        // And does the hood still look where the face does?
        vec3 opening(0);
        for (const uint32_t p : coat.opening) opening += cloth.points()[p] / static_cast<float>(coat.opening.size());
        opening = vec3(glm::inverse(m.joints[w.joint("Head")]) * glm::vec4(opening, 1));
        if (moments.empty()) before_face = opening;
        slips = std::max(slips, glm::distance(opening, before_face));
        if (slips > 0.05f) {
            std::printf("after %.1f s the hood has slipped: its opening has moved by %.0f cm before the face\n", static_cast<double>(moments.size()) / kRate, 100 * slips);
            return {};
        }
        std::vector<vec3> all;
        for (const vec3 p : cloth.points()) all.push_back(vec3(seen * glm::vec4(p, 1)));
        std::vector<vec3>& points = moments.emplace_back();
        for (const Sewn& s : places) points.push_back(where(s, all, all));
        if (moments.size() == rest_at + 1) rest = std::move(all);
        if (moments.size() % 150 == 1) std::printf("  the coat at %.0f s: longest edge %.2f times as cut\n", static_cast<double>(moments.size()) / kRate, cloth.longest_stretch()), std::fflush(stdout);
    }
    std::printf("  the hood moves by up to %.0f mm before the face\n", 1000 * slips);
    return moments;
}
// book-end: wear-the-coat

// What lies on the cloth has to stay on its side of it, a lining below and a flap above. How far it is on the other one at worst, in metres.
float comes_through(const CoatPiece& piece, const std::vector<Hold>& holds, const std::vector<vec3>& places, const JointFit& fit, const Moments& cloth, const Moments& normals)
{
    float most = 0;
    for (size_t i = 0; i < holds.size(); ++i) {
        Sewn on_it = piece.corners[i];
        const float side = on_it.above;
        if (std::abs(side) < 0.001f) continue;
        on_it.above = 0;
        for (size_t k = 0; k < cloth.size(); ++k) {
            const vec3 out = glm::normalize(where(on_it, normals[k], normals[k]));
            most = std::max(most, -std::copysign(1.0f, side) * glm::dot(held(holds[i], fit.joints[k], places[i]) - where(on_it, cloth[k], normals[k]), out));
        }
    }
    return most;
}

// ---- The person's own parts -------------------------------------------------------------------------------
bool ends_with(const std::string& text, const std::string& end) { return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0; }

// Only what the coat leaves to be seen.
enum class Seen { Face, Hands, Trousers };
PersonPart visible(const Walker& w, const PersonPart& part, Seen what)
{
    PersonPart out{part.material, {}, {}};
    std::vector<uint32_t> number(part.mesh.vertices.size(), ~0u);
    for (size_t i = 0; i < part.mesh.indices.size(); i += 3) {
        const uint32_t* t = &part.mesh.indices[i];
        const vec3 middle = (part.mesh.vertices[t[0]].position + part.mesh.vertices[t[1]].position + part.mesh.vertices[t[2]].position) / 3.0f;
        const std::string& on = w.person.joints[static_cast<size_t>(part.holds[t[0]].joints[0])].name;
        const bool hand = on.find("Hand") != std::string::npos || on.find("Finger") != std::string::npos;
        const bool seen = what == Seen::Face ? middle.z < 0.035f : what == Seen::Hands ? hand : !hand && middle.y > 0.31f && middle.y < 0.72f && std::abs(middle.x) < 0.3f;
        if (!seen) continue;
        for (int k = 0; k < 3; ++k) {
            if (number[t[k]] == ~0u) number[t[k]] = static_cast<uint32_t>(out.mesh.vertices.size()), out.mesh.vertices.push_back(part.mesh.vertices[t[k]]), out.holds.push_back(part.holds[t[k]]);
            out.mesh.indices.push_back(number[t[k]]);
        }
    }
    return out;
}

// The pictures of a part, as our materials want them. What shines more is smoother; eyes are wet.
bool person_pictures(const Walker& w, const PersonPart& part, const std::filesystem::path& from, const std::string& name, vec2 rough_smooth)
{
    const std::string& tag = part.material;
    const auto color_file = read_tga(from / (tag + "_color.tga")), relief_file = read_tga(from / (tag + "_normal.tga")), shine_file = read_tga(from / (tag + "_specular.tga"));
    if (!color_file || !relief_file || !shine_file) return false;
    const PersonPicture &color = *color_file, &relief = *relief_file, &shine = *shine_file;
    vec2 low(1e9f), high(-1e9f);       // where the eyeballs are in the picture
    for (size_t v = 0; v < part.mesh.vertices.size(); ++v) {
        const std::string& on = w.person.joints[static_cast<size_t>(part.holds[v].joints[0])].name;
        if (part.holds[v].weights[0] > 0.9f && (ends_with(on, "REye") || ends_with(on, "LEye"))) low = glm::min(low, part.mesh.vertices[v].uv), high = glm::max(high, part.mesh.vertices[v].uv);
    }
    std::vector<uint8_t> orm(shine.rgba.size(), 255);
    for (uint32_t y = 0; y < shine.height; ++y) {
        for (uint32_t x = 0; x < shine.width; ++x) {
            const size_t i = (static_cast<size_t>(y) * shine.width + x) * 4;
            const float s = saturate(static_cast<float>(std::max({shine.rgba[i], shine.rgba[i + 1], shine.rgba[i + 2]})) / 255 * 1.6f);
            const vec2 uv((static_cast<float>(x) + 0.5f) / static_cast<float>(shine.width), (static_cast<float>(y) + 0.5f) / static_cast<float>(shine.height));
            const bool eye = uv.x > low.x && uv.y > low.y && uv.x < high.x && uv.y < high.y;
            orm[i + 1] = byte(eye ? 0.06f : glm::mix(rough_smooth.x, rough_smooth.y, s)), orm[i + 2] = 0;
        }
    }
    save((name + "_base.jpg").c_str(), static_cast<int>(color.width), static_cast<int>(color.height), color.rgba, 94);
    save((name + "_normal.jpg").c_str(), static_cast<int>(relief.width), static_cast<int>(relief.height), relief.rgba, 94);
    save((name + "_orm.jpg").c_str(), static_cast<int>(shine.width), static_cast<int>(shine.height), orm, 92);
    return paint_ok();
}

// ---- Keys ------------------------------------------------------------------------------------------------------
// From one place per key: turns and shifts, and how fast they change there.
struct Keys {
    std::vector<Turning> turnings;
    std::vector<Shifting> shifts;
    void add(int node, const std::vector<mat4>& places)
    {
        Turning t{node, {}, {}};
        Shifting s{node, {}, {}};
        for (const mat4& m : places) {
            quat q = glm::normalize(glm::quat_cast(mat3(m)));
            if (!t.values.empty() && glm::dot(q, t.values.back()) < 0) q = -q;
            t.values.push_back(q), s.values.push_back(vec3(m[3]));
        }
        const size_t last = places.size() - 1;
        float turned = 0, shifted = 0;
        for (size_t k = 0; k <= last; ++k) {
            const size_t a = k ? k - 1 : 0, b = std::min(k + 1, last);
            const float per = kRate / static_cast<float>(b - a);
            t.slopes.push_back((t.values[b] - t.values[a]) * per), s.slopes.push_back((s.values[b] - s.values[a]) * per);
            turned = std::max(turned, 1 - std::abs(glm::dot(t.values[k], t.values[0]))), shifted = std::max(shifted, glm::distance(s.values[k], s.values[0]));
        }
        // Fingers and most of a face never move. And bones shift against each other, by a few millimetres in some places:
        // without that, soles sink into the ground.
        if (turned > 1e-7f) turnings.push_back(std::move(t));
        if (shifted > 1e-4f) shifts.push_back(std::move(s));
    }
};

// Whether what touches the ground stays where it is, and nothing is in it.
bool soles_hold(const Walker& w, const std::vector<Moment>& way)
{
    float slides = 0, deepest = 0, highest = 0;
    std::vector<vec3> put_down;            // where a corner of a sole touched the ground first
    std::vector<bool> touches;
    std::vector<BentPart> boots = {boot_on(w, Left), boot_on(w, Right)};
    for (const Moment& m : way) {
        size_t n = 0;
        float lowest = 1e9f;
        for (const BentPart& boot : boots) {
            for (size_t v = 0; v < boot.holds.size(); ++v) {
                if (boot.mesh.vertices[v].position.y > 0.02f) continue;
                const vec3 p = bent(w.person, m.joints, boot.holds[v], boot.mesh.vertices[v].position);
                if (n == put_down.size()) put_down.push_back(p), touches.push_back(false);
                const bool here = p.y < 0.002f;
                if (here && touches[n]) slides = std::max(slides, glm::distance(p, put_down[n]));
                else put_down[n] = p;
                touches[n++] = here, lowest = std::min(lowest, p.y);
            }
        }
        deepest = std::min(deepest, lowest), highest = std::max(highest, lowest);
    }
    const bool well = slides < 0.008f && deepest > -0.002f && highest < 0.004f;
    std::printf("soles slide by %.1f mm at most, and the lower one is %.1f to %.1f mm above the ground: %s\n", 1000 * slides, 1000 * deepest, 1000 * highest, well ? "ok" : "WRONG");
    return well;
}

}   // namespace

bool person_walks(const std::filesystem::path& from, const std::filesystem::path& textures, const PersonOptions& options)
{
    const std::optional<Person> person = read_person(from / "person.fbx");
    if (!person) return false;
    for (const char* name : {"Pelvis", "Spine", "Spine1", "Spine2", "Neck", "Head", "REye", "LEye", "REyeBlinkTop", "LEyeBlinkTop", "REyeBlinkBottom", "LEyeBlinkBottom"}) {
        if (person->joint(std::string("Bip01 ") + name) < 0) { std::printf("the person has no joint '%s'\n", name); return false; }
    }
    for (const char* side : kSides) {
        for (std::string name : {"Clavicle", "UpperArm", "Forearm", "Hand", "Thigh", "Calf", "Foot", "Toe0", "Finger0", "Finger01", "Finger02", "Finger1", "Finger11", "Finger12", "Finger2", "Finger21", "Finger22", "Finger3", "Finger31", "Finger32", "Finger4", "Finger41", "Finger42"}) {
            if (person->joint(std::string("Bip01 ") + side + " " + name) < 0) { std::printf("the person has no joint '%s %s'\n", side, name.c_str()); return false; }
        }
    }
    const std::optional<Recording> recording = read_recording(from / "walk.fbx", *person);
    if (!recording) return false;
    if (recording->rate != kRate || recording->poses.size() < 10) { std::printf("the walk must have %d poses a second\n", kRate); return false; }
    const Walker w(*person, *recording, options.mistake);
    for (const Side side : {Left, Right}) {
        const Contact c = contact(w, side);
        const int air = c.down - c.lifted;
        if (!(w.metres > 0.3f && w.metres < 3) || air < 3 || air > w.stride - 3) { std::printf("the recording is not one stride of a walk: %.2f m, a foot is in the air for %d of %d poses\n", w.metres, air, w.stride); return false; }
    }
    const Soles soles(w);
    std::printf("a stride: %d poses, %.3f m; the left foot is in the air from pose %d to %d, the right one from %d to %d\n", w.stride, w.metres, soles.contacts[0].lifted, soles.contacts[0].down, soles.contacts[1].lifted, soles.contacts[1].down);
    // book-begin: hips-down
    // A long step needs a longer leg than he has. So the hips go down as far as the longest reach of the third of a second
    // around it asks, and softly there and back.
    std::vector<float> down(kRunUp + kKeys + 1, 0), wanted = down;
    for (int round = 0; round < 3; ++round) {
        constexpr int kReach = 5;
        for (size_t i = 0; i < down.size(); ++i) wanted[i] = std::max(wanted[i], down[i] + 1.15f * moment_at(w, static_cast<int>(i) - kRunUp, soles, down[i]).short_by);
        const auto around = [&](const std::vector<float>& v, size_t i, auto&& join) { for (int k = -kReach; k <= kReach; ++k) join(v[static_cast<size_t>(std::clamp(static_cast<int>(i) + k, 0, static_cast<int>(v.size()) - 1))]); };
        std::vector<float> most(down.size(), 0);
        for (size_t i = 0; i < down.size(); ++i) around(wanted, i, [&](float x) { most[i] = std::max(most[i], x); });
        for (size_t i = 0; i < down.size(); ++i) { down[i] = 0; around(most, i, [&](float x) { down[i] += x / (2 * kReach + 1); }); }
    }
    // book-end: hips-down
    std::vector<Moment> run_up, way;
    for (int i = 0; i < kRunUp; ++i) run_up.push_back(moment_at(w, i - kRunUp, soles, down[static_cast<size_t>(i)]));
    for (int i = 0; i <= kKeys; ++i) way.push_back(moment_at(w, i, soles, down[static_cast<size_t>(i + kRunUp)]));

    float short_by = 0;
    for (const Moment& m : way) short_by = std::max(short_by, m.short_by);
    std::printf("the hips go down by up to %.0f mm for long steps; then legs are too short by %.1f mm at most\n", 1000 * *std::max_element(down.begin(), down.end()), 1000 * short_by);
    if (options.only_walk) return soles_hold(w, way) && short_by < 0.001f;
    const Oilskin coat = sew_oilskin(options.step);
    const size_t rest_at = 3 * kRate;  // the coat is stored as it is after three seconds, folds and all
    const Oilskin fine = sew_oilskin(options.fine, true);
    std::vector<vec3> fine_rest;
    std::printf("the coat falls as %zu points, and is drawn with %zu\n", fine.cut.points.size(), coat.cut.points.size()), std::fflush(stdout);
    const Moments worn = wear(w, fine, coat, run_up, way, rest_at, fine_rest, options.falls);
    if (worn.empty()) return false;
    const std::vector<vec3>& rest = worn[rest_at];
    const JointFit fit = fit_joints(rest, worn, options.coat_joints);
    std::printf("coat: %zu points, %zu triangles, %d joints; %.1f mm off, at worst %.0f\n", coat.cut.points.size(), coat.cut.triangles.size(), options.coat_joints, 1000 * fit.off, 1000 * fit.worst);

    file.next_file("_person");
    oilskin_materials();
    file.material({.name = "boots", .color = vec3(0.030f, 0.055f, 0.045f), .roughness = 0.24f});
    file.material({.name = "skin", .base = "person_head_base.jpg", .normal = "person_head_normal.jpg", .orm = "person_head_orm.jpg", .sheltered = true});
    file.material({.name = "suit", .base = "person_body_base.jpg", .normal = "person_body_normal.jpg", .orm = "person_body_orm.jpg", .sheltered = true});

    // ---- Joints: the person's own, as they hang from each other, and those of the coat, all from the hips.
    std::vector<float> times;
    for (int i = 0; i <= kKeys; ++i) times.push_back(static_cast<float>(i) / kRate);
    std::vector<Joint> joints;
    std::vector<int> nodes;
    Keys keys;
    const size_t hips = w.joint("Pelvis");
    for (size_t j = 0; j < person->joints.size(); ++j) {
        const PersonJoint& joint = person->joints[j];
        nodes.push_back(file.pivot(joint.name, way[0].joints[j], joint.above < 0 ? -1 : nodes[static_cast<size_t>(joint.above)]));
        joints.push_back({nodes.back(), joint.bind});
        std::vector<mat4> places;
        for (const Moment& m : way) places.push_back(joint.above < 0 ? m.joints[j] : glm::inverse(m.joints[static_cast<size_t>(joint.above)]) * m.joints[j]);
        keys.add(nodes.back(), places);
    }
    const mat4 from_hips = glm::inverse(person->joints[hips].bind);
    for (size_t c = 0; c < fit.joints[0].size(); ++c) {
        glm::vec4 middle(0);
        for (size_t i = 0; i < rest.size(); ++i) for (int k = 0; k < 4; ++k) if (fit.holds[i].joints[k] == static_cast<int>(c)) middle += fit.holds[i].weights[k] * glm::vec4(rest[i], 1);
        const mat4 bind = glm::translate(mat4(1), middle.w > 0 ? vec3(middle) / middle.w : vec3(0));
        std::vector<mat4> places;
        for (size_t k = 0; k < worn.size(); ++k) places.push_back(from_hips * fit.joints[k][c] * bind);
        nodes.push_back(file.pivot("coat " + std::to_string(c + 1), way[0].joints[hips] * places[0], nodes[hips]));
        joints.push_back({nodes.back(), bind});
        keys.add(nodes.back(), places);
    }
    const int skeleton = file.skin(joints);

    // ---- The coat, and what is sewn onto it: that follows the cloth as the joints move it.
    std::vector<std::vector<vec3>> shown(worn.size());
    for (size_t k = 0; k < worn.size(); ++k) for (size_t i = 0; i < rest.size(); ++i) shown[k].push_back(held(fit.holds[i], fit.joints[k], rest[i]));
    const int first_coat_joint = static_cast<int>(person->joints.size());
    const auto on_skeleton = [&](Hold h) { h.joints += glm::ivec4(first_coat_joint) * glm::ivec4(glm::greaterThan(h.weights, glm::vec4(0))); return h; };
    const std::vector<vec3> rest_normals = cloth_normals(coat.cut, shown[rest_at]);
    oilskin_pictures({coat, rest, rest_normals}, {fine, fine_rest, cloth_normals(fine.cut, fine_rest)}, textures);
    std::vector<std::vector<vec3>> normals;
    for (const std::vector<vec3>& points : shown) normals.push_back(cloth_normals(coat.cut, points));
    std::vector<BentPart> parts;
    for (const CoatPiece& piece : coat.pieces) {
        BentPart part{piece.material, {}, {}};
        std::vector<vec3> places;
        for (const Sewn& c : piece.corners) places.push_back(where(c, shown[rest_at], rest_normals));
        const bool cloth = &piece == &coat.pieces[0];
        if (cloth) {
            for (const Sewn& c : piece.corners) part.holds.push_back(on_skeleton(fit.holds[c.points.x])), places[part.holds.size() - 1] = rest[c.points.x];
        } else {
            Moments wanted(shown.size());
            for (size_t k = 0; k < shown.size(); ++k) for (const Sewn& c : piece.corners) wanted[k].push_back(where(c, shown[k], normals[k]));
            // On the same joints as the cloth under it, so that both stay one on the other.
            std::vector<std::vector<int>> under;
            for (const Sewn& c : piece.corners) {
                std::set<int> some;
                for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) if (c.shares[i] > 0 && fit.holds[c.points[i]].weights[k] > 0) some.insert(fit.holds[c.points[i]].joints[k]);
                under.emplace_back(some.begin(), some.end());
            }
            const std::vector<Hold> holds = hold_to(places, wanted, fit.joints, under);
            if (const float through = comes_through(piece, holds, places, fit, shown, normals); through > 0.001f) std::printf("  a piece of '%s' is at worst %.1f mm on the wrong side of the cloth\n", piece.material.c_str(), 1000 * through);
            for (const Hold& h : holds) part.holds.push_back(on_skeleton(h));
        }
        for (size_t i = 0; i < places.size(); ++i) part.mesh.vertices.push_back({places[i], cloth ? rest_normals[piece.corners[i].points.x] : vec3(0), piece.corners[i].uv});
        part.mesh.indices = piece.indices;
        if (!cloth) set_normals(part.mesh);
        // What is sewn on outside must look outwards, a lining inwards.
        float looks = 0;
        for (size_t i = 0; i < part.mesh.indices.size(); i += 3) {
            const Vertex &a = part.mesh.vertices[part.mesh.indices[i]], &b = part.mesh.vertices[part.mesh.indices[i + 1]], &c = part.mesh.vertices[part.mesh.indices[i + 2]];
            looks += glm::dot(glm::cross(b.position - a.position, c.position - a.position), rest_normals[piece.corners[part.mesh.indices[i]].points.x]);
        }
        if (looks * static_cast<float>(piece.looks) < 0) { std::printf("a piece of '%s' is sewn on the wrong way round\n", piece.material.c_str()); return false; }
        parts.push_back(std::move(part));
    }
    file.bent_node("raincoat", file.bent_mesh("raincoat", parts), skeleton);

    // ---- Legs in rubber boots; the face, and the hands.
    parts.clear();
    PersonPart body, face;
    for (const PersonPart& part : person->parts) {
        if (ends_with(part.material, "_body")) body = part;
        if (ends_with(part.material, "_head")) face = part;
    }
    if (body.mesh.indices.empty() || face.mesh.indices.empty()) { std::printf("the person has no materials '..._body' and '..._head'\n"); return false; }
    if (!person_pictures(w, face, from, "person_head", {0.62f, 0.32f}) || !person_pictures(w, body, from, "person_body", {0.90f, 0.50f})) return false;
    PersonPart seen = visible(w, body, Seen::Trousers);
    for (Vertex& v : seen.mesh.vertices) {     // trousers go into the boots, and do not fill the coat
        const Side side = v.position.x > 0 ? Right : Left;
        const vec3 hip = person->joints[w.joint(side, "Thigh")].bind[3], knee = person->joints[w.joint(side, "Calf")].bind[3], ankle = person->joints[w.joint(side, "Foot")].bind[3];
        const vec3 bone = v.position.y < knee.y ? glm::mix(ankle, knee, (v.position.y - ankle.y) / (knee.y - ankle.y)) : glm::mix(knee, hip, (v.position.y - knee.y) / (hip.y - knee.y));
        const vec2 out(v.position.x - bone.x, v.position.z - bone.z);
        const float most = glm::mix(0.050f, 0.066f, ramp(0.38f, 0.50f, v.position.y)), scale = std::min(1.0f, most / std::max(glm::length(out), 1e-6f));
        v.position.x = bone.x + out.x * scale, v.position.z = bone.z + out.y * scale;
    }
    parts.push_back({"suit", seen.mesh, seen.holds});
    for (const Side side : {Left, Right}) parts.push_back(boot_on(w, side));
    file.bent_node("legs", file.bent_mesh("legs", parts), skeleton);
    face = visible(w, face, Seen::Face);
    const PersonPart hands = visible(w, body, Seen::Hands);
    file.bent_node("head", file.bent_mesh("head", {{"skin", face.mesh, face.holds}, {"suit", hands.mesh, hands.holds}}), skeleton);

    // ---- The umbrella in the right hand.
    const size_t hand = w.joint(Right, "Hand");
    std::vector<mat4> places;
    for (const Moment& m : way) places.push_back(glm::inverse(m.joints[hand]) * glm::translate(mat4(1), m.umbrella.grip) * glm::mat4_cast(m.umbrella.turn));
    const mat4 first = way[0].joints[hand] * places[0];
    const int grip = file.pivot("grip", first, nodes[hand]);
    keys.add(grip, places);
    file.node("umbrella", open_umbrellas[4], first * at(0, 0.735f, 0), grip);
    file.animation("walk", times, keys.turnings, keys.shifts);
    return true;
}

}   // namespace alley
