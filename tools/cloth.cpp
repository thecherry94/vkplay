#include "cloth.h"

#include <algorithm>
#include <cmath>
#include <map>

using glm::vec3;

namespace {

constexpr vec3 kGravity(0, -9.81f, 0);
constexpr float kComesOut = 0.5f;      // metres a second: how fast cloth that is too deep in something comes out of it


// Which way a rod looks: its own direction, and up as far as that allows. A rod without a direction, or an upright one, never turns.
glm::mat3 looks(vec3 a, vec3 b)
{
    const vec3 way = b - a, side = glm::cross(vec3(0, 1, 0), way);
    if (glm::length(side) < 0.3f * glm::length(way) || glm::length(way) < 1e-6f) return glm::mat3(1);
    const vec3 z = glm::normalize(way), x = glm::normalize(side);
    return {x, glm::cross(z, x), z};
}

}   // namespace

// book-begin: cloth-cut
Cloth::Cloth(const ClothCut& cut, const ClothStuff& s) : stuff(s), at(cut.points), before(cut.points), speed(cut.points.size(), vec3(0)), light(cut.points.size(), 0), cut_points(cut.points), triangles(cut.triangles)
{
    // The sides of a triangle as the tailor cut it, seen from its first corner.
    const auto cut_out = [&](uint32_t from, uint32_t to) { return cut.looser.empty() || stuff.mistake == 632 ? at[to] - at[from] : 0.5f * (cut.looser[from] + cut.looser[to]) * (at[to] - at[from]); };
    const auto size_of = [&](uint32_t a, uint32_t b, uint32_t c) {      // from its three sides (Heron)
        const float x = glm::length(cut_out(a, b)), y = glm::length(cut_out(b, c)), z = glm::length(cut_out(c, a)), s = (x + y + z) / 2;
        return std::sqrt(std::max(s * (s - x) * (s - y) * (s - z), 1e-16f));
    };
    const auto cotangent = [&](uint32_t corner, uint32_t b, uint32_t c) {
        const float x = glm::length(cut_out(corner, b)), y = glm::length(cut_out(corner, c)), z = glm::length(cut_out(b, c));
        return (x * x + y * y - z * z) / (4 * size_of(corner, b, c));
    };
    // Each point carries a third of the triangles around it.
    std::map<std::pair<uint32_t, uint32_t>, std::vector<uint32_t>> across;   // of each edge: the points opposite
    for (const glm::uvec3& t : triangles) {
        const float third = size_of(t.x, t.y, t.z) * stuff.weight / 3;
        for (int k = 0; k < 3; ++k) {
            light[t[k]] += third;
            across[std::minmax(t[k], t[(k + 1) % 3])].push_back(t[(k + 2) % 3]);
        }
    }
    for (float& l : light) l = l > 0 ? 1 / l : 0;
    for (const auto& [e, opposite] : across) {
        edges.push_back({e.first, e.second, glm::length(at[e.first] - at[e.second]), glm::length(cut_out(e.first, e.second))});
        if (opposite.size() != 2) continue;
        // How bent two triangles are is linear in their points, if the cloth was cut flat and does not stretch
        // (Bergou and others 2006): energy = stiffness / 2 * 3 / area * |sum of share * point|^2.
        Fold f{{e.first, e.second, opposite[0], opposite[1]}, {}, 0, 0};
        // Unfolded into a plane, so that a tube wants to be flat as well.
        const float c1 = cotangent(f.p[0], f.p[1], f.p[2]), c2 = cotangent(f.p[0], f.p[1], f.p[3]), c3 = cotangent(f.p[1], f.p[0], f.p[2]), c4 = cotangent(f.p[1], f.p[0], f.p[3]);
        const float both = size_of(f.p[0], f.p[1], f.p[2]) + size_of(f.p[0], f.p[1], f.p[3]);
        f.share[0] = c3 + c4, f.share[1] = c1 + c2, f.share[2] = -c1 - c3, f.share[3] = -c2 - c4;
        f.soft = both / (3 * stuff.stiffness * (stuff.mistake == 321 ? 2.0f : 1.0f));
        if (!cut.layers.empty()) {
            const float layers = (cut.layers[f.p[0]] + cut.layers[f.p[1]] + cut.layers[f.p[2]] + cut.layers[f.p[3]]) / 4;
            f.soft /= layers, f.single = layers < 1.5f;
        }
        f.curves = 1.5f / both;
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
    // All points sorted by the drawer that their cell of space belongs to. Several cells may share a drawer; the distance tells.
    constexpr uint32_t kDrawers = 1 << 15;
    const auto cell = [&](vec3 p) { return glm::ivec3(glm::floor(p / size)); };
    const auto drawer = [](glm::ivec3 c) { return (static_cast<uint32_t>(c.x) * 73856093u ^ static_cast<uint32_t>(c.y) * 19349663u ^ static_cast<uint32_t>(c.z) * 83492791u) % kDrawers; };
    std::vector<uint32_t> first(kDrawers + 1, 0), in(at.size()), sorted(at.size());
    for (uint32_t i = 0; i < at.size(); ++i) in[i] = drawer(cell(at[i])), ++first[in[i] + 1];
    for (uint32_t d = 0; d < kDrawers; ++d) first[d + 1] += first[d];
    std::vector<uint32_t> next(first.begin(), first.end() - 1);
    for (uint32_t i = 0; i < at.size(); ++i) sorted[next[in[i]]++] = i;
    for (uint32_t i = 0; i < at.size(); ++i) {
        const glm::ivec3 c = cell(at[i]);
        for (int k = 0; k < 27; ++k) {
            const glm::ivec3 other = c + glm::ivec3(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1);
            const uint32_t d = drawer(other);
            for (uint32_t n = first[d]; n < first[d + 1]; ++n) {
                const uint32_t j = sorted[n];
                const vec3 way = at[i] - at[j], flat = cut_points[i] - cut_points[j];
                if (j > i && glm::dot(way, way) < size * size && glm::dot(flat, flat) > 3.24f * stuff.thick * stuff.thick && cell(at[j]) == other) pairs.push_back({i, j});
            }
        }
    }
}

// book-begin: cloth-step
void Cloth::go_on(const std::vector<Rod>& from, const std::vector<Rod>& to, float seconds)
{
    const float h = seconds / static_cast<float>(stuff.steps);
    std::vector<vec3> push(at.size()), sewn;
    const auto turned = [&](const Rod& r) { return stuff.mistake == 635 ? glm::mat3(1) : looks(r.a, r.b); };
    for (const Touch& pin : pins) sewn.push_back(glm::transpose(turned(from[pin.rod])) * (at[pin.point] - from[pin.rod].a));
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
        for (size_t i = 0; i < pins.size(); ++i) {
            const Rod &r0 = from[pins[i].rod], &r1 = to[pins[i].rod];
            const float t = static_cast<float>(step + 1) / static_cast<float>(stuff.steps);
            const Rod now{glm::mix(r0.a, r1.a, t), glm::mix(r0.b, r1.b, t), 0, 0};
            at[pins[i].point] = now.a + turned(now) * sewn[i];
        }
        // Edges keep their length, folds want to be flat.
        for (const Edge& e : edges) {
            const vec3 d = at[e.b] - at[e.a];
            const float length = glm::length(d), sum = light[e.a] + light[e.b];
            if (length < 1e-9f || sum == 0) continue;
            const vec3 pull = d / length * ((length - glm::mix(e.tight, e.length, loose)) / (sum + stuff.give / (h * h)));
            at[e.a] += light[e.a] * pull, at[e.b] -= light[e.b] * pull;
        }
        for (Fold& f : folds) {
            vec3 bent(0);
            float soft = f.soft / (h * h) / (loose < 1 ? 8.0f : 1.0f), sum = 0;
            for (int k = 0; k < 4; ++k) bent += f.share[k] * at[f.p[k]], sum += light[f.p[k]] * f.share[k] * f.share[k];
            if (stuff.yields > 0 && f.single && stuff.mistake != 631) {
                const vec3 along = at[f.p[1]] - at[f.p[0]], n = glm::cross(along, at[f.p[2]] - at[f.p[0]]) + glm::cross(at[f.p[3]] - at[f.p[0]], along);
                const float size = glm::length(n);
                if (size > 1e-12f) {
                    const float most = stuff.yields / f.curves, by = glm::dot(bent, n) / size - f.stays;
                    if (std::abs(by) > most) f.stays += by - std::copysign(most, by);
                    bent -= n * (f.stays / size);
                    soft *= 1 + (stuff.creased - 1) * std::min(std::abs(f.stays) / most, 1.0f);
                }
            }
            sum += soft;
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
        for (const Leash& l : leashes) {
            if (stuff.mistake == 633) break;
            const vec3 held = glm::mix(from[l.rod].a, to[l.rod].a, t1), d = at[l.point] - held;
            if (const float length = glm::length(d); length > l.metres) at[l.point] = held + d * (l.metres / length);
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
