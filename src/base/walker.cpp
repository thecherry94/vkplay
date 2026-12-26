#include "base/walker.h"

#include <algorithm>
#include <cmath>
#include <utility>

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
constexpr float kSteepest = 0.8f;              // how much higher ground may be, on top of a step, per metre further away
constexpr float kFollows = 0.05f;              // seconds in which feet follow the ramp when he has learned that it is another one
constexpr float kSteepStairs = 1.3f;           // metres up per metre: the most that slows him down
constexpr float kEffort = 0.5f;                // how much a slope slows him down: by exp(-0.5) for one of 45 degrees
constexpr float kKnees = 10.0f;                // 1/s: how stiff they are
constexpr float kHardestLanding = 10.0f;       // m/s: more does not bend them any deeper
constexpr float kPushes = 1.5f;                // m/s: how quickly a wall that is too close moves him away,
constexpr float kShoves = 4.0f;                //   and somebody who walks into him
constexpr float kThinnest = 0.06f;             // so much less wide he can make himself between two walls: 48 cm in all,
constexpr float kThinnestInAGap = 0.09f;       //   or 42 if he is in there already,
constexpr float kThinner = 0.3f;               //   and so quickly, m/s
constexpr float kSoft = 0.05f;                 // the last centimetres before somebody are soft: there he only
constexpr float kMakesRoom = 0.08f;            //   makes room, within so many seconds
constexpr float kSidesteps = 0.4f;             // of the speed with which he wants to get past somebody, to the side
constexpr float kLate = 0.12f;                 // seconds by which a jump may come too late, or too early
constexpr float kLongestFall = 4.0f;           // seconds
constexpr float kStandsStill = 0.25f;          // seconds after which somebody who does not move is like a wall
constexpr float kForgets = 0.15f;              // seconds for which something that can move is believed to be where it was
constexpr float kKnown = 0.45f;                // metres from where he asked: up to here the answers say what is around him
constexpr float kReach = 0.8f, kDown = 3.0f, kUp = 1.8f;       // how long the rays are: outwards, below the feet, from the chest up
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
// And what one foot stands on already is no wall any more, although on the ramp his height may still be, or be again, a
// little too low for it. Otherwise he would tremble between the two answers.
float gets_onto(const Walker& w) { return std::max(w.feet.y + lift(w), w.stands ? w.level + 0.02f : kNothing); }

// What is left to do of something that gets done by the same share in every second.
float left_after(float dt, float time) { return std::exp(-dt / time); }

// book-begin: ramp
// The ground for somebody who stands at `at`: not at a point, but a plane laid through what is around it. The edge of
// a kerb is then a ramp as long as his feet are apart, and stairs are one long ramp. The same at any frame rate,
// because nothing in it depends on time.
struct Footing {
    bool carries = false;       // false: nothing is there that his feet could stand on
    float height = 0, highest = 0;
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
    // On the edge of a pile the ramp may be steep, but his feet are never deeper in what he stands on than a step.
    Footing f = {.carries = true, .height = w.mistake == kBreakNoRamp || shares <= 0 ? highest : highest + std::max(sum / shares, -kStepUp), .highest = highest};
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

// How much closer he may get to a wall because he makes himself thin. Not to people, and not to what only a ray from above
// has found: of that nobody knows where it begins, and it is taken to be as far away as he is. With every answer he would
// get a little further into it, up a slope and through the ceiling.
float thinner(const Walker& w, const Walker::Wall& wall)
{
    const bool stays = &wall >= w.walls.data() && &wall < w.walls.data() + w.walls.size();
    return stays && wall.height > kNothing ? w.thin : 0.0f;
}

// The wall that he is deepest in, by how much, and which way is out. Not counted is how soft it is.
float deepest(const Walker& w, std::span<const Walker::Wall> walls, vec2 at, vec2& out)
{
    float most = 0;
    vec2 way(0);
    for (const Walker::Wall& wall : walls) {
        if (wall.top < gets_onto(w)) continue;
        if (const float deep = too_close(wall, at, way) - wall.soft - thinner(w, wall); deep > most) most = deep, out = way;
    }
    return most;
}

// Whatever is closer than his body is wide pushes him away, and he keeps only the speed that does not go against it.
// That is sliding. The deepest first: it stands for the wall before him, the others for the same wall to his left and
// right, and once he is out of the first they are content. Several rounds, because one wall may push him towards the
// next. Walls come after things that move, so that nobody can push him into one. True: two walls push from opposite sides.
bool push_away(const Walker& w, vec2& at, vec2& velocity)
{
    vec2 first_way(0);
    bool wedged = false;
    const auto push = [&](std::span<const Walker::Wall> walls) {
        vec2 out(0);
        const float deep = deepest(w, walls, at, out);
        if (deep <= 0) return false;
        at += out * deep;
        if (walls.data() == w.walls.data()) {
            if (first_way == vec2(0)) first_way = out;
            wedged = wedged || glm::dot(first_way, out) < -0.2f;
        }
        const float against = glm::dot(velocity, out);
        if (against < 0) velocity = w.mistake == kBreakSticks ? vec2(0) : velocity - against * out;
        return true;
    };
    const auto walls = std::span(w.walls).first(w.wall_count), moving = std::span(w.moving).first(w.moving_count);
    const bool walls_first = w.mistake == kBreakWallsFirst;
    for (int round = 0; round < 6; ++round) {
        const bool first = push(walls_first ? walls : moving), last = push(walls_first ? moving : walls);
        if (!first && !last) return wedged;
    }
    // They do not agree: then the walls among themselves.
    for (int round = 0; round < 6 && !walls_first; ++round) {
        if (!push(walls)) return wedged;
    }
    return wedged;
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

// ---- What the answers mean -----------------------------------------------------------
namespace {

// The answers with the rays that asked for them, and where each of them is.
struct Answers {
    const Walker& w;
    std::span<const WorldRay, kWalkerRays> rays;
    std::span<const WorldHit> hits;
    vec2 then;                  // where he was when he asked: there all rays outwards begin

    static size_t outwards(uint32_t k, size_t i) { return k * kOneDirection + i; }                               // height i, or the one that looks for an edge
    static size_t down(uint32_t k, size_t i) { return k * kOneDirection + kWalkerHeights.size() + 1 + i; }       // ring i
    static constexpr size_t kBesideUp = 2;       // of the rays outwards the one at the height where those that go up begin
    static constexpr size_t kMiddle = kWalkerDirections * kOneDirection, kFirstUp = kMiddle + 1;

    // What is above him there. A ray that begins behind a wall has looked around in the wall, and does not count.
    float ceiling(uint32_t up) const
    {
        if (hits[kFirstUp + up].t < 0) return 1e9f;
        if (up > 0) {
            const uint32_t k = up < 9 ? (up - 1) * 4 : (up - 9) % 16 * 2;           // see look_up
            const float wall = hits[outwards(k, kBesideUp)].t;
            if (wall >= 0 && wall < glm::length(look_up(up))) return 1e9f;
        }
        return rays[kFirstUp + up].from.y + hits[kFirstUp + up].t;
    }
    // Whether he fits in there, on ground of that height.
    bool has_room(uint32_t up, float height) const
    {
        const float above = ceiling(up);
        return above > height + (w.kneels ? kKneelingHeight : kBodyHeight) + kHeadRoom || above < height + 0.1f;
    }
    // Whether something stands between him and ground of that height on ring i. What a ray outwards has met lower than
    // that ground is the front of a step, not a wall.
    bool behind_wall(uint32_t k, size_t i, float height) const
    {
        for (size_t j = 0; j <= kWalkerHeights.size(); ++j) {
            const size_t n = outwards(k, j);
            if (hits[n].t >= 0 && hits[n].t < kWalkerRings[i] && height < rays[n].from.y) return true;
        }
        return false;
    }
};

Walker::Wall wall_at(const Walker& w, vec2 at, float height, float top)
{
    const float over_hips = std::clamp((height - w.feet.y - 0.5f) / 0.15f, 0.0f, 1.0f);
    return {at, vec2(0), glm::mix(kKneeRadius, kBodyRadius, over_hips), 0, top, height};
}

// What the rays that fall have found in one direction.
struct Column {
    std::array<float, kWalkerRings.size()> ground;       // where a step leads to; kNothing elsewhere
    float wall = 1e9f, away = 1e9f;                      // how high it is where that ends, if one knows, and how far away
};

// book-begin: learn-ground
// From the feet to the outside, from one place to the next. Whatever is higher by more than a leg is lifted, or leaves
// no room for his head, is a wall, and what lies behind it does not matter. What is lower by more than a step is not
// the same ground: at the edge of a roof there is no ramp. In the air he may come down on anything.
Column learn_ground(Walker& w, const Answers& a, uint32_t k)
{
    Column column;
    column.ground.fill(kNothing);
    bool somebody = false;
    float last = w.feet.y;
    for (size_t i = 0; i < kWalkerRings.size(); ++i) {
        const size_t n = Answers::down(k, i);
        const vec2 at = flat(a.rays[n].from);
        // Nobody climbs onto somebody.
        const float head = a.rays[n].from.y - a.hits[n].moving_t;
        if (a.hits[n].moving_t >= 0 && !somebody && head > w.feet.y + 0.12f && w.mistake != kBreakNoHeights) {
            w.moving[w.moving_count] = wall_at(w, at, head, 1e9f);
            w.moving[w.moving_count++].soft = kSoft;
            somebody = true;
        }
        const float height = a.rays[n].from.y - a.hits[n].t;
        if (a.hits[n].t < 0 || column.away < 1e9f) continue;
        if (a.behind_wall(k, i, height)) break;
        const bool too_high = height > gets_onto(w) && (height > last + lift(w) || height > w.feet.y + lift(w) + kSteepest * kWalkerRings[i]);
        if (too_high || (height > w.feet.y + 0.02f && !a.has_room(up_there(k, i), height))) {
            column.away = kWalkerRings[i];
            if (too_high) column.wall = height;
            continue;
        }
        if (w.stands && height < last - kStepDown) continue;
        w.ground[w.ground_count++] = {at, height, kWalkerRings[i]};       // rays are the thinner the further away
        column.ground[i] = last = height;
    }
    return column;
}
// book-end: learn-ground

// book-begin: learn-walls
// Outwards. Where a ray and the next one meet the same flat piece of wall, there is wall between them, too.
void learn_walls(Walker& w, const Answers& a, uint32_t k, const Column& column)
{
    const uint32_t beside = (k + 1) % kWalkerDirections;
    float edge = 1e9f;
    for (size_t i = 0; i <= kWalkerHeights.size(); ++i) {
        const size_t n = Answers::outwards(k, i), m = Answers::outwards(beside, i);
        const WorldHit &hit = a.hits[n], &next = a.hits[m];
        const float height = a.rays[n].from.y;
        const bool level = height == a.rays[m].from.y;
        if (hit.moving_t >= 0) {
            w.moving[w.moving_count] = wall_at(w, a.then + direction(k) * hit.moving_t, height, 1e9f);
            w.moving[w.moving_count++].soft = kSoft;
        }
        if (hit.t < 0) continue;
        // The front of a step that he can take is no wall.
        const size_t ring = static_cast<size_t>(std::lower_bound(kWalkerRings.begin(), kWalkerRings.end(), hit.t) - kWalkerRings.begin());
        if (ring < kWalkerRings.size() && column.ground[ring] > height) continue;
        const bool top_known = column.wall > height && hit.t < column.away;
        Walker::Wall& wall = w.walls[w.wall_count++] = wall_at(w, a.then + direction(k) * hit.t, height, top_known ? column.wall : 1e9f);
        const vec2 way = direction(beside) * next.t - direction(k) * hit.t;
        const bool same = std::abs(glm::dot(way, flat(hit.normal))) < 0.01f && std::abs(glm::dot(way, flat(next.normal))) < 0.01f;
        if (level && next.t >= 0 && glm::length(way) < 0.30f && same) reach(wall, way);
        if (i == kWalkerHeights.size()) edge = hit.t;
    }
    // The edge of what is too high is somewhere between the ray that fell onto it and the one before. Until a ray has
    // looked for it, it is as far away as he is now: he gets no closer, but is not pushed back either.
    const float looked_at = w.edges[k];
    w.edges[k] = 0;
    if (column.away > 1 || w.mistake == kBreakNoHeights) return;
    if (column.wall < 1e9f) w.edges[k] = column.wall - 0.015f;
    if (std::abs(looked_at - w.edges[k]) < 0.05f && edge < column.away + 0.03f) return;
    Walker::Wall& wall = w.walls[w.wall_count++] = wall_at(w, a.then + direction(k) * column.away, std::min(column.wall, w.feet.y + 1), column.wall);
    wall.radius = std::min(wall.radius, glm::distance(wall.centre, flat(w.feet)));
    wall.height = kNothing;             // not the place of anything: nothing to remember
}
// book-end: learn-walls

// book-begin: remember
void remember(Walker& w, const Answers& a, const std::array<Column, kWalkerDirections>& columns)
{
    const auto away = [&](const Walker::Wall& wall) { return glm::distance(wall.centre, flat(w.feet)); };
    // Forgotten is what is far away, what is above or below him by now, and a step that he has found a way onto.
    const auto over = [&](const Walker::Wall& wall) {
        if (away(wall) > 0.6f || wall.height < w.feet.y + 0.30f || wall.height > w.feet.y + w.tall) return true;
        const vec2 off = wall.centre - a.then;
        const auto k = static_cast<uint32_t>(std::lround(std::atan2(off.y, off.x) / 6.2831853f * static_cast<float>(kWalkerDirections)) + kWalkerDirections) % kWalkerDirections;
        const auto ring = static_cast<size_t>(std::lower_bound(kWalkerRings.begin(), kWalkerRings.end(), glm::length(off)) - kWalkerRings.begin());
        return ring < kWalkerRings.size() && columns[k].ground[ring] > wall.height;
    };
    const auto end = std::remove_if(w.memory.begin(), w.memory.begin() + w.memory_count, [&](const Walker::Memory& m) { return over(m.wall) || (m.moves && w.clock - m.seen > kForgets); });
    w.memory_count = static_cast<uint32_t>(end - w.memory.begin());

    const auto keep = [&](std::span<Walker::Wall> seen, bool moves) {
        for (Walker::Wall& wall : seen) {
            if (wall.half != vec2(0)) continue;                 // a flat piece of wall is found every time
            if (away(wall) > 0.40f || over(wall)) continue;
            const auto known = std::find_if(w.memory.begin(), w.memory.begin() + w.memory_count, [&](const Walker::Memory& m) {
                return m.moves == moves && glm::distance(m.wall.centre, wall.centre) < 0.015f && std::abs(m.wall.height - wall.height) < 0.10f;
            });
            if (known != w.memory.begin() + w.memory_count) {
                known->seen = w.clock;
                wall.radius = 0;                                // the one he remembers counts, see below
                continue;
            }
            // No room: instead of what is farthest away.
            const auto last = w.memory.begin() + w.memory_count;
            const auto place = w.memory_count < w.memory.size() ? w.memory.begin() + w.memory_count++
                                                                : std::max_element(w.memory.begin(), last, [&](const Walker::Memory& x, const Walker::Memory& y) { return away(x.wall) < away(y.wall); });
            *place = {wall, moves, w.clock, w.clock};
        }
    };
    keep(std::span(w.walls).first(w.wall_count), false);
    keep(std::span(w.moving).first(w.moving_count), true);
    // The next ray meets the round side of a jar a centimetre further on, but what he touches must not move. Neither must
    // somebody who stands: whoever has been in the same place for a moment is like a wall.
    const auto flat_pieces = std::span(w.walls).first(w.wall_count);
    const auto on_a_flat_piece = [&](vec2 at) {
        return std::any_of(flat_pieces.begin(), flat_pieces.end(), [&](const Walker::Wall& piece) {
            const float half = glm::length(piece.half);
            if (half == 0) return false;
            const vec2 along = piece.half / half, off = at - piece.centre;
            return std::abs(glm::dot(off, along)) < half && std::abs(off.x * along.y - off.y * along.x) < 0.01f;
        });
    };
    for (const Walker::Memory& m : std::span(w.memory).first(w.memory_count)) {
        if (away(m.wall) > 0.5f) continue;                      // he cannot get there before the next answers
        if (!m.moves && on_a_flat_piece(m.wall.centre)) continue;
        Walker::Wall wall = wall_at(w, m.wall.centre, m.wall.height, m.wall.top);
        if (m.moves && w.clock - m.since < kStandsStill) wall.soft = kSoft;
        if (m.moves) w.moving[w.moving_count++] = wall;
        else w.walls[w.wall_count++] = wall;
    }
}
// book-end: remember

}   // namespace

void walker_learn(Walker& w, std::span<const WorldRay, kWalkerRays> rays, std::span<const WorldHit> hits)
{
    // None; or from somewhere else, because he has been put back since he asked.
    if (hits.size() < kWalkerRays || glm::distance(rays[Answers::kMiddle].from, w.feet) > 4) return;
    const Answers a = {w, rays, hits, flat(rays[0].from)};
    const float middle = hits[Answers::kMiddle].t < 0 ? kNothing : rays[Answers::kMiddle].from.y - hits[Answers::kMiddle].t;
    if (!w.knows && w.waits) {
        // The first answer. Is there ground below the camera, so that he stands there, or kneels?
        const float eyes = w.feet.y + kEyeHeight;
        w.stands = middle > w.feet.y - kStepUp && middle < eyes - 0.2f;
        w.waits = w.stands;
        if (w.stands) w.feet.y = w.level = middle, w.eyes_off = eyes - middle - kEyeHeight;
    }
    w.knows = true;
    w.asked_at = a.then;
    w.wall_count = w.moving_count = w.ground_count = 0;
    w.ceiling = 1e9f;
    for (uint32_t up = 0; up < 9; ++up) w.ceiling = std::min(w.ceiling, a.ceiling(up));
    if (middle < gets_onto(w) && (!w.stands || middle > w.feet.y - kStepDown)) w.ground[w.ground_count++] = {a.then, middle, 0.02f};
    std::array<Column, kWalkerDirections> columns;
    for (uint32_t k = 0; k < kWalkerDirections; ++k) {
        columns[k] = learn_ground(w, a, k);
        learn_walls(w, a, k, columns[k]);
    }
    remember(w, a, columns);

    if (w.mistake != kBreakAnswersAreDistances) return;
    const vec2 moved_on = flat(w.feet) - a.then;
    for (Walker::Wall& wall : w.walls) wall.centre += moved_on;
    for (Walker::Ground& ground : w.ground) ground.at += moved_on;
}

// ---- Moving --------------------------------------------------------------------------
namespace {

// book-begin: make-room
// Out of the way of whoever comes closer than that: not only back, or he would be pushed along the whole street, but
// to the side on which there is less of him. If he comes straight on, to the right.
void make_room(const Walker& w, vec2& at, float h)
{
    vec2 out(0), way(0), middle(0);
    float deep = 0, pieces = 0;
    for (const Walker::Wall& piece : std::span(w.moving).first(w.moving_count)) {
        if (piece.soft <= 0) continue;
        middle += piece.centre, ++pieces;
        if (const float now = too_close(piece, at, way); now > deep) deep = now, out = way;
    }
    if (deep <= 0) return;
    middle /= pieces;
    const vec2 right = {-out.y, out.x};
    const float side = glm::dot(at - middle, right) < -0.02f ? -1.0f : 1.0f;
    // Whoever wants to get past somebody steps across his own way, and does not only slide along their sleeves.
    if (const float speed = glm::length(w.wants); speed > 0.1f && glm::dot(out, w.wants) < -0.2f * speed && w.mistake != kBreakNoSidestep) {
        const vec2 across = vec2(-w.wants.y, w.wants.x);
        at += (glm::dot(at - middle, across) < -0.02f * speed ? -1.0f : 1.0f) * across * kSidesteps * h;
    }
    at += (out + side * right) * deep * (1 - left_after(h, kMakesRoom));
}
// book-end: make-room

// book-begin: sideways
// One small step along the ground or through the air, towards where he wants to go: metres per second.
void move_sideways(Walker& w, const Footing& stood, vec2 wish, float h)
{
    const vec2 before = flat(w.feet);
    vec2 velocity = flat(w.velocity);
    // A slope makes the way longer, and uphill is work.
    if (stood.carries && glm::length(wish) > 0) {
        const float slope = std::clamp(glm::dot(stood.slope, glm::normalize(wish)), -kSteepStairs, kSteepStairs);
        wish *= std::exp(-kEffort * std::max(slope, 0.0f)) / std::sqrt(1 + slope * slope);
    }
    const float time = w.stands ? kGetsGoing : kInAir;
    const float left = w.mistake == kBreakPerFrame ? 0.8f : left_after(h, time);
    vec2 at = before + wish * h + (velocity - wish) * time * (1 - left);
    velocity = wish + (velocity - wish) * left;

    // Not through walls. Whoever is too close already is not thrown back but led away.
    const vec2 free = at;
    make_room(w, at, h);
    const bool wedged = push_away(w, at, velocity);
    // Two walls that leave no room between them: he makes himself thin, but only so much, and then it goes no further.
    const auto walls = std::span(w.walls).first(w.wall_count);
    vec2 unused(0);
    const float deep = deepest(w, walls, at, unused), was_deep = deepest(w, walls, before, unused);
    if (wedged || deep > 0.004f) {
        // Whoever has fallen into a gap that he could not walk into has to get out of it. 1.5 mm: a push from one side to
        // the other makes at most twice as much of it, and that is still allowed below.
        const bool caught = was_deep > 0.0015f && w.thin >= kThinnest;
        w.thin = std::max(w.thin, std::min(w.thin + kThinner * h, caught ? kThinnestInAGap : kThinnest));
    }
    if (deep > 0.004f && w.mistake != kBreakWallsFirst) {
        if (deep > was_deep) at = before, velocity = vec2(0);
    } else if (!wedged) {
        // As wide as before when there is room for it.
        const float was = std::exchange(w.thin, std::max(w.thin - kThinner * h, 0.0f));
        if (deepest(w, walls, at, unused) > 0) w.thin = was;
    }
    const float most = glm::distance(free, before) + (deepest(w, std::span(w.moving).first(w.moving_count), free, unused) > 0 ? kShoves : kPushes) * h, much = glm::distance(at, free);
    if (much > most) at = free + (at - free) * (most / much);
    // Nor further than he knows, if the answers do not come.
    if (const float away = glm::distance(at, w.asked_at); away > kKnown) at = w.asked_at + (at - w.asked_at) * (kKnown / away);

    w.feet.x = at.x, w.feet.z = at.y;
    w.velocity.x = velocity.x, w.velocity.z = velocity.y;
}
// book-end: sideways

// book-begin: up-and-down
// Stands on the ramp, or falls, or lands. stood: the footing before he moved sideways.
void move_up_and_down(Walker& w, const Footing& stood, float h)
{
    if (w.wants_jump > 0 && (w.stands || (!w.jumped && w.in_air < kLate))) {
        w.velocity.y = kJumpSpeed;
        w.stands = false, w.jumped = true;
        w.wants_jump = 0, w.in_air = 0;
    }
    const Footing now = footing_at(w, flat(w.feet));
    if (w.stands && now.carries) {
        // He follows the ramp as he moves along it. Only what he has just learned about it takes a moment.
        const float off = stood.carries ? stood.height - w.feet.y : 0;
        w.feet.y = now.height - off * left_after(h, kFollows);
        w.level = now.highest;
        return;
    }
    if (w.stands) w.stands = false, w.in_air = 0, w.velocity.y = 0;
    w.in_air += h;
    w.feet.y += w.velocity.y * h - 0.5f * kGravity * h * h;
    w.velocity.y = std::max(w.velocity.y - kGravity * h, -kFastestFall);
    if (w.feet.y + w.tall + kHeadRoom > w.ceiling && w.velocity.y > 0) w.velocity.y = 0;
    if (!now.carries || w.velocity.y > 0 || w.feet.y > now.height) return;

    // The feet stop, the eyes do not: they go on as fast as they came, until the knees have caught them.
    w.eyes_off += w.feet.y - now.height;
    w.eyes_speed = std::max(w.velocity.y, -kHardestLanding);
    if (w.mistake == kBreakStiffKnees) w.eyes_off = w.eyes_speed = 0;
    w.feet.y = now.height;
    w.level = now.highest;
    w.velocity.y = 0;
    w.stands = true, w.jumped = false;
    w.in_air = 0;
    const auto end = std::remove_if(w.ground.begin(), w.ground.begin() + w.ground_count, [&](const Walker::Ground& g) { return g.height < now.height - kStepDown; });
    w.ground_count = static_cast<uint32_t>(end - w.ground.begin());
}
// book-end: up-and-down

// Knees: a spring that comes to rest without swinging. Solved exactly, for any length of a step. And kneeling, and
// getting up again as far as there is room.
void bend(Walker& w, bool kneel, float h)
{
    const float pull = w.eyes_speed + kKnees * w.eyes_off, fades = std::exp(-kKnees * h);
    w.eyes_off = (w.eyes_off + pull * h) * fades;
    w.eyes_speed = (w.eyes_speed - kKnees * pull * h) * fades;
    const float wanted = kneel ? kKneelingHeight : std::clamp(w.ceiling - kHeadRoom - w.feet.y, kKneelingHeight, kBodyHeight);
    w.tall = wanted + (w.tall - wanted) * left_after(h, kKneels);
}

// Whoever has fallen out of the world is put back: not to the last place, which was its edge, but to the one before.
WalkerFate fate_of(Walker& w)
{
    if (w.stands && (!w.has_stood || glm::distance(w.feet, w.safe[0]) > 1.0f)) {
        w.safe[1] = w.has_stood ? w.safe[0] : w.feet;
        w.safe[0] = w.feet;
        w.has_stood = true;
    }
    if (w.stands || w.in_air < kLongestFall || w.mistake == kBreakNeverBack) return WalkerFate::Fine;
    if (!w.has_stood) return WalkerFate::NoGround;
    const Walker old = w;
    w = Walker{};
    w.feet = w.safe[0] = w.safe[1] = old.safe[1];
    w.level = w.feet.y;
    w.has_stood = w.stands = true;
    w.waits = false;
    w.mistake = old.mistake;
    w.held_jump = old.held_jump;
    return WalkerFate::PutBack;
}

}   // namespace

// book-begin: step
WalkerFate walker_step(Walker& w, const FlyInput& input, CameraPose& pose, float dt)
{
    turn_camera(pose, input);
    w.clock += dt;
    if (!w.knows) return WalkerFate::Fine;
    if (w.waits && input.move.x == 0 && input.move.z == 0 && !input.jump && !input.kneel) return WalkerFate::Fine;
    w.waits = false;
    w.kneels = input.kneel;

    // Where he wants to go: forward is where he looks, but never up or down.
    const float yaw = glm::radians(pose.yaw);
    const vec2 ahead = {-std::sin(yaw), -std::cos(yaw)}, right = {-ahead.y, ahead.x};
    vec2 wish = ahead * input.move.z + right * input.move.x;
    if (const float length = glm::length(wish); length > 1) wish /= length;
    wish *= input.kneel ? kWalkSpeed / 2 : input.fast ? kRunSpeed : kWalkSpeed;
    w.wants = wish;

    w.wants_jump = input.jump && !w.held_jump ? kLate : std::max(w.wants_jump - dt, 0.0f);
    w.held_jump = input.jump;

    WalkerFate fate = WalkerFate::Fine;
    const int ticks = w.mistake == kBreakPerFrame ? 1 : std::max(static_cast<int>(std::ceil(dt / kTick - 0.01f)), 1);
    for (int tick = 0; tick < ticks && fate == WalkerFate::Fine; ++tick) {
        const float h = dt / static_cast<float>(ticks);
        bend(w, input.kneel, h);
        const Footing stood = w.stands ? footing_at(w, flat(w.feet)) : Footing{};
        move_sideways(w, stood, wish, h);
        move_up_and_down(w, stood, h);
        fate = fate_of(w);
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
