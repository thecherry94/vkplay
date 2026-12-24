#include "cloth.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>

using glm::vec3;

namespace {

constexpr vec3 kGravity(0, -9.81f, 0);
constexpr float kComesOut = 0.5f;      // metres a second: how fast cloth that is too deep in something comes out of it

float cotangent(vec3 a, vec3 b) { return glm::dot(a, b) / std::max(glm::length(glm::cross(a, b)), 1e-12f); }
float area(vec3 a, vec3 b, vec3 c) { return 0.5f * glm::length(glm::cross(b - a, c - a)); }

int64_t cell_of(glm::ivec3 c) { return (static_cast<int64_t>(c.x + 0x80000) << 40) | (static_cast<int64_t>(c.y + 0x80000) << 20) | static_cast<int64_t>(c.z + 0x80000); }

}   // namespace

// book-begin: cloth-cut
Cloth::Cloth(const ClothCut& cut, const ClothStuff& s) : stuff(s), at(cut.points), before(cut.points), speed(cut.points.size(), vec3(0)), light(cut.points.size(), 0), cut_points(cut.points), triangles(cut.triangles)
{
    // Each point carries a third of the triangles around it.
    std::map<std::pair<uint32_t, uint32_t>, std::vector<uint32_t>> across;   // of each edge: the points opposite
    for (const glm::uvec3& t : triangles) {
        const float third = area(at[t.x], at[t.y], at[t.z]) * stuff.weight / 3;
        for (int k = 0; k < 3; ++k) {
            light[t[k]] += third;
            across[std::minmax(t[k], t[(k + 1) % 3])].push_back(t[(k + 2) % 3]);
        }
    }
    for (float& l : light) l = l > 0 ? 1 / l : 0;
    for (const auto& [e, opposite] : across) {
        edges.push_back({e.first, e.second, glm::length(at[e.first] - at[e.second])});
        if (opposite.size() != 2) continue;
        // How bent two triangles are is linear in their points, if the cloth was cut flat and does not stretch
        // (Bergou and others 2006): energy = stiffness / 2 * 3 / area * |sum of share * point|^2.
        Fold f{{e.first, e.second, opposite[0], opposite[1]}, {}, 0};
        // Unfolded into a plane, so that a tube wants to be flat as well.
        const vec3 along = at[f.p[1]] - at[f.p[0]], one = at[f.p[2]] - at[f.p[0]], other = at[f.p[3]] - at[f.p[0]], far_one = at[f.p[2]] - at[f.p[1]], far_other = at[f.p[3]] - at[f.p[1]];
        const float c1 = cotangent(along, one), c2 = cotangent(along, other), c3 = cotangent(-along, far_one), c4 = cotangent(-along, far_other);
        f.share[0] = c3 + c4, f.share[1] = c1 + c2, f.share[2] = -c1 - c3, f.share[3] = -c2 - c4;
        f.soft = (area(at[f.p[0]], at[f.p[1]], at[f.p[2]]) + area(at[f.p[0]], at[f.p[1]], at[f.p[3]])) / (3 * stuff.stiffness * (stuff.mistake == 321 ? 2.0f : 1.0f));
        if (!cut.layers.empty()) f.soft *= 4 / (cut.layers[f.p[0]] + cut.layers[f.p[1]] + cut.layers[f.p[2]] + cut.layers[f.p[3]]);
        folds.push_back(f);
    }
}
// book-end: cloth-cut

// Everything that may touch within this frame: found once, looked at in every step.
void Cloth::find_neighbours(const std::vector<Rod>& from, const std::vector<Rod>& to, float reach)
{
    touches.clear(), pairs.clear();
    for (uint32_t r = 0; r < from.size(); ++r) {
        const Rod &a = from[r], &b = to[r];
        const float wide = std::max(a.radius_a, a.radius_b) + stuff.thick + reach;
        const vec3 low = glm::min(glm::min(a.a, a.b), glm::min(b.a, b.b)) - wide, high = glm::max(glm::max(a.a, a.b), glm::max(b.a, b.b)) + wide;
        for (uint32_t i = 0; i < at.size(); ++i) {
            if (glm::all(glm::greaterThan(at[i], low)) && glm::all(glm::lessThan(at[i], high))) touches.push_back({i, r});
        }
    }
    const float size = stuff.thick * 1.6f;
    std::unordered_map<int64_t, std::vector<uint32_t>> cells;
    const auto cell = [&](vec3 p) { return glm::ivec3(glm::floor(p / size)); };
    for (uint32_t i = 0; i < at.size(); ++i) cells[cell_of(cell(at[i]))].push_back(i);
    for (uint32_t i = 0; i < at.size(); ++i) {
        const glm::ivec3 c = cell(at[i]);
        for (int k = 0; k < 27; ++k) {
            const auto found = cells.find(cell_of(c + glm::ivec3(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1)));
            if (found == cells.end()) continue;
            for (const uint32_t j : found->second) {
                if (j > i && glm::length(at[i] - at[j]) < size && glm::length(cut_points[i] - cut_points[j]) > 1.8f * stuff.thick) pairs.push_back({i, j});
            }
        }
    }
}

// book-begin: cloth-step
void Cloth::go_on(const std::vector<Rod>& from, const std::vector<Rod>& to, float seconds)
{
    const float h = seconds / static_cast<float>(stuff.steps);
    std::vector<vec3> push(at.size());
    for (int step = 0; step < stuff.steps; ++step) {
        if (step % 10 == 0) find_neighbours(from, to, 0.03f);
        // The air holds back what moves across it: half its weight times speed squared, on each triangle.
        std::fill(push.begin(), push.end(), vec3(0));
        for (const glm::uvec3& t : triangles) {
            const vec3 v = (speed[t.x] + speed[t.y] + speed[t.z]) / 3.0f, n = 0.5f * glm::cross(at[t.y] - at[t.x], at[t.z] - at[t.x]);
            const float size = glm::length(n), across = size > 0 ? glm::dot(v, n) / size : 0;
            const vec3 force = size > 0 ? -0.5f * stuff.air * std::abs(across) * across * n / 3.0f : vec3(0);
            for (int k = 0; k < 3; ++k) push[t[k]] += force;
        }
        for (size_t i = 0; i < at.size(); ++i) {
            before[i] = at[i];
            if (light[i] == 0) continue;
            speed[i] += h * (kGravity + push[i] * light[i]);
            at[i] += h * speed[i];
        }
        for (const Touch& pin : pins) at[pin.point] += (to[pin.rod].a - from[pin.rod].a) / static_cast<float>(stuff.steps);
        // Edges keep their length, folds want to be flat.
        for (const Edge& e : edges) {
            const vec3 d = at[e.b] - at[e.a];
            const float length = glm::length(d), sum = light[e.a] + light[e.b];
            if (length < 1e-9f || sum == 0) continue;
            const vec3 pull = d / length * ((length - e.length) / (sum + stuff.give / (h * h)));
            at[e.a] += light[e.a] * pull, at[e.b] -= light[e.b] * pull;
        }
        for (const Fold& f : folds) {
            vec3 bent(0);
            float sum = f.soft / (h * h);
            for (int k = 0; k < 4; ++k) bent += f.share[k] * at[f.p[k]], sum += light[f.p[k]] * f.share[k] * f.share[k];
            for (int k = 0; k < 4; ++k) at[f.p[k]] -= light[f.p[k]] * f.share[k] / sum * bent;
        }
        // Layers of cloth keep apart, and rub.
        for (const auto& [a, b] : pairs) {
            if (stuff.mistake == 323) break;
            const vec3 d = at[b] - at[a];
            const float length = glm::length(d), sum = light[a] + light[b];
            if (length >= stuff.thick || length < 1e-9f || sum == 0) continue;
            const vec3 out = d / length, slide = (at[b] - before[b]) - (at[a] - before[a]);
            const float deep = std::min(stuff.thick - length, stuff.mistake == 327 ? 1.0f : std::max(-glm::dot(slide, out), 0.0f) + kComesOut * h);
            const vec3 along = slide - out * glm::dot(slide, out);
            const vec3 by = out * deep - along * std::min(1.0f, stuff.grip * deep / std::max(glm::length(along), 1e-9f));
            at[a] -= light[a] / sum * by, at[b] += light[b] / sum * by;
            // Layers do not bounce off each other: they part no faster than they came.
            const float parts = glm::dot((at[b] - before[b]) - (at[a] - before[a]), out);
            if (parts > 0 && stuff.mistake != 327) before[a] -= light[a] / sum * std::min(parts, deep) * out, before[b] += light[b] / sum * std::min(parts, deep) * out;
        }
        // The body pushes cloth out, and takes it along as far as it grips.
        const float t0 = static_cast<float>(step) / static_cast<float>(stuff.steps), t1 = static_cast<float>(step + 1) / static_cast<float>(stuff.steps);
        for (const Touch& touch : touches) {
            if (light[touch.point] == 0) continue;
            const Rod &r0 = from[touch.rod], &r1 = to[touch.rod];
            const vec3 a = glm::mix(r0.a, r1.a, t1), b = glm::mix(r0.b, r1.b, t1), rod = b - a, p = at[touch.point];
            const float t = std::clamp(glm::dot(p - a, rod) / std::max(glm::dot(rod, rod), 1e-12f), 0.0f, 1.0f);
            const vec3 d = p - a - rod * t;
            const float away = glm::length(d), all = glm::mix(r0.radius_a, r0.radius_b, t) + 0.5f * stuff.thick - away;
            if (all <= 0 || away < 1e-9f) continue;
            const vec3 out = d / away, body = glm::mix(a, b, t) - glm::mix(glm::mix(r0.a, r1.a, t0), glm::mix(r0.b, r1.b, t0), t);
            const vec3 slide = p - before[touch.point] - (stuff.mistake == 322 ? vec3(0) : body);
            // What has moved into it in this step goes back at once. What was inside before comes out gently: otherwise the
            // edges around it would be stretched and throw the cloth away.
            const float deep = std::min(all, stuff.mistake == 327 ? 1.0f : std::max(-glm::dot(slide, out), 0.0f) + kComesOut * h);
            const vec3 along = slide - out * glm::dot(slide, out);
            at[touch.point] += out * deep - along * std::min(1.0f, stuff.grip * deep / std::max(glm::length(along), 1e-9f));
            // Where it was pushed out it goes on as fast as the body, not faster: what is moved here must not become speed.
            const float faster = glm::dot(at[touch.point] - before[touch.point] - body, out);
            if (faster > 0 && stuff.mistake != 327) before[touch.point] += std::min(faster, deep) * out;
        }
        for (size_t i = 0; i < at.size(); ++i) speed[i] = (at[i] - before[i]) / h;
        const float lost = 0.5f * (1 - std::exp(-stuff.calm * h));
        for (const Edge& e : edges) {
            const vec3 differs = lost * (speed[e.b] - speed[e.a]);
            const float sum = light[e.a] + light[e.b];
            if (sum > 0) speed[e.a] += light[e.a] / sum * differs, speed[e.b] -= light[e.b] / sum * differs;
        }
    }
}
// book-end: cloth-step

float Cloth::longest_stretch() const
{
    float most = 0;
    for (const Edge& e : edges) most = std::max(most, glm::length(at[e.a] - at[e.b]) / e.length);
    return most;
}
