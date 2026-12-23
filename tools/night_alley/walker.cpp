// Somebody walks home through the lane, in night_alley_walker.gltf: a long
// raincoat, the hood up, one hand in the pocket, the other at the umbrella.
//
// Nothing is recorded from a person. The feet decide: each is put down where
// the way through the lane wants it, stays there, rolls over its ball and
// swings to its next place. The hips follow the way, the knees follow from hips
// and feet, and the coat is pushed out wherever a leg needs the room.
#include "walker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace alley {

using glm::mat3, glm::mat4, glm::quat, glm::vec2, glm::vec3;

namespace {

struct Pose {
    vec3 at[kBones];
    quat turn[kBones];                 // out of the pose above, seen from the world
};

quat about(vec3 axis, float degrees) { return glm::angleAxis(glm::radians(degrees), axis); }
const vec3 kUp(0, 1, 0), kRight(1, 0, 0), kAhead(0, 0, -1);
float hermite(float a, float slope_a, float b, float slope_b, float t) { const float t2 = t * t, t3 = t2 * t; return a * (2 * t3 - 3 * t2 + 1) + slope_a * (t3 - 2 * t2 + t) + b * (3 * t2 - 2 * t3) + slope_b * (t3 - t2); }
vec3 hermite(vec3 a, vec3 slope_a, vec3 b, vec3 slope_b, float t) { return {hermite(a.x, slope_a.x, b.x, slope_b.x, t), hermite(a.y, slope_a.y, b.y, slope_b.y, t), hermite(a.z, slope_a.z, b.z, slope_b.z, t)}; }

// ---- The way ----------------------------------------------------------------------
constexpr float kSpeed = 1.0f, kStepTime = 0.625f, kStride = 2 * kStepTime;   // m/s; seconds from one foot to the other, and to the same one again
constexpr float kWalk = 30;                                                   // seconds, 48 steps; as long as the flight in flight.txt
constexpr int kKeysToAStep = 12;

struct Way {
    std::vector<vec3> points;          // 1 cm apart
    float before = 3.25f;                // so many metres of it lie before the start
    vec3 place(float metres) const
    {
        const float i = std::clamp((metres + before) * 100, 0.0f, static_cast<float>(points.size() - 2)), whole = std::floor(i);
        return glm::mix(points[static_cast<size_t>(whole)], points[static_cast<size_t>(whole) + 1], i - whole);
    }
    float heading(float metres) const  // degrees around Y, 0 looks along -Z
    {
        const vec3 d = place(metres + 0.25f) - place(metres - 0.25f);
        return glm::degrees(std::atan2(-d.x, -d.z));
    }
};

const Way& way()
{
    static const Way w = [] {
        // From the fence, between bicycle and puddle, past the bar and the stairs, to the left into the cross street, past the cart.
        const std::vector<vec3> bends = curve({{-0.72f, 0, 8.6f}, {-0.72f, 0, 5.4f}, {-0.70f, 0, 3.0f}, {-0.50f, 0, 0.4f}, {-0.372f, 0, -2.6f}, {-0.372f, 0, -4.6f}, {-0.56f, 0, -9.2f}, {-1.20f, 0, -12.0f}, {-1.36f, 0, -14.0f}, {-1.50f, 0, -15.8f}, {-2.10f, 0, -17.0f}, {-3.5f, 0, -17.45f}, {-5.8f, 0, -17.5f}, {-10.8f, 0, -17.5f}}, 60);
        Way way;
        float left = 0;
        for (size_t i = 0; i + 1 < bends.size(); ++i) {
            const float length = glm::length(bends[i + 1] - bends[i]);
            for (; left < length; left += 0.01f) way.points.push_back(glm::mix(bends[i], bends[i + 1], left / length));
            left -= length;
        }
        return way;
    }();
    return w;
}

// ---- Feet -------------------------------------------------------------------------
struct FootPose {
    vec3 ankle;
    float heading, lift;               // degrees; lift: toes up, negative: heel up
    float toes;                        // the same for the toes
};
constexpr float kStance = 0.62f;       // of a stride a foot is on the ground

float when_put_down(int side, int count) { return (2 * static_cast<float>(count) + static_cast<float>(side)) * kStepTime; }   // side: 0 left, 1 right

// book-begin: on-the-ground
// On the ground: first on the heel, then flat, then on the ball. What touches does not slide.
FootPose standing(int side, int count, float phase)
{
    const float metres = when_put_down(side, count) * kSpeed + 0.29f, s = side ? 1.0f : -1.0f;
    const float heading = way().heading(metres) - s * 5;
    const quat flat = about(kUp, heading);
    const vec3 ankle = way().place(metres) + about(kUp, way().heading(metres)) * (kRight * (s * 0.072f)) + vec3(0, 0.085f, 0);
    const float strike = 15 * (1 - smooth(-0.03f, 0.10f, phase)), off = std::pow(std::clamp((phase - 0.34f) / (kStance - 0.34f), 0.0f, 1.0f), 1.8f) * 44;
    const vec3 touches = off > 0 ? kRest[LeftToes].at - kRest[LeftFoot].at : kHeel;
    const float lift = strike - off;
    return {ankle + flat * (touches - about(kRight, lift) * touches), heading, lift, std::max(lift, 0.0f)};
}
// book-end: on-the-ground

FootPose foot_at(int side, float time)
{
    const int count = static_cast<int>(std::floor((time - when_put_down(side, 0)) / kStride));
    const float phase = (time - when_put_down(side, count)) / kStride;
    if (phase <= kStance) return standing(side, count, phase);
    // Through the air: leaves and arrives with the speed the ground wants.
    constexpr float d = 0.004f, air = 1 - kStance;
    const FootPose a0 = standing(side, count, kStance - d), a = standing(side, count, kStance), b = standing(side, count + 1, 0), b1 = standing(side, count + 1, d);
    const float t = (phase - kStance) / air, rate = air / d;
    FootPose p;
    p.ankle = hermite(a.ankle, (a.ankle - a0.ankle) * rate, b.ankle, (b1.ankle - b.ankle) * rate, t) + kUp * (0.032f * std::pow(std::sin(kPi * std::sqrt(t)), 2.0f));
    p.heading = glm::mix(a.heading, b.heading, smooth(0, 1, t));
    p.lift = hermite(a.lift, (a.lift - a0.lift) * rate * 0.5f, b.lift, (b1.lift - b.lift) * rate * 0.3f, t);
    // Toes point down no further than the ground lets them.
    const vec3 ball = kRest[LeftToes].at - kRest[LeftFoot].at;
    const float height = p.ankle.y + (about(kRight, p.lift) * ball).y, lowest = -glm::degrees(std::asin(std::clamp((height - 0.010f * smooth(0, 0.3f, t)) / 0.090f, 0.0f, 0.9f)));
    p.toes = std::max(p.lift * smooth(0, 0.35f, t), lowest);
    return p;
}

// ---- The body ----------------------------------------------------------------------
quat facing(vec3 along, vec3 towards)
{
    const vec3 x = glm::normalize(along), z = glm::normalize(glm::cross(x, towards));
    return glm::quat_cast(mat3(x, glm::cross(z, x), z));
}

// book-begin: reach
// Two bones from where the first begins to `goal`; what is between them, knee or elbow, points `towards`.
void reach(Pose& p, Bone upper, Bone lower, vec3 end, vec3 goal, vec3 towards, vec3 towards_at_rest)
{
    const vec3 a = kRest[lower].at - kRest[upper].at, b = end - kRest[lower].at;
    const float la = glm::length(a), lb = glm::length(b);
    vec3 d = goal - p.at[upper];
    const float span = std::clamp(glm::length(d), std::abs(la - lb) + 0.001f, la + lb - 0.0005f);
    d = glm::normalize(d);
    const vec3 out = glm::normalize(towards - d * glm::dot(towards, d));
    const float c = (la * la + span * span - lb * lb) / (2 * la * span);
    const vec3 middle = p.at[upper] + (d * c + out * std::sqrt(std::max(1 - c * c, 0.0f))) * la;
    p.at[lower] = middle;
    p.turn[upper] = facing(middle - p.at[upper], towards) * glm::inverse(facing(a, towards_at_rest));
    p.turn[lower] = facing(p.at[upper] + d * span - middle, towards) * glm::inverse(facing(b, towards_at_rest));
}
// book-end: reach

// Where it swings to: legs need room before and behind, hardly beside.
vec3 corner_way(int corner) { return glm::normalize(vec3(corner % 2 ? 0.35f : -0.35f, 0, corner / 2 ? 1 : -1)); }

Pose body_at(float time)   // without the coat
{
    Pose p;
    const float metres = time * kSpeed, stride = (time / kStride) * 2 * kPi, middle = stride - 0.31f * 2 * kPi;   // 0 when the left foot carries
    const quat ahead = about(kUp, way().heading(metres));
    const vec3 across = ahead * kRight, front = ahead * kAhead;
    p.at[Hips] = way().place(metres) + across * (-0.020f * std::cos(middle)) + kUp * (0.873f + 0.013f * std::cos(2 * middle));
    p.turn[Hips] = ahead * about(kUp, -5 * std::cos(stride)) * about(kAhead, 2.2f * std::cos(middle)) * about(kRight, -2);
    p.turn[Chest] = ahead * about(kUp, 3.5f * std::cos(stride)) * about(kAhead, -1.2f * std::cos(middle)) * about(kRight, -5);
    p.turn[Spine] = glm::slerp(p.turn[Hips], p.turn[Chest], 0.5f);
    // Passing the bar, a look at who is there.
    const float look = 34 * smooth(5.6f, 6.6f, time) * (1 - smooth(8.6f, 9.8f, time));
    p.turn[Head] = ahead * about(kUp, look) * about(kRight, -7);
    const auto follow = [&](Bone b) { const int above = kRest[b].above; p.at[b] = p.at[above] + p.turn[above] * (kRest[b].at - kRest[above].at); };
    for (Bone b : {Spine, Chest, Head, RightArm, LeftArm, LeftThigh, RightThigh}) follow(b);

    const quat steady = ahead * about(kUp, 1.5f * std::cos(stride)) * about(kRight, -5);
    const vec3 elbow_right(0.55f, -0.5f, 0.7f), elbow_left(-0.75f, 0, 0.7f);
    reach(p, RightArm, RightHand, kGrip, p.at[Chest] + steady * (kGrip - kRest[Chest].at) + kUp * (-0.004f * std::cos(2 * middle)), steady * elbow_right, elbow_right);
    reach(p, LeftArm, LeftHand, kPocket, p.at[Hips] + p.turn[Hips] * (kPocket - kRest[Hips].at), p.turn[Chest] * elbow_left, elbow_left);
    for (int side = 0; side < 2; ++side) {
        const Bone thigh = side ? RightThigh : LeftThigh, shin = side ? RightShin : LeftShin, foot = side ? RightFoot : LeftFoot, toes = side ? RightToes : LeftToes;
        const FootPose f = foot_at(side, time);
        reach(p, thigh, shin, kRest[foot].at, f.ankle, front + across * (side ? 0.08f : -0.08f), kAhead);
        p.turn[foot] = about(kUp, f.heading) * about(kRight, f.lift);
        p.turn[toes] = about(kUp, f.heading) * about(kRight, f.toes);
        follow(foot), follow(toes);
    }
    return p;
}

using Corners = std::array<float, 4>;   // degrees the four corners of the coat swing out

// book-begin: coat-room
// How far the corners must swing out so that no leg shows through: the upper
// ones for thighs and knees, or, if `upper` is given, the lower ones for the rest.
Corners room_needed(const Pose& p, const Corners* upper)
{
    Corners need{};
    const auto ask = [&](vec3 at, float radius) {
        const vec3 q = glm::inverse(p.turn[Hips]) * (at - p.at[Hips]) + kRest[Hips].at;   // where that is on the coat at rest
        const float waist = kRest[CoatFrontLeft].at.y, knee = kRest[HemFrontLeft].at.y, away = std::hypot(q.x, q.z);
        if (q.y < kHem - 0.04f || q.y > waist - 0.1f || away < 0.02f || (upper ? q.y > knee - 0.06f : q.y < knee - 0.10f)) return;
        const vec2 d = vec2(q.x, q.z) / away, size = coat_size(q.y);
        for (int c = 0; c < 4; ++c) {
            const float share = corner_share(c, d) * loose_coat(q.y) * std::max(glm::dot(corner_way(c), vec3(d.x, 0, d.y)), 0.0f);
            if (share < 0.3f) continue;
            float push = (away + radius - 1 / glm::length(d / size)) / share, length = waist - q.y;
            if (upper) push -= (waist - knee) * std::tan(glm::radians((*upper)[static_cast<size_t>(c)])), length = knee - q.y;
            need[static_cast<size_t>(c)] = std::max(need[static_cast<size_t>(c)], glm::degrees(std::atan(push / length)));
        }
    };
    for (int side = 0; side < 2; ++side) {
        const Bone thigh = side ? RightThigh : LeftThigh, shin = side ? RightShin : LeftShin, foot = side ? RightFoot : LeftFoot;
        for (float t : {0.6f, 0.8f, 1.0f}) ask(glm::mix(p.at[thigh], p.at[shin], t), 0.078f);
        for (float t : {0.15f, 0.3f, 0.45f, 0.6f, 0.8f, 1.0f}) ask(glm::mix(p.at[shin], p.at[foot], t), 0.088f);
        ask(p.at[foot] + p.turn[foot] * vec3(0, -0.05f, 0.05f), 0.060f);
    }
    for (size_t c = 0; c < 4; c += 2) {   // the coat is buttoned: one corner pulls the other along
        const float most = std::max(need[c], need[c + 1]);
        need[c] = std::max(need[c], 0.70f * most), need[c + 1] = std::max(need[c + 1], 0.70f * most);
    }
    return need;
}
// book-end: coat-room

struct Swing {
    Corners upper, lower;
};
constexpr int kSwingRate = 32, kSwingExtra = 64;   // to a step; before the start and after the end

// Cloth gives way before the leg arrives and falls back slowly.
void soften(std::vector<Swing>& swing, Corners Swing::*part)
{
    const std::vector<Swing> need = swing;
    const int count = static_cast<int>(swing.size());
    constexpr int soft = 5;
    for (size_t c = 0; c < 4; ++c) {
        const auto held = [&](int i) {   // the largest need nearby, less by 90 degrees per second before and 45 after
            float most = 0;
            for (int k = -24; k <= 40; ++k) {
                const int away = std::max(std::abs(k) - soft, 0);
                most = std::max(most, (need[static_cast<size_t>(std::clamp(i - k, 0, count - 1))].*part)[c] - static_cast<float>(away) * kStepTime / kSwingRate * (k > 0 ? 45.0f : 90.0f));
            }
            return most;
        };
        for (int i = 0; i < count; ++i) {
            float sum = 0;
            for (int k = -soft; k <= soft; ++k) sum += held(i + k);
            (swing[static_cast<size_t>(i)].*part)[c] = sum / (2 * soft + 1);
        }
    }
}

const std::vector<Swing>& coat_swing()
{
    static const std::vector<Swing> swing = [] {
        std::vector<Swing> out(static_cast<size_t>(kWalk / kStepTime) * kSwingRate + 2 * kSwingExtra);
        const auto pose = [](size_t i) { return body_at(static_cast<float>(static_cast<int>(i) - kSwingExtra) / kSwingRate * kStepTime); };
        for (size_t i = 0; i < out.size(); ++i) out[i].upper = room_needed(pose(i), nullptr);
        soften(out, &Swing::upper);
        for (size_t i = 0; i < out.size(); ++i) out[i].lower = room_needed(pose(i), &out[i].upper);
        soften(out, &Swing::lower);
        Swing most{};
        for (const Swing& s : out) for (size_t c = 0; c < 4; ++c) most.upper[c] = std::max(most.upper[c], s.upper[c]), most.lower[c] = std::max(most.lower[c], s.lower[c]);
        std::printf("the coat swings out by at most %.1f %.1f %.1f %.1f degrees, below the knees %.1f %.1f %.1f %.1f\n", most.upper[0], most.upper[1], most.upper[2], most.upper[3], most.lower[0], most.lower[1], most.lower[2], most.lower[3]);
        return out;
    }();
    return swing;
}

Pose pose_at(float time)
{
    Pose p = body_at(time);
    const auto& swing = coat_swing();
    const float i = std::clamp(time / kStepTime * kSwingRate + kSwingExtra, 0.0f, static_cast<float>(swing.size() - 2)), whole = std::floor(i);
    const Swing &a = swing[static_cast<size_t>(whole)], &b = swing[static_cast<size_t>(whole) + 1];
    for (int c = 0; c < 4; ++c) {
        const int coat = CoatFrontLeft + c, hem = HemFrontLeft + c;
        const vec3 axis = glm::cross(-kUp, corner_way(c));
        const auto degrees = [&](const Corners& from, const Corners& to) { return glm::mix(from[static_cast<size_t>(c)], to[static_cast<size_t>(c)], i - whole); };
        p.at[coat] = p.at[Hips] + p.turn[Hips] * (kRest[static_cast<size_t>(coat)].at - kRest[Hips].at);
        p.turn[coat] = p.turn[Hips] * about(axis, degrees(a.upper, b.upper));
        p.at[hem] = p.at[coat] + p.turn[coat] * (kRest[static_cast<size_t>(hem)].at - kRest[static_cast<size_t>(coat)].at);
        p.turn[hem] = p.turn[Hips] * about(axis, degrees(a.lower, b.lower));
    }
    return p;
}

// ---- Shapes ----------------------------------------------------------------------

}   // namespace

vec3 way_place(float metres) { return way().place(metres); }
float way_heading(float metres) { return way().heading(metres); }

float boot(vec3 p, float top)
{
    float d = capsule(p, {0, top, 0.010f}, {0, 0.02f, 0.008f}, 0.064f, 0.050f);
    d = std::max(d, p.y - top);
    d = both(d, egg(p, {0, -0.045f, 0.028f}, {0.040f, 0.052f, 0.044f}), 0.03f);
    d = both(d, capsule(p, {0, -0.035f, -0.01f}, {0, -0.052f, -0.135f}, 0.046f, 0.041f), 0.03f);
    d = both(d, egg(p, {0, -0.055f, -0.150f}, {0.045f, 0.040f, 0.062f}), 0.02f);
    return std::max(d, -0.085f - p.y);
}

void walker()
{
    file.next_file("_walker");
    file.material({.name = "raincoat", .color = vec3(0.60f, 0.33f, 0.040f) / kCoatTone, .base = "coat_base.jpg", .normal = "coat_normal.jpg", .orm = "coat_orm.jpg", .both_sides = true});
    file.material({.name = "boots", .color = vec3(0.050f, 0.095f, 0.080f), .roughness = 0.20f});
    file.material({.name = "face", .color = vec3(0.34f, 0.175f, 0.105f), .roughness = 0.5f});
    file.material({.name = "trousers", .color = vec3(0.030f, 0.032f, 0.042f), .roughness = 0.8f});

    // Keys: twelve to a step. With eight, what hips, knees and ankles are off between keys added up to 5 mm in the soles.
    std::vector<float> times;
    for (int i = 0; i <= static_cast<int>(kWalk / kStepTime) * kKeysToAStep; ++i) times.push_back(static_cast<float>(i) * kStepTime / kKeysToAStep);
    const Pose first = pose_at(0);
    std::vector<int> nodes;
    std::vector<Turning> turnings;
    std::vector<Shifting> shifts;
    const auto place = [](vec3 p, quat q) { return glm::translate(mat4(1), p) * glm::mat4_cast(q); };
    const auto turning = [&](int node, const std::function<quat(float)>& turn) {
        Turning t{node, {}, {}};
        for (const float time : times) {
            constexpr float d = 0.004f;
            quat q = turn(time), before = turn(time - d), after = turn(time + d);
            if (!t.values.empty() && glm::dot(q, t.values.back()) < 0) q = -q;
            if (glm::dot(before, q) < 0) before = -before;
            if (glm::dot(after, q) < 0) after = -after;
            t.values.push_back(q), t.slopes.push_back((after - before) / (2 * d));
        }
        turnings.push_back(t);
    };
    for (int b = 0; b < kBones; ++b) {
        const int above = kRest[static_cast<size_t>(b)].above;
        nodes.push_back(file.pivot(kRest[static_cast<size_t>(b)].name, place(first.at[b], first.turn[b]), above < 0 ? -1 : nodes[static_cast<size_t>(above)]));
        turning(nodes.back(), [=](float time) { const Pose p = pose_at(time); return above < 0 ? p.turn[b] : glm::inverse(p.turn[above]) * p.turn[b]; });
    }
    Shifting hips{nodes[Hips], {}, {}};
    for (const float time : times) {
        constexpr float d = 0.004f;
        hips.values.push_back(body_at(time).at[Hips]);
        hips.slopes.push_back((body_at(time + d).at[Hips] - body_at(time - d).at[Hips]) / (2 * d));
    }
    shifts.push_back(hips);

    std::vector<Joint> joints;
    for (size_t b = 0; b < kBones; ++b) joints.push_back({nodes[b], glm::translate(mat4(1), kRest[b].at)});
    const int skeleton = file.skin(joints);
    Parts parts;
    put(parts, "raincoat", raincoat(), mat4(1), 85);
    for (float x : {-0.095f, 0.095f}) put(parts, "boots", turned({{0.013f, 0}, {0.013f, 0.004f, true}, {0.010f, 0.005f}, {0, 0.004f}}, 10, 1, 1, 1), at(x, 1.010f, coat_back(x, 1.010f) + 0.007f) * turn(90, {1, 0, 0}) * turn(x * -350, {0, 0, 1}));
    file.bent_node("raincoat", file.mesh("raincoat", parts, hold_coat), skeleton);

    parts.clear();
    for (float s : {-1.0f, 1.0f}) {
        const vec3 ankle(s * kLegApart, 0.085f, 0), knee(s * kLegApart, 0.485f, 0), hip(s * kLegApart, 0.86f, 0);
        put(parts, "boots", grown([&](vec3 p) { return boot(p); }, {-0.085f, -0.11f, -0.235f}, {0.085f, 0.26f, 0.095f}, 0.0215f), at(ankle.x, ankle.y, ankle.z), 80);
        put(parts, "trousers", tube({ankle + vec3(0, 0.17f, 0.008f), glm::mix(ankle, knee, 0.75f), knee - vec3(0, 0.03f, 0), knee + vec3(0, 0.03f, 0), glm::mix(knee, hip, 0.3f), glm::mix(knee, hip, 0.7f), hip}, [](float t) { return glm::mix(0.052f, 0.072f, t); }, 10, false));
    }
    file.bent_node("legs", file.mesh("legs", parts, [](vec3 p) {
        const int side = p.x > 0 ? RightThigh - LeftThigh : 0;
        Hold h;
        if (p.y > 0.34f) {
            const float t = smooth(0.42f, 0.55f, p.y);
            h.joints = {LeftShin + side, LeftThigh + side, 0, 0}, h.weights = {1 - t, t, 0, 0};
        } else {
            const float foot = smooth(0.17f, 0.085f, p.y), toes = foot * smooth(-0.105f, -0.145f, p.z);
            h.joints = {LeftShin + side, LeftFoot + side, LeftToes + side, 0}, h.weights = {1 - foot, foot - toes, toes, 0};
        }
        return h;
    }), skeleton);

    // A face in the shadow of the hood, the lower half behind a scarf.
    parts.clear();
    put(parts, "face", grown([](vec3 p) {
        const vec3 q(std::abs(p.x), p.y, p.z);
        float d = both(egg(q, {0, 1.580f, -0.020f}, {0.074f, 0.105f, 0.086f}), capsule(q, {0, 1.600f, -0.096f}, {0, 1.562f, -0.113f}, 0.010f, 0.013f), 0.03f);
        d = std::max(d, -both(1.0f, egg(q, {0.031f, 1.592f, -0.108f}, {0.020f, 0.012f, 0.014f}), 0.01f));
        return std::max({d, p.z + 0.035f, 1.525f - p.y});   // the rest nobody can see
    }, {-0.10f, 1.49f, -0.15f}, {0.10f, 1.71f, 0.00f}, 0.0150f), mat4(1), 85);
    put(parts, "cloth cream", grown([](vec3 p) {
        const float around = std::atan2(p.x, -p.z);
        return both(egg(p, {0, 1.510f, -0.052f}, {0.079f, 0.046f, 0.080f}), egg(p, {0.01f, 1.462f, -0.060f}, {0.086f, 0.036f, 0.080f}), 0.012f) + 0.003f * std::sin(p.y * 210 + 2 * std::sin(around * 2));
    }, {-0.12f, 1.40f, -0.17f}, {0.12f, 1.58f, 0.06f}, 0.0200f), mat4(1), 85);
    file.bent_node("head", file.mesh("head", parts, [](vec3) { Hold h; h.joints[0] = Head; return h; }), skeleton);

    // The umbrella stays nearly upright, whatever the arm does.
    const vec3 stick = glm::normalize(vec3(-0.055f, 0.745f, 0.125f));
    const quat leaning(kUp, stick);
    const auto umbrella = [=](float time) {
        const float stride = time / kStride * 2 * kPi;
        return about(kUp, way().heading(time * kSpeed)) * about(kRight, 1.1f * std::sin(2 * stride + 0.5f) + 1.2f * std::sin(time * 2 * kPi / 7.5f)) * about(kAhead, 1.3f * std::sin(stride + 0.8f)) * leaning;
    };
    const vec3 grip = first.at[RightHand] + first.turn[RightHand] * (kGrip - kRest[RightHand].at);
    const int hand = file.pivot("grip", place(grip, umbrella(0)), nodes[RightHand]);
    turning(hand, [=](float time) { return glm::inverse(pose_at(time).turn[RightHand]) * umbrella(time); });
    file.node("umbrella", open_umbrellas[4], place(grip, umbrella(0)) * at(0, 0.735f, 0), hand);
    parts.clear();
    put(parts, "soot", grown([](vec3 p) { return both(egg(p, {0.004f, 0, 0.004f}, {0.038f, 0.044f, 0.036f}), capsule(p, {0.02f, -0.012f, 0.018f}, {0.060f, -0.030f, 0.055f}, 0.030f, 0.030f), 0.02f); }, {-0.08f, -0.10f, -0.08f}, {0.13f, 0.08f, 0.13f}, 0.017f), mat4(1), 85);
    file.node("glove", file.mesh("glove", parts), place(grip, umbrella(0)), hand);
    file.animation("walk", times, turnings, shifts);
}

}   // namespace alley
