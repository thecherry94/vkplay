#include "base/going_round.h"

#include <algorithm>
#include <cmath>
#include <optional>

using glm::vec2, glm::vec3, glm::vec4;

namespace {

vec2 flat(vec3 v) { return {v.x, v.z}; }

// Somebody's way as they see it: metres from where they are now.
struct Ahead {
    const Person* person = nullptr;
    const std::vector<Detour>* detours = nullptr;
    OnWay on;
    float speed = 0;                         // metres a second
    const Way& line() const { return person->ways[on.way]; }
    float wrapped(float metres) const { return line().closed ? std::remainder(metres, line().length) : metres; }
    // Beside the way, `aside` metres to its right.
    vec3 place(float metres, float aside) const
    {
        const vec4 p = line()(on.ahead + metres);
        return vec3(p) + aside * vec3(std::cos(p.w), 0, -std::sin(p.w));
    }
    float aside(float metres) const { return detour_at(*detours, on.way, on.ahead + metres, line()); }
    vec3 place(float metres) const { return place(metres, aside(metres)); }
    float left_of_way() const { return line().closed ? line().length : line().length - on.ahead; }
    vec2 heading() const { const float yaw = line()(on.ahead).w; return {-std::sin(yaw), -std::cos(yaw)}; }
};

// Somebody in the way, or beside it.
struct Obstacle {
    vec2 at, moves;
    const Ahead* walks = nullptr;            // along this way
    vec2 after(float seconds) const { return walks ? flat(walks->place(seconds * walks->speed)) : at + seconds * moves; }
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

// Where they will be when somebody who comes towards them is closest, if that is soon and close. For whoever crosses their way one waits: a step aside would be one into his.
struct Meeting {
    Beside there;
    vec2 him;
};
std::optional<Meeting> meets(const Ahead& a, const Obstacle& o)
{
    if (glm::dot(o.at - flat(a.place(0)), a.heading()) < 0.3f) return std::nullopt;      // behind them, or as good as past
    if (glm::dot(o.moves, a.heading()) > -0.7f * glm::length(o.moves)) return std::nullopt;
    float closest = 1.6f, when = -1;
    constexpr float kLook = 0.05f;
    for (float t = 0; t <= kThinksAhead; t += kLook) {
        if (t * a.speed > a.left_of_way()) break;
        if (const float apart = glm::distance(flat(a.place(t * a.speed)), o.after(t)); apart < closest) closest = apart, when = t;
    }
    if (when < 0 || when > kThinksAhead - 2 * kLook || closest >= kPasses) return std::nullopt;
    const float metres = when * a.speed;
    const vec4 p = a.line()(a.on.ahead + metres);
    const vec2 him = o.after(when), off = him - vec2(p.x, p.z);
    return Meeting{{metres, glm::dot(off, vec2(std::cos(p.w), -std::sin(p.w)))}, him};
}

// So many metres aside, where the way passes him; nothing if it is too late for that.
// flat: metres that it stays so wide, before and after.
// on_the_spot: somebody who stands steps aside where they are, and goes on beside the way from there.
std::optional<Detour> detour_of(const Ahead& a, float metres, float aside, float flat, bool on_the_spot, uint32_t mistake)
{
    const float swing = std::clamp(kSwingsOut * std::abs(aside), 0.9f, 2.2f);
    Detour d{.way = a.on.way, .middle = a.on.ahead + metres, .aside = aside, .flat = flat, .before = swing, .after = swing};
    if (on_the_spot) d.flat = 0.5f, d.before = 0, d.stepped = 0;
    const float first = mistake == kBreakPrintsMove ? -0.5f : a.on.decided - a.on.ahead + 0.05f;
    if (const float room = metres - d.flat - first; !on_the_spot && room < d.before) {                 // little way left: rather less of it
        const float less = std::min(d.before - room, d.flat - 0.15f);
        d.flat -= less, d.before = std::min(d.before, room + less);
    }
    // A way that ends somewhere: whoever arrives there is on it again.
    if (const float room = a.line().length - 0.5f - d.middle - d.flat; !a.line().closed && room < d.after) d.after = room;
    if (std::min(on_the_spot ? 9.0f : d.before, d.after) < std::max(0.5f, 0.9f * std::abs(aside))) return std::nullopt;      // that would be a jump to the side
    if (a.line().closed) d.middle = std::fmod(d.middle, a.line().length);
    return d;
}

// book-begin: room-for
// Whether somebody could walk along these detours, the last of which is new, and nobody else is there at that moment.
bool room_for(const Ahead& a, const std::vector<Detour>& with, const FreeGround& ground, const std::vector<Obstacle>& others)
{
    const Detour& d = with.back();
    const float middle = a.wrapped(d.middle - a.on.ahead);
    float height = a.line()(a.on.ahead).y;
    constexpr float kStep = 0.15f;
    std::optional<vec3> last;
    // Whoever steps aside on the spot begins where they are.
    for (float m = d.before > 0 ? middle - d.flat - d.before : 0.0f; m <= middle + d.flat + d.after; m += kStep) {
        const float aside = detour_at(with, a.on.way, a.on.ahead + m, a.line());
        const vec3 at = a.place(m, aside);
        // Inside of a corner there is less way than steps, and outside more: legs can take a little of that.
        if (const float longer = last ? glm::distance(flat(at), flat(*last)) / kStep : 1.0f; longer < kShortestSteps || longer > kLongestSteps) return false;
        last = at;
        if (std::abs(aside - a.aside(m)) > 0.05f) {
            if (!free_ground(ground, at)) return false;
            const float now = free_ground_height(ground, at, height);
            if (std::abs(now - height) > 0.16f) return false;
        }
        height = free_ground_height(ground, at, at.y);
        const float when = std::max(m, 0.0f) / std::max(a.speed, 0.3f);
        for (const Obstacle& o : others) if (glm::distance(flat(at), o.after(when)) < kTouches) return false;
    }
    return true;
}
// book-end: room-for

// Whoever is late walks a little faster than the clock; or a little slower, if the clock comes round to them sooner than they to it.
void catch_up(Going& g, const Person& p, double passed, uint32_t mistake)
{
    if (mistake == kBreakAlwaysLate) return;
    if (g.late > 0.5 * p.length) g.late -= p.length;
    const double step = kCatchesUp * passed;
    g.late = std::abs(g.late) <= step ? 0.0 : g.late - std::copysign(step, g.late);
}

// Metres: a detour is over after 7.5, and somebody who comes the other way walks as far meanwhile.
constexpr float kMeetsWithin = 16;

// Everybody whom one of them may have to think of, as they are in this moment.
struct Street {
    GoingRound& round;
    const People& people;
    uint32_t mistake = 0;
    std::vector<Ahead> of;
    std::vector<vec3> at;
    std::vector<bool> concerned;

    bool walks(size_t n) const { return of[n].person && of[n].on.way != kNoNode; }
    Obstacle obstacle(size_t m) const { return {flat(at[m]), vec2(0), walks(m) && round.minds[m].brakes <= 0.5f ? &of[m] : nullptr}; }

    // book-begin: go-round
    // `there` is where somebody will be when they meet: `met`.
    // Round somebody, on the side to which it is less far, unless there is no room; and on the same side as before if there is little between them. Whoever walks beside
    // them comes along, if they are pushed that way.
    bool go_round(size_t n, const Beside& there, const Obstacle& him, vec2 met, bool on_the_spot = false)
    {
        const float planned = of[n].aside(there.metres);
        // Where they will meet somebody who moves is known only about: a stride is not even, and he may slow down.
        const bool moves = him.moves != vec2(0);
        const float flat_for = moves ? 0.7f : 0.3f, passes_at = moves ? kPasses + 0.06f : kPasses;
        std::vector<std::pair<size_t, Detour>> best;
        float least = 1e9f;
        for (const int side : {1, -1}) {
            const float more = there.aside + static_cast<float>(side) * passes_at - planned;
            std::vector<std::pair<size_t, Detour>> all;
            float costs = std::abs(more) + (side == round.minds[n].side ? 0.0f : 0.12f);
            const std::optional<Detour> own = detour_of(of[n], there.metres, more, flat_for, on_the_spot, mistake);
            if (!own) continue;
            all.push_back({n, *own});
            if (const uint32_t m = round.minds[n].with; m != kNoNode && walks(m)) {
                const Ahead& friends = of[m];
                const std::optional<Beside> passes = beside_way(friends, met);
                // They are on that side, and would be in the way there.
                const float to_the_side = glm::dot(flat(at[m]) - flat(at[n]), vec2(-of[n].heading().y, of[n].heading().x));
                const float theirs = std::copysign(std::max(std::abs(more) + kBesideEachOther - std::abs(to_the_side), 0.0f), more) - (passes ? friends.aside(passes->metres) : 0) + (friends.aside(0) - of[n].aside(0));
                if (passes && to_the_side * more > 0 && theirs * more > 0 && std::abs(theirs) > 0.03f) {
                    const std::optional<Detour> along = detour_of(friends, passes->metres, theirs, flat_for, on_the_spot, mistake);
                    if (!along) continue;
                    all.push_back({m, *along});
                    costs += std::abs(theirs);
                }
            }
            if (costs >= least || !room(all, him)) continue;
            best = all, least = costs;
        }
        for (const auto& [who, detour] : best) round.each[who].detours.push_back(detour);
        if (!best.empty()) round.minds[n].side = best[0].second.aside > 0 ? 1 : -1;
        return !best.empty();
    }

    // book-end: go-round

    bool room(const std::vector<std::pair<size_t, Detour>>& all, const Obstacle& him) const
    {
        if (mistake == kBreakThroughWalls) return true;
        std::vector<std::vector<Detour>> with;
        std::vector<Ahead> then;
        for (const auto& [who, detour] : all) {
            with.push_back(round.each[who].detours);
            with.back().push_back(detour);
        }
        for (size_t i = 0; i < all.size(); ++i) then.push_back(of[all[i].first]), then.back().detours = &with[i];
        for (size_t i = 0; i < all.size(); ++i) {
            const size_t n = all[i].first;
            std::vector<Obstacle> others = {him};
            Ahead with_them;                       // whoever walks beside somebody is as fast as they are
            for (size_t m = 0; m < of.size(); ++m) {
                if (m == n || !of[m].person || glm::distance(at[m], at[n]) > kMeetsWithin) continue;
                Obstacle o = obstacle(m);
                for (size_t k = 0; k < all.size(); ++k) if (all[k].first == m && o.walks) o.walks = &then[k];
                if (round.minds[n].with == m && o.walks) with_them = *o.walks, with_them.speed = of[n].speed, o.walks = &with_them;
                others.push_back(o);
            }
            if (!room_for(of[n], with[i], people.ground, others)) return false;
        }
        return true;
    }
};

}   // namespace

GoingRound going_round(const People& people)
{
    GoingRound round;
    round.each.assign(people.persons.size(), {.ground = &people.ground});
    round.minds.resize(people.persons.size());
    // Two who talk while they walk know where the other one is.
    const auto look = [&](size_t n) { const std::vector<Loan>& loans = people.persons[n].loans; const auto loan = std::ranges::find_if(loans, [](const Loan& l) { return l.beside != vec2(0); }); return loan == loans.end() ? vec2(0) : loan->beside; };
    std::vector<vec2> at;
    for (const Person& p : people.persons) at.push_back(flat(person_on_way(people, p, 0).at));
    // One of them may be a little ahead.
    for (size_t n = 0; n < at.size(); ++n) {
        float best = 1;
        for (size_t m = 0; m < at.size(); ++m) {
            if (m == n || look(n) == vec2(0) || look(m) == vec2(0) || glm::dot(look(n), look(m)) > 0) continue;
            if (const float off = glm::distance(at[n] + look(n), at[m]); off < best) best = off, round.minds[n].with = static_cast<uint32_t>(m);
        }
    }
    return round;
}

bool visitor_below(const People& people, vec3 eyes, vec3& ground)
{
    const float height = free_ground_height(people.ground, eyes, eyes.y - 1.6f), above = eyes.y - height;
    ground = vec3(eyes.x, height, eyes.z);
    return above > 0.4f && above < 2.4f;       // on his knees, or in the middle of a jump
}

void going_round_step(GoingRound& round, const People& people, double time, const vec3* who, uint32_t mistake)
{
    const vec3 visitor = who ? *who : vec3(1e6f);
    const double passed = time - round.clock;
    round.clock = time;
    if (passed == 0) return;                                          // the clock stands
    if (!(passed > 0 && passed < 0.5)) {                              // it has jumped: everybody is where it says
        for (Going& g : round.each) g = {.ground = g.ground};
        for (GoingRound::Mind& m : round.minds) m = {.with = m.with};
        round.was = visitor, round.moves = {};
        return;
    }
    const auto dt = static_cast<float>(passed);
    const float calm = std::min(dt / 0.15f, 1.0f);
    round.moves += calm * ((visitor - round.was) / dt - round.moves);
    const bool was_put_there = glm::distance(visitor, round.was) > 12 * dt + 0.5f;      // nobody runs like that
    round.was = visitor;
    if (was_put_there) round.moves = {};

    // Whoever is far away need not be asked in every frame.
    constexpr float kConcerns = 14, kNeighbours = 8;
    const size_t count = people.persons.size();
    Street street{.round = round, .people = people, .mistake = mistake, .of = std::vector<Ahead>(count), .at = std::vector<vec3>(count, vec3(1e9f)), .concerned = std::vector<bool>(count, false)};
    for (size_t n = 0; n < count; ++n) {
        const Person& p = people.persons[n];
        const Going& g = round.each[n];
        GoingRound::Mind& mind = round.minds[n];
        const bool changed = g.late != 0 || !g.detours.empty() || mind.brakes > 0;
        if (!changed && !was_put_there && time < mind.far_until) continue;
        Ahead& a = street.of[n];
        a = {.person = &p, .detours = &g.detours, .on = person_on_way(people, p, time - g.late)};
        street.at[n] = street.walks(n) ? a.place(0) : a.on.at;
        const float away = glm::distance(flat(street.at[n]), flat(visitor));
        mind.far_until = time + static_cast<double>(std::min(away - kConcerns - kNeighbours, 100.0f) / 15);
        street.concerned[n] = away < kConcerns || changed;
        if (!street.walks(n) || (away > kConcerns + kNeighbours && !changed)) continue;
        // The mean of a second: within a step somebody is faster and slower by a fifth.
        const OnWay soon = person_on_way(people, p, time - g.late + 1);
        a.speed = std::max(soon.way == a.on.way ? a.wrapped(soon.ahead - a.on.ahead) : a.left_of_way(), 0.0f);
    }

    // First what everybody sees and decides, then what follows from it.
    for (size_t n = 0; n < count; ++n) {
        Going& g = round.each[n];
        GoingRound::Mind& mind = round.minds[n];
        mind.stops = mind.at_once = false;
        if (!street.concerned[n]) continue;
        if (!street.walks(n)) {
            g.detours.clear();
            continue;
        }
        const Ahead& a = street.of[n];
        const vec2 here = flat(street.at[n]);
        // What lies behind them, feet included, is forgotten.
        std::erase_if(g.detours, [&](const Detour& d) { return d.stepped >= 1 && ( d.way != a.on.way || a.wrapped(d.middle - a.on.ahead) + d.flat + d.after < -1.2f); });

        // The visitor, and whoever is late: those are where nobody expects them.
        std::vector<Obstacle> in_the_way = {{flat(visitor), flat(round.moves)}};
        for (size_t m = 0; m < count; ++m) {
            // Not the one whom they walk with: each would wait for the other for ever.
            if (m != n && m != mind.with && street.walks(m) && glm::distance(street.at[m], street.at[n]) < kNeighbours && (round.minds[m].brakes > 0.5f || std::abs(round.each[m].late - g.late) > 0.5)) in_the_way.push_back(street.obstacle(m));
        }
        bool stop = false, at_once = false, by_him = false;        // by_him: it is the visitor who stands in their way
        for (const Obstacle& o : in_the_way) {
            const bool moves = o.walks || glm::length(o.moves) > 0.35f;
            // Whoever moves: will the two be too close within the next second? Only if he is ahead: nobody stops for somebody who comes from behind.
            const float mine = std::max(a.speed, 0.5f);
            for (float k = 0; k <= (moves ? 1.1f : 0.55f) && !stop; k += 0.1f) {
                const float apart = glm::distance(flat(a.place(k * mine)), o.after(k));
                stop = apart < kTouches && glm::dot(o.at - here, a.heading()) > 0.05f && apart < glm::distance(here, o.at) + 0.02f;
                at_once = at_once || (stop && k < 0.7f);
            }
            by_him = by_him || (stop && &o == in_the_way.data());
            if (o.walks) continue;
            const std::optional<Meeting> meeting = moves ? meets(a, o) : std::nullopt;
            const std::optional<Beside> there = !moves ? beside_way(a, o.at) : meeting ? std::optional(meeting->there) : std::nullopt;
            if (!there || there->metres < 0.1f || std::abs(there->aside - a.aside(there->metres)) >= kPasses - (moves ? 0.1f : 0.03f)) continue;
            if (street.go_round(n, *there, o, moves ? meeting->him : o.at) || moves) continue;
            stop = stop || there->metres < kTouches + 0.35f + 0.45f * a.speed;      // a foot may still have to come down
            if (mind.waits > kStepsAsideAfter && mind.back == 0 && mistake != kBreakFrozen && there->metres < 1.3f) street.go_round(n, *there, o, o.at, true);
            by_him = by_him || (stop && &o == in_the_way.data());
        }
        // Whoever steps aside stands until that is done.
        for (Detour& d : g.detours) {
            if (d.stepped >= 1) continue;
            stop = at_once = true, mind.waits = 0;
            const float takes = kSideStepTakes * 0.5f * static_cast<float>(people.skeletons[a.person->skeleton].legs.size());
            d.stepped = std::min(d.stepped + dt / (takes * std::ceil(std::abs(d.aside) / kSideStride)), 1.0f);
        }
        // No room for that, and he does not go away: back, if nobody is there. On their own way there is always ground.
        const vec2 to_him = flat(visitor) - here;
        const float away = glm::length(to_him);
        if (((mind.waits > kGoesBackAfter && away < kPushedWithin) || (mind.waits > kGoesBackLater && away < kNearWithin)) && by_him && (a.line().closed || a.on.ahead > 1.5f)) {
            bool alone = true;
            for (size_t m = 0; m < count; ++m) alone = alone && (m == n || m == mind.with || !street.of[m].person || glm::distance(flat(street.at[m]), flat(a.place(-0.7f))) > kTouches);
            if (alone && mistake != kBreakFrozen) mind.back_until = time + kGoesBackFor, mind.waits = 0;
        }
        mind.stops = stop && mistake != kBreakNobodyWaits;
        // Whoever stops lets the foot in the air come down first, if there is room for that.
        mind.at_once = at_once || a.on.both_feet || mind.brakes > 0 || glm::distance(here, flat(visitor)) < kTouches + 0.35f;
    }
    for (size_t n = 0; n < count; ++n) {
        const Person& p = people.persons[n];
        Going& g = round.each[n];
        GoingRound::Mind& mind = round.minds[n];
        const GoingRound::Mind* with = mind.with == kNoNode ? nullptr : &round.minds[mind.with];
        const bool stops = (mind.stops && mind.at_once) || (with && with->stops && with->at_once);
        if (!stops && mind.brakes == 0 && g.late == 0 && g.still == 0 && mind.back == 0) continue;
        mind.brakes += std::clamp((stops ? 1.0f : 0.0f) - mind.brakes, -dt / 0.5f, dt / kStops);
        // Two side by side go back together.
        const bool back = time < mind.back_until || (with && time < with->back_until);
        mind.back += std::clamp((back && mind.brakes > 0.95f ? 1.0f : 0.0f) - mind.back, -dt / 0.25f, dt / 0.25f);
        g.late += static_cast<double>((mind.brakes + kGoesBackAt * mind.back) * dt);
        mind.waits = mind.brakes > 0.95f && mind.back == 0 ? mind.waits + passed : 0;
        // Arms are not switched: they fall and rise like something with a weight. A step to the side does not call them back.
        const bool steps_aside = std::ranges::any_of(g.detours, [](const Detour& d) { return d.stepped < 1; });
        const float calm_now = stops && mind.back == 0 && (mind.waits > 0.3 || steps_aside) ? 1.0f : 0.0f;
        mind.still_speed += dt * (36 * (calm_now - g.still) - 12 * mind.still_speed);
        g.still = std::clamp(g.still + dt * mind.still_speed, 0.0f, 1.0f);
        if (calm_now == 0 && g.still < 0.002f) g.still = mind.still_speed = 0;
        if (mind.brakes == 0) catch_up(g, p, passed, mistake);
    }
}
