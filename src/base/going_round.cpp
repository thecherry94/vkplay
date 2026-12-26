#include "base/going_round.h"

#include "base/free_ground.h"

#include <algorithm>
#include <cmath>
#include <optional>

using glm::vec2, glm::vec3, glm::vec4;

namespace {

vec2 flat(vec3 v) { return {v.x, v.z}; }

// Somebody or something that stands in the way, or crosses it.
struct Obstacle {
    vec2 at, moves;
};

// Somebody's way as they see it: metres from where they are now.
struct Ahead {
    const Person& person;
    const std::vector<Detour>& detours;
    OnWay on;
    const Way& line() const { return person.ways[on.way]; }
    float wrapped(float metres) const { return line().closed ? std::remainder(metres, line().length) : metres; }
    // Beside the way, `aside` metres to its right.
    vec3 place(float metres, float aside) const
    {
        const vec4 p = line()(on.ahead + metres);
        return vec3(p) + aside * vec3(std::cos(p.w), 0, -std::sin(p.w));
    }
    float aside(float metres) const { return detour_at(detours, on.way, on.ahead + metres, line()); }
    vec3 place(float metres) const { return place(metres, aside(metres)); }
    float left_of_way() const { return line().closed ? line().length : line().length - on.ahead; }
};

// Where along the way an obstacle is, and how far to the right of it.
struct Beside {
    float metres = 0, aside = 0;
};
std::optional<Beside> beside_way(const Ahead& a, vec2 at)
{
    constexpr float kLook = 0.1f;
    float best = 1.6f;                       // further to the side than that he is in nobody's way
    std::optional<Beside> found;
    const float end = std::min(kSeesAhead, a.left_of_way());
    for (float m = -0.6f; m < end; m += kLook) {
        const vec4 p = a.line()(a.on.ahead + m);
        const vec2 off = at - vec2(p.x, p.z);
        if (glm::length(off) >= best) continue;
        best = glm::length(off);
        found = {m, glm::dot(off, vec2(std::cos(p.w), -std::sin(p.w)))};
    }
    // The last place that one sees is not where the way passes him: that is further on.
    if (found && found->metres > end - 2 * kLook && end >= kSeesAhead) return std::nullopt;
    return found;
}

// Whether somebody could walk along this detour, and nobody else is there at that moment.
bool room_for(const Ahead& a, const Detour& d, float speed, const FreeGround* ground, const std::vector<Obstacle>& others)
{
    std::vector<Detour> with = a.detours;
    with.push_back(d);
    const float middle = a.wrapped(d.middle - a.on.ahead);
    float height = a.line()(a.on.ahead).y;
    constexpr float kStep = 0.15f;
    std::optional<vec3> last;
    for (float m = middle - d.flat - d.before; m <= middle + d.flat + d.after; m += kStep) {
        const float aside = detour_at(with, a.on.way, a.on.ahead + m, a.line());
        const vec3 at = a.place(m, aside);
        // Inside of a corner there is less way than steps, and outside more: legs can take a little of that.
        if (const float longer = last ? glm::distance(flat(at), flat(*last)) / kStep : 1.0f; longer < kShortestSteps || longer > kLongestSteps) return false;
        last = at;
        if (std::abs(aside - a.aside(m)) > 0.05f) {
            if (!ground || !free_ground(*ground, at)) return false;
            const float now = free_ground_height(*ground, at, height);
            if (std::abs(now - height) > 0.16f) return false;
        }
        height = ground ? free_ground_height(*ground, at, at.y) : at.y;
        const float when = std::max(m, 0.0f) / std::max(speed, 0.3f);
        for (const Obstacle& o : others) if (glm::distance(flat(at), o.at + when * o.moves) < kTouches) return false;
    }
    return true;
}

}   // namespace

GoingRound going_round(const People& people, const FreeGround* ground)
{
    GoingRound round;
    round.each.assign(people.persons.size(), {.ground = ground});
    round.minds.resize(people.persons.size());
    return round;
}

void going_round_step(GoingRound& round, const People& people, double time, vec3 visitor, uint32_t mistake)
{
    const double passed = time - round.clock;
    round.clock = time;
    if (passed == 0) return;                                          // the clock stands
    if (!(passed > 0 && passed < 0.5)) {                              // it has jumped: everybody is where it says
        for (Going& g : round.each) g = {.ground = g.ground};
        for (GoingRound::Mind& m : round.minds) m = {};
        round.was = visitor, round.moves = {};
        return;
    }
    const auto dt = static_cast<float>(passed);
    const float calm = std::min(dt / 0.15f, 1.0f);
    round.moves += calm * ((visitor - round.was) / dt - round.moves);
    round.was = visitor;
    if (glm::length(round.moves) > 12) round.moves = {};              // nobody runs like that: he was put there

    // Where everybody is and how they move, as far as anybody has to know.
    constexpr float kConcerns = 14;
    const size_t count = people.persons.size();
    std::vector<OnWay> on(count);
    std::vector<vec3> at(count, vec3(1e9f));
    std::vector<float> speed(count, 0);
    std::vector<bool> concerned(count, false);
    for (size_t n = 0; n < count; ++n) {
        const Person& p = people.persons[n];
        const Going& g = round.each[n];
        if (p.ways.empty()) continue;
        on[n] = person_on_way(people, p, time - g.late);
        if (on[n].way == kNoNode) continue;
        const Way& line = p.ways[on[n].way];
        const vec4 here = line(on[n].ahead);
        const float aside = detour_at(g.detours, on[n].way, on[n].ahead, line);
        at[n] = vec3(here) + aside * vec3(std::cos(here.w), 0, -std::sin(here.w));
        concerned[n] = glm::distance(flat(at[n]), flat(visitor)) < kConcerns || g.late != 0 || !g.detours.empty() || round.minds[n].brakes > 0;
        if (!concerned[n]) continue;
        const OnWay soon = person_on_way(people, p, time - g.late + 0.2);
        speed[n] = soon.way == on[n].way ? std::max((line.closed ? std::remainder(soon.ahead - on[n].ahead, line.length) : soon.ahead - on[n].ahead) / 0.2f, 0.0f) : 0.0f;
    }
    const auto heading = [&](size_t n) { const float yaw = people.persons[n].ways[on[n].way](on[n].ahead).w; return vec2(-std::sin(yaw), -std::cos(yaw)); };

    for (size_t n = 0; n < count; ++n) {
        if (!concerned[n]) continue;
        const Person& p = people.persons[n];
        Going& g = round.each[n];
        GoingRound::Mind& mind = round.minds[n];
        const Ahead a{p, g.detours, on[n]};
        // What lies behind them, feet included, is forgotten.
        std::erase_if(g.detours, [&](const Detour& d) { return d.way != on[n].way || a.wrapped(d.middle - on[n].ahead) + d.flat + d.after < -1.2f; });

        std::vector<Obstacle> in_the_way = {{flat(visitor), flat(round.moves)}}, others;
        for (size_t m = 0; m < count; ++m) {
            if (m == n || on[m].way == kNoNode || glm::distance(at[m], at[n]) > 8) continue;
            const bool waits = round.minds[m].brakes > 0.5f;
            const Obstacle o{flat(at[m]), waits ? vec2(0) : speed[m] * heading(m)};
            others.push_back(o);
            // Whoever is late is where nobody expects them.
            if (waits || std::abs(round.each[m].late - g.late) > 0.5) in_the_way.push_back(o);
        }

        bool stop = false, at_once = false;
        for (const Obstacle& o : in_the_way) {
            const bool runs = glm::length(o.moves) > 0.35f;
            // Whoever moves: will the two be too close within the next second? Only if he is ahead: nobody stops for somebody who comes from behind.
            const float mine = std::max(speed[n], 0.5f);
            for (float k = 0; k <= (runs ? 1.1f : 0.55f) && !stop; k += 0.1f) {
                const vec2 me = flat(a.place(k * mine)), him = o.at + k * o.moves;
                const bool closer = glm::distance(me, him) < glm::distance(flat(at[n]), o.at) + 0.02f;
                stop = glm::distance(me, him) < kTouches && glm::dot(o.at - flat(at[n]), heading(n)) > 0.05f && closer;
                at_once = at_once || (stop && k < 0.7f);
            }
            if (runs) continue;
            const std::optional<Beside> there = beside_way(a, o.at);
            if (!there || there->metres < 0.1f) continue;
            const float planned = a.aside(there->metres);
            if (std::abs(there->aside - planned) >= kPasses - 0.03f) continue;
            // Round him: on the side to which it is less far, unless there is no room; and on the same side as before if there is little between them.
            const float first = mistake == kBreakPrintsMove ? -0.5f : on[n].decided - on[n].ahead + 0.05f;
            struct Choice {
                Detour detour;
                float costs;
            };
            std::vector<Choice> choices;
            for (const int side : {1, -1}) {
                const float more = there->aside + static_cast<float>(side) * kPasses - planned;
                const float swing = std::clamp(kSwingsOut * std::abs(more), 0.9f, 2.2f);
                Detour d{.way = on[n].way, .middle = on[n].ahead + there->metres, .aside = more, .flat = 0.3f, .before = swing, .after = swing};
                if (const float room = there->metres - d.flat - first; room < d.before) d.before = room;
                if (d.before < std::max(0.5f, 0.9f * std::abs(more))) continue;       // too late: that would be a jump to the side
                if (p.ways[on[n].way].closed) d.middle = std::fmod(d.middle, p.ways[on[n].way].length);
                std::vector<Obstacle> all = others;
                all.push_back(o);
                if (mistake != kBreakThroughWalls && !room_for(a, d, speed[n], g.ground, all)) continue;
                choices.push_back({d, std::abs(more) + (side == mind.side ? 0.0f : 0.12f) + 0.3f * (swing - d.before)});
            }
            if (!choices.empty()) {
                const Choice& best = *std::ranges::min_element(choices, {}, &Choice::costs);
                mind.side = best.detour.aside > 0 ? 1 : -1;
                g.detours.push_back(best.detour);
            } else if (there->metres < kTouches + 0.35f + 0.45f * speed[n]) {      // a foot may still have to come down
                stop = true;
            }
        }
        if (mistake == kBreakNobodyWaits) stop = false;

        // Whoever stops lets the foot in the air come down first, if there is room for that.
        const float to_him = glm::distance(flat(at[n]), flat(visitor));
        at_once = at_once || on[n].both_feet || mind.brakes > 0 || to_him < kTouches + 0.35f;
        mind.brakes += std::clamp((stop && at_once ? 1.0f : 0.0f) - mind.brakes, -dt / 0.5f, dt / kStops);
        g.late += static_cast<double>(mind.brakes * dt);
        mind.waits = mind.brakes > 0.95f ? mind.waits + passed : 0;
        g.still += std::clamp((mind.waits > 0.3 ? 1.0f : 0.0f) - g.still, -dt / 0.5f, dt / 0.7f);
        // And catches up, or waits for the next time the others come round, whatever is less.
        if (mind.brakes > 0 || mistake == kBreakAlwaysLate) continue;
        if (g.late > 0.5 * p.length) g.late -= p.length;
        const double step = kCatchesUp * passed;
        g.late = std::abs(g.late) <= step ? 0.0 : g.late - std::copysign(step, g.late);
    }
}
