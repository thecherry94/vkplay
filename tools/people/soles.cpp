#include "soles.h"

#include <algorithm>
#include <cmath>
#include <string>

using glm::vec3;

std::array<Sole, 2> soles_of(const Person& person)
{
    std::array<Sole, 2> soles;
    for (size_t side = 0; side < 2; ++side) {
        const auto joint = [&](const char* name) { return static_cast<size_t>(person.joint(std::string("Bip01 ") + (side ? "R " : "L ") + name)); };
        soles[side] = {joint("Thigh"), joint("Calf"), joint("Foot"), joint("Toe0"), {}};
        for (const PersonPart& part : person.parts) {
            for (size_t v = 0; v < part.holds.size(); ++v) {
                const vec3 at = part.mesh.vertices[v].position;
                const auto on = static_cast<size_t>(part.holds[v].joints[0]);
                if (at.y < 0.02f && (on == soles[side].foot || on == soles[side].toes)) soles[side].points.push_back({at, part.holds[v]});
            }
        }
    }
    return soles;
}

// book-begin: hold-soles
Shifts hold_soles(const Person& person, const std::array<Sole, 2>& soles, std::vector<JointPlaces>& poses, float rate, bool strides, const Shifts* first, const Shifts* last)
{
    const Poser poser(person);
    // Something that goes on for ever is looked at three times in a row, and the middle one counts.
    const int count = static_cast<int>(poses.size()) - 1, begin = strides ? count : 0, end = strides ? 3 * count : count;
    const vec3 way = strides ? vec3(poses.back()[0][3] - poses[0][0][3]) : vec3(0);
    Shifts got{};
    std::vector<JointPlaces> better = poses;
    for (size_t side = 0; side < 2; ++side) {
        const Sole& sole = soles[side];
        const auto pose = [&](int k) -> const JointPlaces& { return poses[static_cast<size_t>(strides ? k % count : k)]; };
        const auto later = [&](int k) { return strides ? way * static_cast<float>(k / count) : vec3(0); };
        std::vector<vec3> lowest;                  // of each pose the point that is lowest
        const auto point = [&](int k, size_t n) { return bent(person, pose(k), sole.points[n].second, sole.points[n].first) + later(k); };
        for (int k = 0; k <= end; ++k) {
            vec3 low(0, 1e9f, 0);
            for (size_t n = 0; n < sole.points.size(); ++n) if (const vec3 p = point(k, n); p.y < low.y) low = p;
            lowest.push_back(low);
        }
        // From this pose to the next: whether any point near the ground rests.
        std::vector<bool> stands;
        for (int k = 0; k < end; ++k) {
            float least = 1e9f;
            for (size_t n = 0; n < sole.points.size(); ++n) {
                const vec3 a = point(k, n), c = point(k + 1, n);
                if (std::min(a.y, c.y) < std::min(lowest[static_cast<size_t>(k)].y, 0.0f) + 0.025f) least = std::min(least, glm::distance(a, c));
            }
            stands.push_back(least * rate < 0.30f);
        }
        for (size_t k = 1; k + 1 < stands.size(); ++k) if (stands[k - 1] && stands[k + 1]) stands[k] = true;
        for (size_t k = 1; k + 1 < stands.size(); ++k) if (!stands[k - 1] && !stands[k + 1]) stands[k] = false;
        std::vector<vec3> shift(static_cast<size_t>(end) + 1, vec3(0));
        std::vector<bool> known(shift.size(), false);
        for (int k = 0; k < end;) {
            if (!stands[static_cast<size_t>(k)]) { ++k; continue; }
            int to = k;
            while (to < end && stands[static_cast<size_t>(to)]) ++to;
            // Of all that touches the ground one point moves least: the heel at first, the toes in the end, and while somebody turns the
            // middle of the turn. Whatever it has moved, the foot is moved back.
            const auto slid = [&](int i) {
                vec3 least(1e9f);
                for (size_t n = 0; n < sole.points.size(); ++n) {
                    const vec3 a = point(i - 1, n), b = point(i, n);
                    if (std::min(a.y - lowest[static_cast<size_t>(i) - 1].y, b.y - lowest[static_cast<size_t>(i)].y) > 0.010f) continue;
                    if (const vec3 moved = (b - a) * vec3(1, 0, 1); glm::length(moved) < glm::length(least)) least = moved;
                }
                return least;
            };
            vec3 held(0), sum(0);
            for (int i = k; i <= to; ++i) {
                if (i > k) held -= slid(i);
                shift[static_cast<size_t>(i)] = held, sum += held;
            }
            // All of it could be anywhere: where the neighbours want it, or as close to the recording as it gets.
            vec3 all = -sum / static_cast<float>(to - k + 1), more(0);
            const bool begins = !strides && k == 0 && first, ends = !strides && to == end && last;
            if (begins) all = (*first)[side] * vec3(1, 0, 1);
            else if (ends) all = (*last)[side] * vec3(1, 0, 1) - held;
            // Somebody who turns on one foot all the time: it has to slide after all.
            if (begins && ends) more = (*last)[side] * vec3(1, 0, 1) - held - all;
            for (int i = k; i <= to; ++i) shift[static_cast<size_t>(i)] += all + more * (static_cast<float>(i - k) / static_cast<float>(to - k)), shift[static_cast<size_t>(i)].y = -lowest[static_cast<size_t>(i)].y, known[static_cast<size_t>(i)] = true;
            k = to;
        }
        if (!strides && !known[0]) shift[0] = first ? (*first)[side] : vec3(0), known[0] = true;
        if (!strides && !known.back()) shift.back() = last ? (*last)[side] : vec3(0), known.back() = true;
        for (int k = begin; k <= (strides ? 2 * count : count); ++k) {
            const auto i = static_cast<size_t>(k);
            if (!known[i]) {
                size_t a = i, b = i;
                while (a > 0 && !known[a]) --a;
                while (b + 1 < known.size() && !known[b]) ++b;
                const float t = static_cast<float>(i - a) / static_cast<float>(std::max<size_t>(b - a, 1));
                shift[i] = glm::mix(shift[a], shift[b], t * t * (3 - 2 * t));
                shift[i].y = std::max(shift[i].y, -lowest[i].y);       // never into the ground
            }
            JointPlaces& at = better[static_cast<size_t>(k - begin)];
            const glm::mat4 foot = at[sole.foot], toes = at[sole.toes];
            const vec3 goal = vec3(foot[3]) + shift[i];
            poser.reach(at, sole.thigh, sole.shin, sole.foot, goal, vec3(at[sole.shin][3]) - 0.5f * (vec3(at[sole.foot][3]) + vec3(at[sole.thigh][3])));
            at[sole.foot] = foot, at[sole.toes] = toes;
            at[sole.foot][3] += glm::vec4(shift[i], 0), at[sole.toes][3] += glm::vec4(shift[i], 0);
        }
        got[side] = shift[static_cast<size_t>(begin)];
    }
    poses = std::move(better);
    return got;
}
// book-end: hold-soles
