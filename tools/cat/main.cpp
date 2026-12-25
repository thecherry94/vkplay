// Writes the cat of our streets, a cast of its own (base/people.h): <out>/cat.gltf, cat.bin and its pictures. All of it is ours.
//   make_cat <out> <yard>
// <yard>: a folder for yard.gltf, a yard with a kerb, a wall and a post, where tests let cats walk about.
//
// Shape: one formula, as the statue in the lane. Skeleton: spine, neck, head, a tail of eight joints, and four legs of three bones.
// Movements: not recorded but calculated. When and where a paw comes down follows from how a cat walks: hind leg, the
// foreleg of the same side a fifth of a stride later, then the other side. Numbers: Galvez-Lopez, Maes and Abourachid, "The search for stability on narrow supports", 2011.
// Speed and posture change from sitting to walking and back; the paws are found anew for each of them.
#include "../night_alley/alley.h"
#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

using alley::both, alley::capsule, alley::egg, alley::file, alley::kPi;
using glm::mat3, glm::mat4, glm::quat, glm::vec2, glm::vec3;
namespace fs = std::filesystem;

namespace {

constexpr float kRate = 30;            // poses a second

// ---- The skeleton, standing, looking along -z. No joint is turned: each is only a place. ---------------------------

enum Bone { Hips, Loin, Ribs, Chest, Neck, Head, Tail0, Tail7 = Tail0 + 7, Leg0 };       // from Leg0 on four for each leg: upper, lower, foot, toes
enum LegName { HindRight, ForeRight, HindLeft, ForeLeft };                                // in the order in which they come down
constexpr int kBones = Leg0 + 16;
int leg_bone(int leg, int part) { return Leg0 + 4 * leg + part; }
bool hind(int leg) { return leg == HindRight || leg == HindLeft; }
float side(int leg) { return leg == HindRight || leg == ForeRight ? 1.0f : -1.0f; }

std::array<vec3, kBones> made_places()
{
    std::array<vec3, kBones> p{};
    p[Hips] = {0, 0.222f, 0.130f}, p[Loin] = {0, 0.232f, 0.050f}, p[Ribs] = {0, 0.226f, -0.030f}, p[Chest] = {0, 0.220f, -0.100f};
    p[Neck] = {0, 0.243f, -0.152f}, p[Head] = {0, 0.272f, -0.198f};
    const vec3 tail[] = {{0, 0.226f, 0.178f}, {0, 0.205f, 0.214f}, {0, 0.177f, 0.244f}, {0, 0.146f, 0.270f}, {0, 0.119f, 0.300f}, {0, 0.103f, 0.337f}, {0, 0.101f, 0.377f}, {0, 0.112f, 0.415f}};
    for (int i = 0; i < 8; ++i) p[static_cast<size_t>(Tail0 + i)] = tail[i];
    for (int leg = 0; leg < 4; ++leg) {
        const float s = side(leg);
        const vec3 places[2][4] = {{{s * 0.034f, 0.168f, -0.140f}, {s * 0.038f, 0.124f, -0.060f}, {s * 0.030f, 0.034f, -0.090f}, {s * 0.028f, 0.012f, -0.108f}},
                                   {{s * 0.034f, 0.205f, 0.135f}, {s * 0.044f, 0.142f, 0.074f}, {s * 0.036f, 0.074f, 0.160f}, {s * 0.032f, 0.014f, 0.134f}}};
        for (int i = 0; i < 4; ++i) p[static_cast<size_t>(leg_bone(leg, i))] = places[hind(leg)][i];
    }
    return p;
}
const std::array<vec3, kBones> kMade = made_places();
int above(int bone)
{
    if (bone == Hips) return -1;
    if (bone == Tail0) return Hips;
    if (bone < Leg0) return bone - 1;
    const int part = (bone - Leg0) % 4, leg = (bone - Leg0) / 4;
    return part ? bone - 1 : hind(leg) ? static_cast<int>(Hips) : static_cast<int>(Chest);
}
std::string bone_name(int bone)
{
    constexpr const char* kSpine[] = {"cat", "loin", "ribs", "chest", "neck", "head"};
    constexpr const char *kLegs[] = {"hind_right", "fore_right", "hind_left", "fore_left"}, *kParts[] = {"thigh_", "shin_", "foot_", "toes_"};
    if (bone < Tail0) return kSpine[bone];
    if (bone < Leg0) return "tail_" + std::to_string(bone - Tail0 + 1);
    return std::string(kParts[(bone - Leg0) % 4]) + kLegs[(bone - Leg0) / 4];
}

// ---- The body ------------------------------------------------------------------------------------------------

vec3 at_bone(int b) { return kMade[static_cast<size_t>(b)]; }
float leg_shape(vec3 p, int leg)
{
    const vec3 a = at_bone(leg_bone(leg, 0)), b = at_bone(leg_bone(leg, 1)), c = at_bone(leg_bone(leg, 2)), d = at_bone(leg_bone(leg, 3));
    const vec3 in(side(leg) * -0.006f, 0, 0);
    float f = 0;
    if (hind(leg)) {
        f = egg(p, glm::mix(a, b, 0.42f) + vec3(side(leg) * 0.002f, -0.004f, 0.012f), {0.024f, 0.054f, 0.046f});
        f = both(f, capsule(p, glm::mix(a, b, 0.4f), b, 0.026f, 0.019f), 0.02f);
        f = both(f, capsule(p, b, glm::mix(b, c, 0.65f), 0.021f, 0.0110f), 0.018f);
        f = both(f, capsule(p, glm::mix(b, c, 0.6f), c, 0.0105f, 0.0085f), 0.008f);
        f = both(f, capsule(p, c, d + vec3(0, 0.003f, 0), 0.0085f, 0.0095f), 0.006f);
    } else {
        f = capsule(p, a + in, b + in * 0.5f, 0.026f, 0.017f);
        f = both(f, capsule(p, b, c, 0.0155f, 0.0095f), 0.012f);
        f = both(f, capsule(p, c, d + vec3(0, 0.003f, 0), 0.0095f, 0.010f), 0.006f);
    }
    // The paw: round, a little wider than the leg, with four toes in front.
    f = both(f, egg(p, d + vec3(0, 0.001f, -0.008f), {0.0135f, 0.0125f, 0.0185f}), 0.007f);
    for (int toe = 0; toe < 4; ++toe) f = both(f, egg(p, d + vec3((static_cast<float>(toe) - 1.5f) * 0.0060f, -0.0025f, toe == 1 || toe == 2 ? -0.0235f : -0.0195f), {0.0042f, 0.0070f, 0.0070f}), 0.0025f);
    return std::max(f, -p.y);
}
float shape(vec3 p)
{
    const vec3 q(std::abs(p.x), p.y, p.z);
    // Trunk: deep in the chest, tucked up before the hind legs.
    float d = egg(p, {0, 0.196f, -0.075f}, {0.046f, 0.058f, 0.088f});
    d = both(d, egg(p, {0, 0.197f, 0.030f}, {0.045f, 0.047f, 0.100f}), 0.04f);
    d = both(d, egg(p, {0, 0.200f, 0.128f}, {0.044f, 0.050f, 0.060f}), 0.03f);
    d = both(d, capsule(p, {0, 0.226f, -0.095f}, {0, 0.228f, 0.120f}, 0.024f, 0.026f), 0.03f);
    d = both(d, capsule(q, {0.024f, 0.236f, -0.100f}, {0.030f, 0.185f, -0.128f}, 0.013f, 0.020f), 0.018f);     // shoulder blades
    // Neck and head.
    d = both(d, capsule(p, {0, 0.215f, -0.130f}, {0, 0.274f, -0.200f}, 0.047f, 0.036f), 0.03f);
    d = both(d, egg(p, {0, 0.286f, -0.222f}, {0.041f, 0.037f, 0.042f}), 0.016f);
    d = both(d, egg(q, {0.019f, 0.276f, -0.232f}, {0.021f, 0.018f, 0.024f}), 0.010f);
    d = both(d, egg(q, {0.0085f, 0.2715f, -0.2590f}, {0.0115f, 0.0090f, 0.0125f}), 0.007f);                       // muzzle
    d = both(d, egg(p, {0, 0.2795f, -0.2620f}, {0.0085f, 0.0085f, 0.0110f}), 0.008f);
    d = both(d, egg(p, {0, 0.2635f, -0.2530f}, {0.0110f, 0.0065f, 0.0120f}), 0.005f);
    // Ears: hollow in front.
    {
        const vec3 foot(0.0245f, 0.312f, -0.2130f), tip(0.0360f, 0.3590f, -0.2110f), axis = glm::normalize(tip - foot);
        const float t = glm::dot(q - foot, axis) / glm::length(tip - foot), wide = 0.0195f * std::max(1 - t, 0.0f) * (1 + 0.35f * t) + 0.0030f;
        const vec3 across = glm::normalize(glm::cross(axis, vec3(-0.35f, 0, -1))), out = glm::cross(across, axis);
        const vec3 r = q - foot;
        const float x = glm::dot(r, across), z = glm::dot(r, out) + 7.0f * x * x;
        const float ear = std::max(std::max(std::abs(x) - wide, std::abs(z) - 0.0052f * (1 - 0.35f * t)), std::max(-t - 0.25f, t - 1) * glm::length(tip - foot)) * 0.8f;
        d = both(d, ear, 0.006f);
    }
    for (int leg = 0; leg < 4; ++leg) if (side(leg) * p.x > -0.02f) d = both(d, leg_shape(p, leg), hind(leg) ? 0.018f : 0.014f);
    // Tail.
    float tail = capsule(p, {0, 0.222f, 0.150f}, at_bone(Tail0), 0.020f, 0.0150f);
    for (int i = 0; i < 7; ++i) tail = both(tail, capsule(p, at_bone(Tail0 + i), at_bone(Tail0 + i + 1), 0.0148f - 0.0004f * static_cast<float>(i), 0.0144f - 0.0004f * static_cast<float>(i)), 0.004f);
    tail = both(tail, capsule(p, at_bone(Tail7), at_bone(Tail7) + vec3(0, 0.014f, 0.030f), 0.0122f, 0.0075f), 0.004f);
    return both(d, tail, 0.014f);
}

// On which bones a point of the skin hangs: the closest ones, softly.
Hold holds(vec3 p)
{
    std::array<float, kBones> apart{};
    for (int b = 0; b < kBones; ++b) {
        vec3 a = at_bone(b), e = a;
        float thick = 0.02f;
        if (b < Head) e = at_bone(b + 1), thick = b == Neck ? 0.033f : 0.045f;
        else if (b == Head) e = {0, 0.272f, -0.262f}, thick = 0.035f;
        else if (b < Tail7) e = at_bone(b + 1), thick = 0.014f;
        else if (b == Tail7) e = a + vec3(0, 0.014f, 0.03f), thick = 0.012f;
        else {
            const int part = (b - Leg0) % 4;
            if (part < 3) e = at_bone(b + 1);
            else e = a + vec3(0, 0, -0.022f);
            thick = part == 0 ? 0.030f : part == 1 ? 0.014f : 0.011f;
            if (side((b - Leg0) / 4) * p.x < -0.004f) { apart[static_cast<size_t>(b)] = 1e3f; continue; }
        }
        apart[static_cast<size_t>(b)] = std::max(capsule(p, a, e + vec3(0, 1e-5f, 0), 0, 0) / thick, 0.0f);
    }
    std::array<int, kBones> order{};
    for (int b = 0; b < kBones; ++b) order[static_cast<size_t>(b)] = b;
    std::partial_sort(order.begin(), order.begin() + 4, order.end(), [&](int a, int b) { return apart[static_cast<size_t>(a)] < apart[static_cast<size_t>(b)]; });
    Hold h;
    const float least = apart[static_cast<size_t>(order[0])];
    for (int k = 0; k < 4; ++k) h.joints[k] = order[static_cast<size_t>(k)], h.weights[k] = std::exp(-(apart[static_cast<size_t>(order[static_cast<size_t>(k)])] - least) / 0.16f);
    for (int k = 1; k < 4; ++k) if (h.weights[k] < 0.02f) h.weights[k] = 0, h.joints[k] = 0;
    h.weights /= h.weights.x + h.weights.y + h.weights.z + h.weights.w;
    return h;
}

// ---- Its coat: each corner takes its colour from a strip that goes from black over grey to white; a second strip is pink. -----------

vec2 colour_at(vec3 p, vec3 n)
{
    const float x = std::abs(p.x), back = ramp(0.165f, 0.235f, p.y);
    // Stripes across the flanks, bent like the ribs; rings on legs and tail.
    float stripes = 0;
    if (p.z > -0.14f && p.z < 0.20f && p.y > 0.12f) stripes = 0.5f + 0.5f * std::sin((p.z + 0.35f * (p.y - 0.2f)) * 175 + 1.7f * noise3(p * 30.0f, 3));
    if (p.y <= 0.12f && p.z < 0.2f) stripes = (0.5f + 0.5f * std::sin(p.y * 260)) * ramp(0.05f, 0.08f, p.y);
    if (p.z >= 0.17f) stripes = 0.5f + 0.5f * std::sin(glm::length(p - at_bone(Tail0)) * 130);
    float tone = 0.50f + 0.06f * noise3(p * 60.0f, 5) - 0.24f * ramp(0.35f, 0.85f, stripes) - 0.16f * back * ramp(0.016f, 0.004f, x);
    if (p.z > 0.38f) tone = 0.12f;                                                                  // the tip of the tail
    // The head: lines on the forehead, light around the eyes.
    if (p.z < -0.19f && p.y > 0.29f) tone = 0.44f - 0.2f * ramp(0.4f, 0.9f, 0.5f + 0.5f * std::sin(x * 620 + 0.6f)) * ramp(0.292f, 0.300f, p.y);
    if (p.z < -0.235f && p.y < 0.295f) tone = glm::mix(tone, 0.62f, 0.6f);
    // White: muzzle, throat, chest, belly and legs.
    float white = ramp(0.2755f, 0.2700f, p.y + 0.35f * x) * ramp(-0.236f, -0.246f, p.z);
    white = std::max(white, ramp(-0.10f, -0.14f, p.z) * ramp(0.262f, 0.250f, p.y + 0.5f * x) * ramp(0.2f, -0.35f, n.z));
    white = std::max(white, ramp(0.118f, 0.104f, p.y + 0.10f * (p.z > 0.10f ? p.z - 0.10f : 0.0f) + 0.006f * noise3(p * 60.0f, 7)) * (p.z < 0.2f ? 1.0f : 0.0f));
    white = std::max(white, ramp(0.168f, 0.152f, p.y + 0.008f * noise3(p * 40.0f, 9)) * ramp(-0.2f, -0.6f, n.y));
    tone = glm::mix(tone, 0.95f, white);
    const bool nose = p.z < -0.2685f && p.y > 0.2745f && p.y < 0.283f && x < 0.0062f;
    const bool in_ear = p.y > 0.318f && n.z < -0.55f && p.z < -0.2085f;
    return {std::clamp(tone, 0.02f, 0.98f), nose || in_ear ? 0.75f : 0.25f};
}

// ---- Poses ------------------------------------------------------------------------------------------------------

struct Pose {
    std::array<quat, kBones> turns;    // in the world, out of the pose it was made in
    std::array<vec3, kBones> places;
};
quat about(vec3 axis, float degrees) { return glm::angleAxis(glm::radians(degrees), axis); }
const vec3 kRight(1, 0, 0), kUp(0, 1, 0), kAhead(0, 0, -1);

// What the cat does with its body at one moment. Angles in degrees.
struct Body {
    vec3 hips;                         // in the world
    float heading = 0;                 // to the left
    std::array<float, 4> rise{};       // of the spine, from the hips on: how far each piece points up, more than standing
    float bend = 0;                    // to the left, all along the spine
    float roll = 0, twist = 0;         // of the hips
    float neck = 0;                    // up
    vec3 look{0};                      // of the head in the world: to the left, up, tilted to the right
    std::array<vec2, 8> tail{};        // of each piece: how far to the left of straight back it points, and how far up
    float knees = 0.25f;               // how far they point outwards
    std::array<float, 4> blade{};      // forelegs: how far the shoulder slides ahead, in metres
};
struct Paw {
    vec3 at;                           // the joint of the toes, in the world
    float heading = 0;
    float foot = 0;                    // how far the foot leans forward over the toes, in degrees, more than standing
    float toes = 0;                    // how far the paw points down
};

std::array<float, 4> g_longest{};       // how far legs had to be stretched, for whoever changes the numbers

Pose pose_of(const Body& b, const std::array<Paw, 4>& paws)
{
    Pose p;
    const auto made = [](int from, int to) { return at_bone(to) - at_bone(from); };
    const quat heading = about(kUp, b.heading);
    p.places[Hips] = b.hips;
    float up = 0, aside = 0;
    for (int i = Hips; i <= Chest; ++i) {
        up = b.rise[static_cast<size_t>(i)], aside = b.bend * (static_cast<float>(i) - 0.5f) / 3;
        const float share = 1 - static_cast<float>(i) / 3;
        p.turns[static_cast<size_t>(i)] = heading * about(kUp, aside + b.twist * (2 * share - 1)) * about(kRight, up) * about(kAhead, -b.roll * share);
        if (i > Hips) p.places[static_cast<size_t>(i)] = p.places[static_cast<size_t>(i) - 1] + p.turns[static_cast<size_t>(i) - 1] * made(i - 1, i);
    }
    p.places[Neck] = p.places[Chest] + p.turns[Chest] * made(Chest, Neck);
    p.turns[Neck] = heading * about(kUp, 0.45f * b.look.x + aside) * about(kRight, b.neck);
    p.places[Head] = p.places[Neck] + p.turns[Neck] * made(Neck, Head);
    p.turns[Head] = heading * about(kUp, b.look.x) * about(kRight, b.look.y) * about(kAhead, b.look.z);
    for (int i = 0; i < 8; ++i) {
        const size_t n = static_cast<size_t>(Tail0 + i);
        const vec3 was = i < 7 ? made(Tail0 + i, Tail0 + i + 1) : vec3(0, 0.014f, 0.030f);
        const vec2 to = b.tail[static_cast<size_t>(i)] - vec2(0, glm::degrees(std::asin(was.y / glm::length(was))));
        p.places[n] = i == 0 ? p.places[Hips] + p.turns[Hips] * made(Hips, Tail0) : p.places[n - 1] + p.turns[n - 1] * made(Tail0 + i - 1, Tail0 + i);
        p.turns[n] = heading * about(kUp, -to.x) * about(kRight, -to.y);
    }
    for (int leg = 0; leg < 4; ++leg) {
        const Paw& paw = paws[static_cast<size_t>(leg)];
        const int upper = leg_bone(leg, 0), body = hind(leg) ? Hips : Chest;
        const auto n = [&](int part) { return static_cast<size_t>(upper + part); };
        const quat facing = about(kUp, paw.heading);
        p.places[n(3)] = paw.at, p.turns[n(3)] = facing * about(kRight, -paw.toes);
        p.turns[n(2)] = facing * about(kRight, -paw.foot);
        p.places[n(2)] = paw.at - p.turns[n(2)] * made(upper + 2, upper + 3);
        const vec3 hip = p.places[static_cast<size_t>(body)] + p.turns[static_cast<size_t>(body)] * (made(body, upper) + vec3(0, 0, -b.blade[static_cast<size_t>(leg)]));
        // Two bones and where they bend: knees forward, elbows back.
        const vec3 goal = p.places[n(2)], was_a = made(upper, upper + 1), was_b = made(upper + 1, upper + 2);
        float a = glm::length(was_a), c = glm::length(was_b);
        const float span = glm::distance(hip, goal), longer = std::max(span / ((a + c) * 0.998f), 1.0f);
        a *= longer, c *= longer;
        g_longest[static_cast<size_t>(leg)] = std::max(g_longest[static_cast<size_t>(leg)], longer);
        const vec3 to = glm::normalize(goal - hip), across = heading * kRight;
        const vec3 bends = glm::normalize(hind(leg) ? glm::cross(across, to) : glm::cross(to, across)) + across * side(leg) * (hind(leg) ? b.knees : 0.10f);
        const vec3 out = glm::normalize(bends - to * glm::dot(bends, to));
        const float cosine = std::clamp((a * a + span * span - c * c) / (2 * a * std::max(span, 1e-4f)), -1.0f, 1.0f);
        const vec3 knee = hip + a * (cosine * to + std::sqrt(1 - cosine * cosine) * out);
        // Each bone turns with the plane in which the leg bends.
        const auto frame = [](vec3 along, vec3 normal) { const vec3 x = glm::normalize(along), y = glm::normalize(glm::cross(normal, x)); return glm::quat_cast(mat3(x, y, glm::cross(x, y))); };
        const vec3 plane = glm::cross(to, out), was_plane = glm::cross(glm::normalize(was_a + was_b), vec3(0, 0, hind(leg) ? -1.0f : 1.0f));
        p.places[n(0)] = hip, p.turns[n(0)] = frame(knee - hip, plane) * glm::inverse(frame(was_a, was_plane));
        p.places[n(1)] = knee, p.turns[n(1)] = frame(goal - knee, plane) * glm::inverse(frame(was_b, was_plane));
    }
    return p;
}

// ---- Walking -------------------------------------------------------------------------------------------------------

constexpr float kStride = 0.40f, kCycle = 0.80f;         // metres and seconds: 0.5 m/s
constexpr std::array<float, 4> kDown = {0.0f, 0.20f, 0.50f, 0.70f};      // when in the stride each paw comes down
float stands(int leg) { return hind(leg) ? 0.65f : 0.69f; }              // for this share of a stride

// A walk that may begin or end sitting. How far the cat has come, how far its gait has got, and how much it sits, over time.
struct Walk {
    std::function<float(float)> metres, clock, sits, heading;     // metres: of the hips; clock: in strides
    vec2 from{0};                      // where the middle of the cat is at time 0
    float begins = -1e9f, ends = 1e9f; // before and after that all paws stand where they do when it sits
    float settled = 1e9f;              // and when nothing moves any more
};
constexpr float kMiddle = 0.135f;      // the hips are so far behind the middle of the cat, around which it turns

vec2 ground_place(const Walk& w, float t)      // of the hips: x, z. The way is walked in small steps, as its heading changes.
{
    vec2 p = w.from;
    if (!w.heading) return p + vec2(0, kMiddle - (w.metres(t) - w.metres(0)));
    constexpr float kStep = 0.02f;
    const float sign = t < 0 ? -1.0f : 1.0f;
    for (float s = 0; s < std::abs(t); s += kStep) {
        const float a = sign * s, b = sign * std::min(s + kStep, std::abs(t)), go = w.metres(b) - w.metres(a), h = glm::radians(w.heading(0.5f * (a + b)));
        p += go * vec2(-std::sin(h), -std::cos(h));
    }
    const float h = glm::radians(w.heading(t));
    return p + kMiddle * vec2(std::sin(h), std::cos(h));
}
float heading_at(const Walk& w, float t) { return w.heading ? w.heading(t) : 0.0f; }

// Where a paw is when the cat sits, seen from the hips.
vec3 sitting_paw(int leg) { return hind(leg) ? vec3(side(leg) * 0.050f, 0.014f, -0.092f) : vec3(side(leg) * 0.024f, 0.012f, -0.188f); }
constexpr float kSitting = 0.074f;     // height of the hips

// The moment at which the clock shows a number; it never goes back.
float when(const Walk& w, float strides)
{
    float lo = -20, hi = 20;
    for (int i = 0; i < 50; ++i) (w.clock(0.5f * (lo + hi)) < strides ? lo : hi) = 0.5f * (lo + hi);
    return 0.5f * (lo + hi);
}

struct Step {
    float from, to;                    // seconds in which it stands
    vec3 at;
    float heading;
    bool sitting;
};
Step step_of(const Walk& w, int leg, int number)     // the number-th time that it comes down
{
    const float down = static_cast<float>(number) + kDown[static_cast<size_t>(leg)];
    Step s{when(w, down), when(w, down + stands(leg)), {}, 0, false};
    const float middle = 0.5f * (s.from + s.to);
    const auto lay = [&](float t, vec3 seen) {
        const float h = heading_at(w, t);
        const vec2 hips = ground_place(w, t);
        s.at = vec3(hips.x, 0, hips.y) + about(kUp, h) * seen, s.heading = h;
    };
    // A cat that sits down does not lift a paw any more in the last moments, and whichever is in the air comes down; one that gets up may lift one at once.
    s.from = std::min(s.from, when(w, down - 1 + stands(leg)) + 0.28f);
    if (s.from <= w.begins) s.to = std::max(s.to, w.begins + 0.03f);
    // Under hip or shoulder half way through; fore and hind paws of a side come down almost at the same place, close to the middle line.
    if (s.from <= w.begins) lay(w.begins, sitting_paw(leg)), s.from = -1e9f, s.sitting = true;
    else if (s.to >= w.ends - 0.30f) lay(std::min(w.settled, 1e8f), sitting_paw(leg)), s.to = 1e9f, s.sitting = true;
    else lay(middle, vec3(side(leg) * (hind(leg) ? 0.017f : 0.019f), hind(leg) ? 0.014f : 0.012f, hind(leg) ? 0.014f : -0.267f));
    return s;
}

Paw paw_at(const Walk& w, int leg, float t)
{
    int number = static_cast<int>(std::floor(w.clock(t) - kDown[static_cast<size_t>(leg)]));
    Step now = step_of(w, leg, number);
    // Before the first and after the last step it stands where the cat sits.
    while (now.from > t) now = step_of(w, leg, --number);
    for (Step next = step_of(w, leg, number + 1); next.from <= t; next = step_of(w, leg, number + 1)) now = next, ++number;
    const bool h = hind(leg);
    const auto stands_like = [&](const Step& s, float u) {       // u: 0 when it comes down, 1 when it leaves
        // The foot leans further and further forward, over its toes; the hind one begins by leaning back, and of a sitting cat it lies on the ground.
        const float flat = h ? 62.0f : -18.0f;
        if (s.sitting && s.from < -1e8f) return vec2(glm::mix(h ? flat : 0.0f, h ? -36.0f : 30.0f, ramp(h ? 0.3f : 0.75f, 1, u)), 0);
        if (s.sitting) return vec2(glm::mix(h ? 16.0f : -20.0f, h ? flat : 0.0f, ramp(0, h ? 0.9f : 0.5f, u)), 0);
        return vec2(h ? glm::mix(16.0f, -36.0f, u * u * (1.6f - 0.6f * u)) : glm::mix(-24.0f, 30.0f, u * u), 0);
    };
    if (t <= now.to) {
        const float begin = std::max(now.from, w.begins > -1e8f ? w.begins : now.from), end = std::min(now.to, w.settled);
        const vec2 lean = stands_like(now, saturate((t - begin) / std::max(end - begin, 1e-3f)));
        return {now.at, now.heading, h ? -lean.x + 0.0f : lean.x, 0};
    }
    // In the air: quickly up, a flat arc, and gently down.
    const Step next = step_of(w, leg, number + 1);
    const float u = saturate((t - now.to) / std::max(next.from - now.to, 1e-3f)), way = ramp(0, 1, u) * 0.6f + 0.4f * u;
    const float apart = glm::distance(now.at, next.at), high = (h ? 0.030f : 0.036f) * saturate(apart / 0.12f);
    // Whoever lifts a paw as soon as it gets up has not rolled over it yet.
    const float rolled = now.sitting ? saturate((now.to - w.begins) / 0.45f) : 1.0f;
    const vec2 left = stands_like(now, rolled), lands = stands_like(next, 0);
    const float folded = std::sin(kPi * std::pow(u, 0.8f));
    const float lean = glm::mix(left.x, lands.x, ramp(0.15f, 0.95f, u)) + (h ? -28.0f : 62.0f) * folded;
    Paw paw{glm::mix(now.at, next.at, way), glm::mix(now.heading, next.heading, way), h ? -lean : lean, 0};
    paw.at.y += high * std::sin(kPi * std::pow(u, 0.75f));
    paw.toes = (h ? 38.0f : 55.0f) * std::sin(kPi * ramp(0, 1, u)) * (1 - 0.6f * u);
    return paw;
}

// How a cat sits, `t` seconds after it began: breathing, and a tail around its paws whose tip cannot keep still.
constexpr std::array<float, 4> kSitSpine = {54, 57, 44, 20};
Body body_at(const Walk& w, float t)
{
    Body b;
    const float sit = saturate(w.sits(t)), c = w.clock(t), h = heading_at(w, t), walks = 1 - sit;
    const vec2 at = ground_place(w, t);
    const float bob = 0.0035f * std::sin(4 * kPi * (c - 0.10f)) * walks, sway = 0.009f * std::sin(2 * kPi * (c - 0.08f)) * walks;
    const vec3 aside = about(kUp, h) * vec3(sway, 0, 0);
    b.hips = vec3(at.x, glm::mix(0.207f + bob, kSitting, sit), at.y) + aside;
    b.knees = glm::mix(b.knees, 0.45f, sit);
    b.heading = h;
    for (size_t i = 0; i < 4; ++i) b.rise[i] = glm::mix(1.2f * std::sin(4 * kPi * (c - 0.05f - 0.06f * static_cast<float>(i))) * walks, kSitSpine[i], sit);
    // The spine follows the turn before the hips do.
    const float soon = heading_at(w, t + 0.22f) - h;
    b.bend = 5.0f * std::sin(2 * kPi * (c - 0.02f)) * walks + std::clamp(1.6f * soon, -34.0f, 34.0f);
    b.roll = 3.5f * std::sin(2 * kPi * (c - 0.10f)) * walks;
    b.twist = 3.0f * std::sin(2 * kPi * (c - 0.30f)) * walks;
    b.neck = glm::mix(-16.0f, 30.0f, sit) - 1.0f * bob / 0.0035f;
    b.look = {std::clamp(2.0f * soon, -38.0f, 38.0f), glm::mix(-6.0f, 2.0f, sit), 0};
    for (int leg = 0; leg < 4; ++leg) if (!hind(leg)) b.blade[static_cast<size_t>(leg)] = 0.016f * std::cos(2 * kPi * (c - kDown[static_cast<size_t>(leg)] - 0.02f)) * walks;
    // Walking: down, and up again at its end, and each piece sways a little after the one before. Sitting: to the ground, and along it around the paws.
    constexpr std::array<float, 8> kUpWalking = {-22, -38, -36, -20, 4, 28, 44, 52}, kSideSitting = {10, 34, 62, 88, 112, 134, 152, 166}, kUpSitting = {-34, -22, -2, 0, 0, 0, 0, 3};
    for (size_t i = 0; i < 8; ++i) {
        const float f = static_cast<float>(i);
        const vec2 walking((5 + 1.6f * f) * std::sin(2 * kPi * (c - 0.10f - 0.07f * f)), kUpWalking[i] + 2.5f * std::sin(4 * kPi * (c - 0.05f * f)));
        b.tail[i] = glm::mix(walking, vec2(kSideSitting[i], kUpSitting[i]), sit);
    }
    return b;
}
Pose walk_pose(const Walk& w, float t)
{
    std::array<Paw, 4> paws;
    for (int leg = 0; leg < 4; ++leg) paws[static_cast<size_t>(leg)] = paw_at(w, leg, t);
    return pose_of(body_at(w, t), paws);
}

// ---- What the file gets ------------------------------------------------------------------------------------------

std::vector<int> nodes;
void movement(const std::string& name, float seconds, const std::function<Pose(float)>& pose)
{
    const int count = std::max(static_cast<int>(std::lround(seconds * kRate)), 1);
    std::vector<float> times;
    std::vector<Pose> poses;
    for (int i = 0; i <= count; ++i) times.push_back(seconds * static_cast<float>(i) / static_cast<float>(count)), poses.push_back(pose(times.back()));
    std::vector<Turning> turnings;
    std::vector<Shifting> shifts;
    for (int b = 0; b < kBones; ++b) {
        const size_t n = static_cast<size_t>(b);
        const int up = above(b);
        const size_t a = static_cast<size_t>(std::max(up, 0));
        Turning t{nodes[n], {}, {}};
        Shifting s{nodes[n], {}, {}};
        const vec3 rest = up < 0 ? kMade[n] : kMade[n] - kMade[a];
        float turned = 0, shifted = 0;
        for (const Pose& p : poses) {
            quat q = glm::normalize(up < 0 ? p.turns[n] : glm::inverse(p.turns[a]) * p.turns[n]);
            if (!t.values.empty() && glm::dot(q, t.values.back()) < 0) q = -q;
            if (!t.values.empty()) {
                const float jump = glm::degrees(2 * std::acos(std::min(glm::dot(q, t.values.back()), 1.0f)));
                if (jump > 75) std::printf("  %s: %s turns by %.0f degrees at %.2f s\n", name.c_str(), bone_name(b).c_str(), static_cast<double>(jump), static_cast<double>(t.values.size()) / kRate);
            }
            t.values.push_back(q);
            s.values.push_back(up < 0 ? p.places[n] : glm::inverse(p.turns[a]) * (p.places[n] - p.places[a]));
            turned = std::max(turned, 1 - std::abs(glm::dot(q, t.values[0]))), shifted = std::max(shifted, glm::distance(s.values.back(), s.values[0]));
        }
        if (turned < 1e-7f) t.values.resize(1);
        if (shifted < 1e-4f) s.values.resize(1);
        turnings.push_back(std::move(t));
        if (s.values.size() > 1 || glm::distance(s.values[0], rest) > 1e-4f) shifts.push_back(std::move(s));
    }
    file.animation(name, times, turnings, shifts);
    std::printf("%-22s %4.1f s; legs stretched by %.0f %.0f %.0f %.0f %%\n", name.c_str(), static_cast<double>(seconds), 100 * static_cast<double>(g_longest[0] - 1), 100 * static_cast<double>(g_longest[1] - 1), 100 * static_cast<double>(g_longest[2] - 1), 100 * static_cast<double>(g_longest[3] - 1));
    g_longest.fill(1);
}

float calm_ramp(float t, float over) { return t <= 0 ? 0 : t >= over ? t - over / 2 : over * (std::pow(t / over, 3.0f) - std::pow(t / over, 4.0f) / 2); }    // a way whose speed rises from 0 to 1

void movements()
{
    // book-begin: cat-walks
    const auto steady = [](float t) { return t / kCycle; };
    const Walk walk{[](float t) { return kStride * t / kCycle; }, steady, [](float) { return 0.0f; }, nullptr, {0, 0.130f - kMiddle}};
    movement("walk_neutral", kCycle, [&](float t) { return walk_pose(walk, t); });

    // Up and off. At first the steps are quick and small; in the end the cat walks as walk_neutral does, and stops where that begins.
    const auto start = [&](float turn, float strides, float speeds_up) {
        constexpr float kQuick = 0.5f, kFirst = 1.0f;      // where in the gait it begins: a forepaw is lifted at once, then the hind one of the other side
        Walk w;
        w.clock = [=](float t) { return kFirst + (t < 0 ? t : calm_ramp(t, kQuick)) / kCycle; };
        w.metres = [=](float t) { return t < 0 ? 0.0f : kStride / kCycle * calm_ramp(t, speeds_up); };
        w.sits = [=](float t) { return 1 - ramp(0.05f, 0.95f, t); };
        if (turn != 0) w.heading = [=](float t) { return turn * ramp(0.15f, speeds_up + 0.1f, t); };
        w.from = {0, 0.130f - kMiddle};
        w.begins = 0;
        return std::pair(w, kQuick / 2 + (strides - kFirst) * kCycle);
    };
    const auto starts = [&](const std::string& name, float turn, float strides, float speeds_up) {
        const auto [w, seconds] = start(turn, strides, speeds_up);
        movement(name, seconds, [&w = w](float t) { return walk_pose(w, t); });
    };
    starts("walk_start", 0, 3, 1.3f);
    for (const float turn : {60.0f, 120.0f, 180.0f}) for (const float sign : {1.0f, -1.0f}) starts(std::string("turn_") + (sign > 0 ? "left_" : "right_") + std::to_string(static_cast<int>(turn)) + "_to_walk", sign * turn, 4, 1.9f);
    // And down again.
    Walk stop;
    constexpr float kSlowDown = 1.1f, last = 2.0f;
    stop.clock = [=](float t) { return (t < 0 ? t : kSlowDown / 2 - (t < kSlowDown ? calm_ramp(kSlowDown - t, kSlowDown) : 0.0f)) / kCycle; };
    stop.metres = [clock = stop.clock](float t) { return kStride * clock(t) - 0.02f * ramp(0.5f, 1.4f, t); };
    stop.sits = [=](float t) { return ramp(0.55f, 1.55f, t); };
    stop.from = {0, 0.130f - kMiddle};
    stop.ends = kSlowDown, stop.settled = last;
    movement("walk_stop", last, [&](float t) { return walk_pose(stop, t); });
    // book-end: cat-walks

    // Up, a few steps around, and down again.
    for (const float sign : {1.0f, -1.0f}) {
        constexpr float kAll = 2.4f, kPart = 0.7f;
        Walk w;
        w.clock = [=](float t) { return 0.5f + 1.5f * (t < 0 ? t : calm_ramp(std::min(t, kPart), kPart) + std::clamp(t - kPart, 0.0f, kAll - 2 * kPart) + (t > kAll - kPart ? kPart / 2 - calm_ramp(std::max(kAll - t, 0.0f), kPart) : 0.0f)) / kCycle; };
        w.metres = [=](float t) { return 0.06f * std::sin(kPi * ramp(0, kAll, t)); };
        w.sits = [=](float t) { return 1 - 0.8f * ramp(0, 0.6f, t) * (1 - ramp(kAll - 0.4f, kAll + 0.4f, t)); };
        w.heading = [=](float t) { return sign * 90 * ramp(0.15f, kAll - 0.1f, t); };
        w.from = {0, 0.130f - kMiddle}, w.begins = 0, w.ends = kAll, w.settled = kAll + 0.5f;
        movement(sign > 0 ? "turn_left_90" : "turn_right_90", kAll + 0.5f, [&](float t) { return walk_pose(w, t); });
    }

    // ---- Sitting: always from the same pose to the same pose.
    Walk still{[](float) { return 0.0f; }, [](float t) { return -10 + 0.0f * t; }, [](float) { return 1.0f; }, nullptr, {0, 0.130f - kMiddle}, 0, 1e9f, 1e9f};
    const auto sitting = [&](float seconds_long, const std::function<void(float, Body&, std::array<Paw, 4>&)>& more) {
        return [=, &still](float t) {
            std::array<Paw, 4> paws;
            for (int leg = 0; leg < 4; ++leg) {
                const vec3 at = sitting_paw(leg);
                paws[static_cast<size_t>(leg)] = {vec3(0, 0, 0.130f) + at, 0, hind(leg) ? -62.0f : 0.0f, 0};
            }
            Body b = body_at(still, 0);
            const float whole_time = saturate(std::min(t, seconds_long - t) / 0.6f), inside = whole_time * whole_time * (3 - 2 * whole_time);
            const float breath = std::sin(2 * kPi * t / 2.4f) * inside;
            b.rise[1] += 0.6f * breath, b.rise[2] += 0.4f * breath;
            // The tip of the tail, now and then.
            const float flick = inside * std::pow(std::max(std::sin(2 * kPi * t / 4.1f - 0.6f), 0.0f), 3.0f);
            for (size_t i = 5; i < 8; ++i) b.tail[i] += static_cast<float>(i - 4) * vec2(-16 * flick * std::sin(2 * kPi * t * 1.1f), 9 * flick);
            more(t, b, paws);
            return pose_of(b, paws);
        };
    };
    const auto glance = [](float t, float from, float to, float there, float back) { return ramp(from, from + there, t) * (1 - ramp(to, to + back, t)); };
    movement("sit_still", 8.2f, sitting(8.2f, [&](float t, Body& b, auto&) { b.look.x += 10 * glance(t, 2.2f, 5.6f, 0.5f, 0.6f), b.look.y -= 5 * glance(t, 2.2f, 5.6f, 0.5f, 0.6f); }));
    movement("sit_look", 9.0f, sitting(9.0f, [&](float t, Body& b, auto&) {
        const float left = glance(t, 0.7f, 3.0f, 0.35f, 0.5f), right = glance(t, 3.5f, 6.0f, 0.4f, 0.6f), up = glance(t, 6.7f, 7.8f, 0.3f, 0.5f);
        b.look += vec3(62 * left - 55 * right + 12 * up, 4 * left - 8 * right + 26 * up, 9 * right - 5 * left);
        b.bend += 9 * left - 8 * right;
    }));
    // A forepaw is lifted to the mouth and licked.
    movement("sit_wash", 7.0f, sitting(7.0f, [&](float t, Body& b, std::array<Paw, 4>& paws) {
        const float up = glance(t, 0.4f, 5.6f, 0.7f, 0.8f), licks = up * ramp(1.0f, 1.3f, t) * (1 - ramp(5.2f, 5.5f, t)), beat = std::sin(2 * kPi * t * 1.9f);
        Paw& paw = paws[ForeRight];
        paw.at = glm::mix(paw.at, vec3(0.012f, 0.262f, -0.098f + 0.130f - 0.115f), up) + vec3(0, 0.006f * beat * licks, 0);
        paw.foot += up * 78, paw.toes += up * 58;
        b.look += vec3(-10 * up, (-34 + 7 * beat * licks) * up, 10 * up), b.neck -= 20 * up;
        b.rise[2] -= 5 * up, b.rise[3] -= 9 * up;
        b.roll += 2 * up;
    }));
}

bool write_yard(const fs::path& dir)
{
    ModelFile yard;
    yard.material({.name = "asphalt", .color = vec3(0.10f), .roughness = 0.8f});
    yard.material({.name = "pavement", .color = vec3(0.32f, 0.30f, 0.27f), .roughness = 0.7f});
    yard.material({.name = "wall", .color = {0.42f, 0.16f, 0.10f}, .roughness = 0.8f});
    yard.material({.name = "post", .color = {0.05f, 0.16f, 0.30f}, .roughness = 0.4f});
    const auto box = [](vec3 low, vec3 high) { return moved(rounded_box(high - low, 0.004f, {}), glm::translate(mat4(1), 0.5f * (low + high))); };
    yard.object("ground", {{"asphalt", box({-4, -0.1f, -4}, {4, 0, 4})}});
    yard.object("pavement", {{"pavement", box({1.5f, -0.05f, -4}, {4, 0.112f, 4})}});
    yard.object("wall", {{"wall", box({-4, 0, -4.2f}, {4, 1.6f, -4})}});
    yard.object("post", {{"post", box({-0.06f, 0, -2.06f}, {0.06f, 1.0f, -1.94f})}});
    std::error_code error;
    fs::create_directories(dir, error);
    return yard.write(dir, "yard", "make_cat");
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::printf("usage: make_cat <out> <yard>\n");
        return 2;
    }
    const fs::path out = argv[1];
    std::error_code error;
    fs::create_directories(out / "textures", error);
    paint_into(out / "textures");
    file.moves_from_the_start = true;

    // The strips of colour, and an eye with its slit.
    save_color("cat_coat.png", 256, 16, [](int x, int y) {
        const float t = (static_cast<float>(x) + 0.5f) / 256;
        if (y >= 8) return vec3(0.42f, 0.17f, 0.14f);
        const vec3 dark(0.013f, 0.011f, 0.009f), grey(0.270f, 0.215f, 0.155f), white(0.72f, 0.68f, 0.61f);
        return t < 0.5f ? glm::mix(dark, grey, t * 2) : glm::mix(grey, white, std::pow(t * 2 - 1, 1.3f));
    });
    save_color("cat_eye.png", 64, 64, [](int x, int y) {
        const vec2 p((static_cast<float>(x) + 0.5f) / 32 - 1, (static_cast<float>(y) + 0.5f) / 32 - 1);
        const float slit = ramp(0.36f, 0.24f, std::abs(p.x) / std::max(std::sqrt(std::max(1 - 1.5f * p.y * p.y, 0.0f)), 1e-3f));
        return glm::mix(glm::mix(vec3(0.42f, 0.34f, 0.045f), vec3(0.13f, 0.17f, 0.03f), glm::length(p)), vec3(0.004f), slit);
    });
    file.porosity["cat fur"] = 0.25f;
    file.material({.name = "cat fur", .roughness = 0.80f, .base = "cat_coat.png"});
    file.material({.name = "cat eye", .roughness = 0.08f, .base = "cat_eye.png", .sheltered = true});

    std::vector<Joint> joints;
    for (int b = 0; b < kBones; ++b) {
        const mat4 place = at(at_bone(b).x, at_bone(b).y, at_bone(b).z);
        nodes.push_back(file.pivot(bone_name(b), place, above(b) < 0 ? -1 : nodes[static_cast<size_t>(above(b))]));
        joints.push_back({nodes.back(), place});
    }
    const int skin = file.skin(joints);

    BentPart body{"cat fur", alley::grown(shape, {-0.10f, -0.012f, -0.30f}, {0.10f, 0.37f, 0.47f}, 0.0070f), {}}, eyes{"cat eye", {}, {}};
    set_normals(body.mesh);
    for (Vertex& v : body.mesh.vertices) v.uv = colour_at(v.position, v.normal), body.holds.push_back(holds(v.position));
    for (const float s : {-1.0f, 1.0f}) {
        MeshData eye = turned({{0, -0.0082f}, {0.0058f, -0.0058f}, {0.0082f, 0}, {0.0058f, 0.0058f}, {0, 0.0082f}}, 14, 1, 1, 0.1f);
        for (Vertex& v : eye.vertices) v.uv = vec2(v.position.x, -v.position.z) / 0.0165f + 0.5f;
        append(eyes.mesh, moved(eye, at(s * 0.0190f, 0.2915f, -0.2535f) * turn_y(-s * 22) * turn(-90, {1, 0, 0})));
    }
    set_normals(eyes.mesh);
    eyes.holds.assign(eyes.mesh.vertices.size(), {{Head, 0, 0, 0}, {1, 0, 0, 0}});
    std::printf("the cat: %zu triangles, %d joints\n", (body.mesh.indices.size() + eyes.mesh.indices.size()) / 3, kBones);
    file.bent_node("cat", file.bent_mesh("cat", {body, eyes}), skin);
    movements();
    return file.write(out, "cat", "make_cat") && paint_ok() && write_yard(argv[2]) ? 0 : 1;
}
