#include "base/walker.h"

#include <algorithm>
#include <cmath>

using glm::vec2;
using glm::vec3;

namespace {

constexpr float kTick = 1.0f / 120;            // seconds: longer frames are taken in several steps
constexpr float kGetsGoing = 0.09f;            // seconds until two thirds of a change of speed have happened,
constexpr float kInAir = 0.35f;                //   and without ground under the feet
constexpr float kGravity = 9.81f, kFastestFall = 25.0f;
constexpr float kFootRadius = 0.18f;           // ground so close to the middle carries him
constexpr float kRampRadius = 0.30f;           // and so much of it says how high he stands
constexpr float kPullUp = 0.55f;               // how far above his feet he gets a hold while he jumps
constexpr float kStepDown = 0.40f;             // ground lower than this is not reached by a step
constexpr float kSteepest = 0.9f;              // how much higher ground may be, on top of a step, per metre further away
constexpr float kFollows = 0.05f;              // seconds in which feet follow the ramp when he has learned that it is another one
constexpr float kSteepStairs = 1.3f;           // metres up per metre: the most that slows him down
constexpr float kEffort = 0.5f;                // how much a slope slows him down: by exp(-0.5) for one of 45 degrees
constexpr float kKnees = 10.0f;                // 1/s: how stiff they are
constexpr float kHardestLanding = 10.0f;       // m/s: more does not bend them any deeper
constexpr float kPushes = 1.5f;                // m/s: how quickly something that came too close moves him away
constexpr float kLate = 0.12f;                 // seconds by which a jump may come too late, or too early
constexpr float kLongestFall = 4.0f;           // seconds
constexpr float kReach = 1.3f, kDown = 3.0f, kUp = 1.8f;       // how long the rays are: outwards, below the feet, from the chest up
constexpr float kHeadRoom = 0.08f;             // above his head
constexpr float kKneels = 0.10f;               // seconds in which most of it is done
constexpr float kNothing = -1e9f;
constexpr size_t kOneDirection = kWalkerHeights.size() + 1 + kWalkerRings.size();      // rays

vec2 flat(vec3 v) { return {v.x, v.z}; }

vec2 direction(uint32_t k)
{
    const float angle = 6.2831853f * static_cast<float>(k) / static_cast<float>(kWalkerDirections);
    return {std::cos(angle), std::sin(angle)};
}

// Where the rays that go up begin: in the middle, and on three rings.
vec2 look_up(uint32_t k)
{
    if (k == 0) return vec2(0);
    if (k < 9) return direction((k - 1) * 4) * 0.24f;
    return k < 25 ? direction((k - 9) * 2) * 0.38f : direction((k - 25) * 2) * 0.65f;
}
// And which of them is the closest to ring i in direction k of those that go down.
uint32_t up_there(uint32_t k, size_t i)
{
    const float ring = kWalkerRings[i];
    if (ring < 0.10f) return 0;
    if (ring < 0.28f) return 1 + (k + 2) / 4 % 8;
    return (ring < 0.52f ? 9 : 25) + (k + 1) / 2 % 16;
}

// How much higher than his feet a thing may be for him to get onto it. In the air he can use his hands.
float lift(const Walker& w) { return w.stands ? kStepUp : kPullUp; }

// What is left to do of something that gets done by the same share in every second.
float left_after(float dt, float time) { return std::exp(-dt / time); }

// book-begin: ramp
// The ground for somebody who stands at `at`: not at a point, but a plane laid through what is around it. The edge of
// a kerb is then a ramp as long as his feet are apart, and stairs are one long ramp. The same at any frame rate,
// because nothing in it depends on time.
struct Footing {
    bool carries = false;       // false: nothing is there that his feet could stand on
    float height = 0;
    vec2 slope = {};            // metres up per metre along x and z
};
Footing footing_at(const Walker& w, vec2 at)
{
    const std::span<const Walker::Ground> ground = std::span(w.ground).first(w.ground_count);
    float highest = kNothing;
    for (const Walker::Ground& g : ground) {
        if (glm::dot(g.at - at, g.at - at) < kFootRadius * kFootRadius) highest = std::max(highest, g.height);
    }
    if (highest < w.feet.y - kStepDown) return {};
    // Whoever comes down lands on the highest thing, and what is lower than that by more than a step is not the same ground.
    const float lowest = w.stands ? kNothing : highest - kStepDown;
    float shares = 0, sum = 0;
    vec2 middle(0), risen(0);
    float xx = 1e-6f, zz = 1e-6f, xz = 0;
    for (const Walker::Ground& g : ground) {
        const vec2 off = g.at - at;
        const float away2 = glm::dot(off, off), closeness = 1 - away2 / (kRampRadius * kRampRadius);
        if (closeness <= 0 || g.height < lowest) continue;
        const float share = g.share * closeness * closeness, height = g.height - highest;
        shares += share, sum += share * height, middle += share * off, risen += share * height * off;
        xx += share * off.x * off.x, zz += share * off.y * off.y, xz += share * off.x * off.y;
    }
    Footing f = {.carries = true, .height = w.mistake == kBreakNoRamp || shares <= 0 ? highest : highest + sum / shares};
    if (shares <= 0) return f;
    // The plane of least squares.
    const vec2 r = risen - middle * (sum / shares);
    xx -= middle.x * middle.x / shares, zz -= middle.y * middle.y / shares, xz -= middle.x * middle.y / shares;
    if (const float det = xx * zz - xz * xz; det > 1e-3f * xx * zz) f.slope = vec2(r.x * zz - r.y * xz, r.y * xx - r.x * xz) / det;
    return f;
}
// book-end: ramp

// book-begin: walls
// How far something is inside his body, and which way is out.
float too_close(const Walker::Wall& wall, vec2 at, vec2& out)
{
    const float half2 = glm::dot(wall.half, wall.half);
    const float along = half2 > 0 ? std::clamp(glm::dot(at - wall.centre, wall.half) / half2, -1.0f, 1.0f) : 0.0f;
    const vec2 off = at - (wall.centre + wall.half * along);
    const float away = glm::length(off);
    if (away >= wall.radius || away < 1e-5f) return 0;
    out = off / away;
    return wall.radius - away;
}

// A wall that begins at a place, and goes on from there.
void reach(Walker::Wall& wall, vec2 way)
{
    wall.half = way * 0.5f;
    wall.centre += wall.half;
}

// The wall that he is deepest in, by how much, and which way is out.
float deepest(const Walker& w, std::span<const Walker::Wall> walls, vec2 at, vec2& out)
{
    float most = 0;
    vec2 way(0);
    for (const Walker::Wall& wall : walls) {
        if (wall.top < w.feet.y + lift(w)) continue;
        if (const float deep = too_close(wall, at, way); deep > most) most = deep, out = way;
    }
    return most;
}

// Whatever is closer than his body is wide pushes him away, and he keeps only the speed that does not go against it.
// That is sliding. The deepest first: it stands for the wall before him, the others for the same wall to his left and
// right, and once he is out of the first they are content. Several rounds, because one wall may push him towards the
// next. Walls come after things that move, so that nobody can push him into one.
void push_away(const Walker& w, vec2& at, vec2& velocity)
{
    const auto push = [&](std::span<const Walker::Wall> walls) {
        vec2 out(0);
        const float deep = deepest(w, walls, at, out);
        if (deep <= 0) return false;
        at += out * deep;
        const float against = glm::dot(velocity, out);
        if (against < 0) velocity = w.mistake == kBreakSticks ? vec2(0) : velocity - against * out;
        return true;
    };
    const auto walls = std::span(w.walls).first(w.wall_count), moving = std::span(w.moving).first(w.moving_count);
    const bool walls_first = w.mistake == kBreakWallsFirst;
    for (int round = 0; round < 6; ++round) {
        const bool first = push(walls_first ? walls : moving), last = push(walls_first ? moving : walls);
        if (!first && !last) return;
    }
}
// book-end: walls

}   // namespace

Walker walker_begin(const CameraPose& pose)
{
    Walker w;
    w.feet = pose.position - vec3(0, kEyeHeight, 0);
    return w;
}

// book-begin: ask
void walker_rays(const Walker& w, std::span<WorldRay, kWalkerRays> out)
{
    size_t n = 0;
    const auto ask = [&](vec3 from, vec3 towards, float length) { out[n++] = {.from = w.feet + from, .length = length, .direction = towards}; };
    for (uint32_t k = 0; k < kWalkerDirections; ++k) {
        const vec2 d = direction(k);
        for (float height : kWalkerHeights) ask({0, std::min(height, w.tall - 0.05f), 0}, {d.x, 0, d.y}, kReach);
        ask({0, w.edges[k] - w.feet.y, 0}, {d.x, 0, d.y}, w.edges[k] != 0 ? kReach : 0);
        for (float ring : kWalkerRings) ask({d.x * ring, w.tall, d.y * ring}, {0, -1, 0}, w.tall + kDown);
    }
    ask({0, w.tall, 0}, {0, -1, 0}, w.tall + kDown);
    for (uint32_t k = 0; k < kWalkerUp; ++k) {
        const vec2 d = look_up(k);
        ask({d.x, 1.0f, d.y}, {0, 1, 0}, kUp);
    }
}
// book-end: ask

// book-begin: learn
void walker_learn(Walker& w, std::span<const WorldRay, kWalkerRays> rays, std::span<const WorldHit> hits)
{
    if (hits.size() < kWalkerRays) return;
    if (!w.knows && w.waits) {
        // The first answer. Is there ground below the camera, so that he stands there, or kneels?
        const size_t middle = kWalkerRays - kWalkerUp - 1;
        const float eyes = w.feet.y + kEyeHeight, below = hits[middle].t < 0 ? kNothing : rays[middle].from.y - hits[middle].t;
        if (below > w.feet.y - kStepUp && below < eyes - 0.2f) {
            w.feet.y = below;
            w.eyes_off = eyes - below - kEyeHeight;
            w.stands = true;
        } else {
            w.waits = false;
        }
    }
    w.knows = true;
    w.wall_count = w.moving_count = w.ground_count = 0;

    // The rays start at his axis, where he was then.
    const vec2 then = flat(rays[0].from);
    const vec2 moved_on = w.mistake == kBreakAnswersAreDistances ? flat(w.feet) - then : vec2(0);
    const auto radius_at = [&](float height) { return height < w.feet.y + 0.6f ? kKneeRadius : kBodyRadius; };
    const auto add = [&](Walker::Walls& walls, uint32_t& count, vec2 at, float height, float top) { return &(walls[count++] = {at + moved_on, vec2(0), radius_at(height), top}); };

    // What is above him, and whether there is room for him on ground of that height.
    const size_t up = kWalkerRays - kWalkerUp;
    const auto ceiling = [&](uint32_t k) { return hits[up + k].t < 0 ? 1e9f : rays[up + k].from.y + hits[up + k].t; };
    const auto has_room = [&](uint32_t k, float height) { const float above = ceiling(k); return above > height + w.tall + kHeadRoom || above < height + 0.1f; };
    w.ceiling = 1e9f;
    for (uint32_t k = 0; k < 9; ++k) w.ceiling = std::min(w.ceiling, ceiling(k));

    size_t n = 0;
    for (uint32_t k = 0; k < kWalkerDirections; ++k) {
        const vec2 d = direction(k), beside = direction((k + 1) % kWalkerDirections);
        // Downwards, from the feet to the outside, from one place to the next. Whatever is higher by more than a leg is
        // lifted, or leaves no room for his head, is a wall, and what lies behind it does not matter. What is lower by more than a step is not the same
        // ground: at the edge of a roof there is no ramp. In the air he may come down on anything.
        n = k * kOneDirection + kWalkerHeights.size() + 1;
        std::array<float, kWalkerRings.size()> ground;       // that a step leads to
        ground.fill(kNothing);
        float last = w.feet.y, wall_height = 1e9f, wall_away = 1e9f;
        bool somebody = false;
        for (size_t i = 0; i < kWalkerRings.size(); ++i, ++n) {
            const WorldHit& hit = hits[n];
            const float from = rays[n].from.y, height = from - hit.t;
            // Nobody climbs onto somebody.
            if (hit.moving_t >= 0 && !somebody && from - hit.moving_t > w.feet.y + 0.12f && w.mistake != kBreakNoHeights) {
                add(w.moving, w.moving_count, flat(rays[n].from), from - hit.moving_t, 1e9f);
                somebody = true;
            }
            if (hit.t < 0 || wall_away < 1e9f) continue;
            // Ground behind a wall does not carry him. (Above what a ray outwards has met it is a step, not a wall.)
            bool behind = false;
            for (size_t j = 0; j <= kWalkerHeights.size(); ++j) {
                const WorldHit& before = hits[k * kOneDirection + j];
                behind = behind || (before.t >= 0 && before.t < kWalkerRings[i] && height < rays[k * kOneDirection + j].from.y);
            }
            if (behind) break;
            const bool too_high = height > std::max(last, w.feet.y) + lift(w) || height > w.feet.y + lift(w) + kSteepest * kWalkerRings[i];
            if (too_high || (height > w.feet.y + 0.02f && !has_room(up_there(k, i), height))) {
                wall_height = too_high ? height : 1e9f, wall_away = kWalkerRings[i];
                continue;
            }
            if (w.stands && height < last - kStepDown) continue;
            w.ground[w.ground_count++] = {flat(rays[n].from) + moved_on, height, kWalkerRings[i]};       // rays are the thinner the further away
            ground[i] = last = height;
        }

        // Outwards. Where this ray and the next one meet the same flat piece of wall, there is wall between them, too.
        n = k * kOneDirection;
        float edge = 1e9f;
        for (size_t i = 0; i <= kWalkerHeights.size(); ++i, ++n) {
            const WorldHit& hit = hits[n];
            const size_t next = (n + kOneDirection) % (kOneDirection * kWalkerDirections);
            const float height = rays[n].from.y;
            const bool level = height == rays[next].from.y;
            if (hit.moving_t >= 0) {
                Walker::Wall* wall = add(w.moving, w.moving_count, then + d * hit.moving_t, height, 1e9f);
                const vec2 way = beside * hits[next].moving_t - d * hit.moving_t;
                if (level && hits[next].moving_t >= 0 && glm::length(way) < 0.15f) reach(*wall, way);
            }
            if (hit.t < 0) continue;
            // The front of a step that he can take is no wall.
            const size_t ring = static_cast<size_t>(std::lower_bound(kWalkerRings.begin(), kWalkerRings.end(), hit.t) - kWalkerRings.begin());
            if (ring < kWalkerRings.size() && ground[ring] > height) continue;
            Walker::Wall* wall = add(w.walls, w.wall_count, then + d * hit.t, height, wall_height > height && hit.t < wall_away ? wall_height : 1e9f);
            const vec2 way = beside * hits[next].t - d * hit.t;
            const bool same = std::abs(glm::dot(way, flat(hit.normal))) < 0.01f && std::abs(glm::dot(way, flat(hits[next].normal))) < 0.01f;
            if (level && hits[next].t >= 0 && glm::length(way) < 0.30f && same) reach(*wall, way);
            if (i == kWalkerHeights.size()) edge = hit.t;
        }
        // The edge of what is too high is somewhere between the ray that fell onto it and the one before. Until a ray
        // has looked for it, it is as far away as he is now: he gets no closer, but is not pushed back either.
        const float looked_at = w.edges[k];
        w.edges[k] = 0;
        if (wall_away > 1 || w.mistake == kBreakNoHeights) continue;
        if (wall_height < 1e9f) w.edges[k] = wall_height - 0.015f;
        if (std::abs(looked_at - w.edges[k]) > 0.05f || edge > wall_away + 0.03f) {
            Walker::Wall* wall = add(w.walls, w.wall_count, then + d * wall_away, std::min(wall_height, w.feet.y + 1), wall_height);
            wall->radius = std::min(wall->radius, glm::distance(wall->centre, flat(w.feet)));
        }
    }
    n = kOneDirection * kWalkerDirections;
    if (const float height = rays[n].from.y - hits[n].t; hits[n].t >= 0 && height < w.feet.y + lift(w) && (!w.stands || height > w.feet.y - kStepDown)) w.ground[w.ground_count++] = {then + moved_on, height, 0.02f};
    ++n;
}
// book-end: learn

// book-begin: step
WalkerFate walker_step(Walker& w, const FlyInput& input, CameraPose& pose, float dt)
{
    turn_camera(pose, input);
    if (!w.knows) return WalkerFate::Fine;
    if (w.waits && input.move.x == 0 && input.move.z == 0 && !input.jump && !input.kneel) return WalkerFate::Fine;
    w.waits = false;

    // Where he wants to go: forward is where he looks, but never up or down.
    const float yaw = glm::radians(pose.yaw);
    const vec2 ahead = {-std::sin(yaw), -std::cos(yaw)}, right = {-ahead.y, ahead.x};
    vec2 wish = ahead * input.move.z + right * input.move.x;
    if (const float length = glm::length(wish); length > 1) wish /= length;
    wish *= input.kneel ? kWalkSpeed / 2 : input.fast ? kRunSpeed : kWalkSpeed;

    w.wants_jump = input.jump && !w.held_jump ? kLate : std::max(w.wants_jump - dt, 0.0f);
    w.held_jump = input.jump;

    const int ticks = w.mistake == kBreakPerFrame ? 1 : std::max(static_cast<int>(std::ceil(dt / kTick - 0.01f)), 1);
    const float h = dt / static_cast<float>(ticks);
    WalkerFate fate = WalkerFate::Fine;
    for (int tick = 0; tick < ticks; ++tick) {
        const vec2 before = flat(w.feet);
        vec2 velocity = flat(w.velocity);

        // Knees: a spring that comes to rest without swinging. Solved exactly, for any length of a step.
        const float pull = w.eyes_speed + kKnees * w.eyes_off, fades = std::exp(-kKnees * h);
        w.eyes_off = (w.eyes_off + pull * h) * fades;
        w.eyes_speed = (w.eyes_speed - kKnees * pull * h) * fades;
        // Kneeling, and getting up as far as there is room.
        const float wanted = input.kneel ? kKneelingHeight : std::clamp(w.ceiling - kHeadRoom - w.feet.y, kKneelingHeight, kBodyHeight);
        w.tall = wanted + (w.tall - wanted) * left_after(h, kKneels);

        // Along the ground. A slope makes the way longer, and uphill is work.
        vec2 target = wish;
        const Footing stood = w.stands ? footing_at(w, before) : Footing{};
        if (stood.carries && glm::length(wish) > 0) {
            const float slope = std::clamp(glm::dot(stood.slope, glm::normalize(wish)), -kSteepStairs, kSteepStairs);
            target *= std::exp(-kEffort * std::max(slope, 0.0f)) / std::sqrt(1 + slope * slope);
        }
        const float time = w.stands ? kGetsGoing : kInAir;
        const float left = w.mistake == kBreakPerFrame ? 0.8f : left_after(h, time);
        vec2 at = before + target * h + (velocity - target) * time * (1 - left);
        velocity = target + (velocity - target) * left;

        // Not through walls. Whoever is too close already is not thrown back but led away.
        const vec2 free = at;
        push_away(w, at, velocity);
        // Two walls that leave no room between them: no further, unless it gets better.
        const auto walls = std::span(w.walls).first(w.wall_count);
        vec2 unused(0);
        if (const float deep = deepest(w, walls, at, unused); deep > 0.02f && deep > deepest(w, walls, before, unused) && w.mistake != kBreakWallsFirst) at = before, velocity = vec2(0);
        const float most = glm::distance(free, before) + kPushes * h, much = glm::distance(at, free);
        if (much > most) at = free + (at - free) * (most / much);
        w.feet.x = at.x, w.feet.z = at.y;

        // Up and down.
        const bool may_jump = w.stands || (!w.jumped && w.in_air < kLate);
        if (w.wants_jump > 0 && may_jump) {
            w.velocity.y = kJumpSpeed;
            w.stands = false, w.jumped = true;
            w.wants_jump = 0, w.in_air = 0;
        }
        const Footing now = footing_at(w, at);
        if (w.stands && now.carries) {
            // He follows the ramp as he moves along it. Only what he has just learned about it takes a moment.
            const float off = stood.carries ? stood.height - w.feet.y : 0;
            w.feet.y = now.height - off * left_after(h, kFollows);
        } else if (w.stands) {
            w.stands = false, w.in_air = 0;
            w.velocity.y = 0;
        }
        if (!w.stands) {
            w.in_air += h;
            w.feet.y += w.velocity.y * h - 0.5f * kGravity * h * h;
            w.velocity.y = std::max(w.velocity.y - kGravity * h, -kFastestFall);
            if (w.feet.y + w.tall + kHeadRoom > w.ceiling && w.velocity.y > 0) w.velocity.y = 0;
            if (now.carries && w.velocity.y <= 0 && w.feet.y <= now.height) {
                // The feet stop, the eyes do not: they go on as fast as they came, until the knees have caught them.
                const bool stiff = w.mistake == kBreakStiffKnees;
                w.eyes_off = stiff ? 0 : w.eyes_off + w.feet.y - now.height;
                w.eyes_speed = stiff ? 0 : std::max(w.velocity.y, -kHardestLanding);
                w.feet.y = now.height;
                w.velocity.y = 0;
                w.stands = true, w.jumped = false;
                w.in_air = 0;
                w.ground_count = static_cast<uint32_t>(std::remove_if(w.ground.begin(), w.ground.begin() + w.ground_count, [&](const Walker::Ground& g) { return g.height < now.height - kStepDown; }) - w.ground.begin());
            }
        }
        w.velocity.x = velocity.x, w.velocity.z = velocity.y;

        // Where to put him if he falls out of the world: not the last place, which was its edge, but the one before.
        if (w.stands && (!w.has_stood || glm::distance(w.feet, w.safe[0]) > 1.0f)) {
            w.safe[1] = w.has_stood ? w.safe[0] : w.feet;
            w.safe[0] = w.feet;
            w.has_stood = true;
        }
        if (!w.stands && w.in_air > kLongestFall && w.mistake != kBreakNeverBack) {
            fate = w.has_stood ? WalkerFate::PutBack : WalkerFate::NoGround;
            if (!w.has_stood) break;
            const Walker old = w;
            w = Walker{};
            w.feet = old.safe[1];
            w.safe[0] = w.safe[1] = old.safe[1];
            w.has_stood = w.stands = true;
            w.waits = false;
            w.mistake = old.mistake;
            w.held_jump = old.held_jump;
            break;
        }
    }
    pose.position = w.feet + vec3(0, w.tall - (kBodyHeight - kEyeHeight) + w.eyes_off, 0);
    return fate;
}
// book-end: step

// book-begin: follow
FlyInput walker_follow(const std::vector<CameraKey>& way, float seconds, const CameraPose& pose)
{
    constexpr float kAhead = 0.35f;     // seconds: so far ahead is the place he walks to, and in this time he would be there
    const CameraPose looks = camera_flight_pose(way, seconds), goes = camera_flight_pose(way, seconds + kAhead);
    FlyInput input;
    input.look = {std::remainder(looks.yaw - pose.yaw, 360.0f), looks.pitch - pose.pitch};
    const vec2 wish = flat(goes.position - pose.position) / kAhead;
    const float yaw = glm::radians(looks.yaw);
    const vec2 ahead = {-std::sin(yaw), -std::cos(yaw)}, right = {-ahead.y, ahead.x};
    input.fast = glm::length(wish) > kWalkSpeed;
    input.move = vec3(glm::dot(wish, right), 0, glm::dot(wish, ahead)) / (input.fast ? kRunSpeed : kWalkSpeed);
    return input;
}
// book-end: follow
