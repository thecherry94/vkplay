#include "base/glances.h"

#include "base/model_data.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

using glm::quat, glm::vec2, glm::vec3;

namespace {

constexpr double kLeap = 1.0;              // seconds: if the clock jumps further than that, or back, everybody begins anew
constexpr vec3 kUp(0, 1, 0), kRight(1, 0, 0), kAhead(0, 0, -1);

float ease(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * x * (10 + x * (6 * x - 15)); }     // begins and ends without a jerk
// An eye jumps: the further, the longer it takes; 30 degrees in a tenth of a second (Collewijn 1988).
float jump_takes(float degrees) { return 0.023f + 0.0027f * degrees; }

// Degrees to the left, and up.
vec2 direction(vec3 way) { return glm::degrees(vec2(std::atan2(-way.x, -way.z), std::atan2(way.y, std::hypot(way.x, way.z)))); }
quat turn(vec2 to) { return glm::angleAxis(glm::radians(to.x), kUp) * glm::angleAxis(glm::radians(to.y), kRight); }

vec3 place(const glm::mat4& world) { return world[3]; }
// How a joint has turned since the body was made. Not everybody is equally tall, so its axes may have any length.
quat turned(const glm::mat4& world, quat made)
{
    const glm::mat3 axes(glm::normalize(vec3(world[0])), glm::normalize(vec3(world[1])), glm::normalize(vec3(world[2])));
    return glm::normalize(glm::quat_cast(axes) * made);
}
void turn_around(vec3 centre, quat by, glm::mat4& world)
{
    const vec3 at = centre + by * (place(world) - centre);
    world = glm::mat4_cast(by) * world;
    world[3] = glm::vec4(at, 1);
}

// Somewhere between the two; always the same for this look of this face.
float by_chance(std::array<float, 2> between, size_t face, uint32_t look)
{
    uint32_t x = static_cast<uint32_t>(face) * 0x9e3779b9u + look * 0x85ebca6bu + static_cast<uint32_t>(between[1] * 1000);
    x = (x ^ (x >> 15)) * 0x2c1b3c6du;
    x = (x ^ (x >> 12)) * 0x297a2d39u;
    x ^= x >> 15;
    return glm::mix(between[0], between[1], static_cast<float>(x >> 8) / 16777216.0f);
}

// book-begin: notice
// Whether a look begins now, goes on or ends. `at`: the visitor, seen from the face as it would be without them.
void notice(Glance& glance, size_t face, double time, vec3 at, uint32_t mistake)
{
    const vec2 to = glm::abs(direction(at));
    const float away = glm::length(at);
    // Behind the back left becomes right, and a head that is still on its way back to the front would jump from the one side to the other.
    glance.gone = glance.gone || to.x > 120;
    if (!glance.gone) glance.at = at;
    if (time < glance.until) {
        if ((away > kLosesSight || to.x > kLosesWithin) && mistake != kBreakNeverLetsGo) glance.until = time;      // nobody looks over the shoulder
        return;
    }
    if (!(away < kNotices && to.x < kNoticesWithin && to.y < kNoticesAbove)) {
        glance.next = std::max(glance.next, time + by_chance(kNeedsToNotice, face, glance.looks));
    } else if (time >= glance.next) {
        ++glance.looks;
        glance.from = time, glance.at = at, glance.gone = false;
        glance.until = time + by_chance(kLooksFor, face, glance.looks);
        glance.next = glance.until + by_chance(kLeavesAlone, face, glance.looks);
    }
}
// book-end: notice

// book-begin: look
// Turns head, eyes and lids of one face. Each has a share between 0, as recorded, and 1, at the visitor.
void look(const Face& face, const Glance& glance, double time, std::vector<glm::mat4>& worlds, uint32_t mistake)
{
    const auto since = [&](double moment) { return static_cast<float>(time - moment); };
    const auto share = [&](float waits, float takes) { return ease((since(glance.from) - waits) / takes) * (1 - ease((since(glance.until) - waits) / takes)); };
    const quat before = turned(worlds[face.head], face.made);
    const vec3 visitor = 0.5f * (place(worlds[face.eyes[0].ball]) + place(worlds[face.eyes[1].ball])) + before * glance.at;

    // The head goes a part of the way, and everything on it with it. It comes to its limits gently: if it stopped there, that would be a jerk.
    const vec2 limits(kHeadTurns, kHeadNods);
    const quat head = before * turn(limits * glm::tanh(kHeadShare * direction(glance.at) / limits) * (mistake == kBreakHeadAtOnce ? share(0, 0.06f) : share(kHeadWaits, kHeadTakes)));
    const vec3 neck = place(worlds[face.head]);
    for (uint32_t i = face.head; i < face.end; ++i) if (face.on_head[i - face.head]) turn_around(neck, head * glm::inverse(before), worlds[i]);

    // The eyes make up for the rest, while the head is on its way there and also on its way back: first they rest on the visitor, and then on
    // whatever they would be looking at without them.
    for (size_t e = 0; e < 2; ++e) {
        const Face::Eye& eye = face.eyes[e];
        const vec3 centre = place(worlds[eye.ball]);
        const vec2 recorded = eye_direction(face, e, worlds);
        const auto within = [](vec2 to) { return to * std::min(1.0f, kEyesTurn / std::max(glm::length(to), 1e-6f)); };
        const vec2 wanted = within(direction(glm::inverse(head) * (visitor - centre))), own = within(direction(glm::inverse(head) * before * turn(recorded) * kAhead));
        const vec2 now = glm::mix(own, wanted, share(0, jump_takes(glm::distance(own, wanted))));
        turn_around(centre, head * turn(now) * glm::inverse(head * turn(recorded)), worlds[eye.ball]);
        if (mistake == kBreakLidsStay) continue;
        // Lids slide over the ball with it: the upper one nearly as far, unless it is closed at this moment.
        const float open = std::min(glm::distance(place(worlds[eye.upper]), place(worlds[eye.lower])) / (eye.open * glm::length(vec3(worlds[face.head][0]))), 1.0f);
        const auto slide = [&](float follows) { return head * glm::angleAxis(glm::radians((now.y - recorded.y) * follows), kRight) * glm::inverse(head); };
        turn_around(centre, slide(glm::mix(kLowerLidFollows, kLidFollows, open)), worlds[eye.upper]);
        turn_around(centre, slide(kLowerLidFollows), worlds[eye.lower]);
    }
}
// book-end: look

}   // namespace

vec2 eye_direction(const Face& face, size_t eye, const std::vector<glm::mat4>& worlds)
{
    return direction(glm::inverse(turned(worlds[face.head], face.made)) * turned(worlds[face.eyes[eye].ball], face.eyes[eye].made) * kAhead);
}

Glances glances_find(const ModelData& data)
{
    Glances glances;
    const AnimationData& a = data.animation;
    if (a.names.size() != a.nodes.size()) return glances;
    for (const SkinData& skin : data.skins) {
        // The node of this name, how it stood when the body was made, and where. False: this body has none.
        const auto joint = [&](std::string_view name, uint32_t& node, quat& made, vec3& at) {
            for (size_t i = 0; i < skin.joints.size(); ++i) {
                if (a.names[skin.joints[i]] != name) continue;
                node = skin.joints[i], made = glm::normalize(glm::quat_cast(glm::mat3(skin.inverse_bind[i]))), at = place(glm::inverse(skin.inverse_bind[i]));
                return true;
            }
            return false;
        };
        Face face;
        quat unused;
        vec3 at, upper, lower;
        bool whole = joint("Head", face.head, face.made, at);
        for (size_t e = 0; e < 2; ++e) {
            const std::string side = e == 0 ? "L" : "R";
            Face::Eye& eye = face.eyes[e];
            whole = whole && joint(side + "Eye", eye.ball, eye.made, at) && joint(side + "EyeBlinkTop", eye.upper, unused, upper) && joint(side + "EyeBlinkBottom", eye.lower, unused, lower);
            eye.open = whole ? glm::distance(upper, lower) : 0.0f;
        }
        if (!whole || !(std::min(face.eyes[0].open, face.eyes[1].open) > 1e-4f)) continue;
        face.end = face.head + 1;
        face.on_head = {true};
        for (uint32_t i = face.head + 1; i < a.nodes.size(); ++i) {
            const uint32_t above = a.nodes[i].parent;
            face.on_head.push_back(above != kNoNode && above >= face.head && face.on_head[above - face.head]);
            if (face.on_head.back()) face.end = i + 1;
        }
        face.on_head.resize(face.end - face.head);
        glances.faces.push_back(std::move(face));
    }
    glances.each.resize(glances.faces.size());
    return glances;
}

void glances_step(Glances& glances, double time, vec3 visitor, std::vector<glm::mat4>& worlds, uint32_t mistake)
{
    if (!std::isfinite(time) || !std::isfinite(visitor.x + visitor.y + visitor.z)) return;
    const bool held = time == glances.clock, leaps = !held && !(time > glances.clock && time - glances.clock < kLeap);
    glances.clock = time;
    for (size_t i = 0; i < glances.faces.size(); ++i) {
        const Face& face = glances.faces[i];
        Glance& glance = glances.each[i];
        if (leaps) glance = {.next = time + by_chance(kNeedsToNotice, i, 0)};
        const vec3 between = 0.5f * (place(worlds[face.eyes[0].ball]) + place(worlds[face.eyes[1].ball]));
        const bool looks = time < glance.until + kHeadWaits + kHeadTakes;
        if (!looks && glm::distance(between, visitor) > kLosesSight) {       // nearly everybody, nearly always
            glance.next = std::max(glance.next, time + by_chance(kNeedsToNotice, i, glance.looks));
            continue;
        }
        const vec3 at = glm::inverse(turned(worlds[face.head], face.made)) * (visitor - between);
        if (!held) notice(glance, i, time, at, mistake);
        else if (mistake == kBreakLooksOnHeldClock) glance.at = at;
        if (time < glance.until + kHeadWaits + kHeadTakes) look(face, glance, time, worlds, mistake);
    }
}
