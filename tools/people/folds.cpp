#include "folds.h"

#include "../paint.h"
#include "../ray_scene.h"

#include "base/share_work.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <utility>

using glm::ivec3, glm::mat4, glm::vec2, glm::vec3, glm::vec4;

namespace {

// Corners less than a fiftieth of a millimetre apart are one point.
std::vector<uint32_t> points_of(const MeshData& mesh, uint32_t& count)
{
    constexpr float kSame = 2e-5f, kCell = 1e-3f;
    std::map<std::tuple<int, int, int>, std::vector<uint32_t>> cells;
    std::vector<uint32_t> point(mesh.vertices.size());
    count = 0;
    for (uint32_t i = 0; i < mesh.vertices.size(); ++i) {
        const vec3 p = mesh.vertices[i].position;
        const ivec3 low(glm::floor((p - kSame) / kCell)), high(glm::floor((p + kSame) / kCell));
        uint32_t same = ~0u;
        for (int x = low.x; x <= high.x; ++x) for (int y = low.y; y <= high.y; ++y) for (int z = low.z; z <= high.z; ++z) {
            const auto cell = cells.find({x, y, z});
            if (cell == cells.end()) continue;
            for (const uint32_t o : cell->second) if (o < same && glm::distance(mesh.vertices[o].position, p) < kSame) same = o;
        }
        point[i] = same == ~0u ? count++ : point[same];
        const ivec3 c(glm::floor(p / kCell));
        cells[{c.x, c.y, c.z}].push_back(i);
    }
    return point;
}

float height_at(const std::vector<float>& picture, uint32_t side, vec2 uv)
{
    const vec2 p = glm::clamp(uv * static_cast<float>(side) - 0.5f, vec2(0), vec2(static_cast<float>(side) - 1.001f));
    const uint32_t x = static_cast<uint32_t>(p.x), y = static_cast<uint32_t>(p.y);
    const vec2 f = p - vec2(x, y);
    const auto at = [&](uint32_t u, uint32_t v) { return picture[static_cast<size_t>(v) * side + u]; };
    return glm::mix(glm::mix(at(x, y), at(x + 1, y), f.x), glm::mix(at(x, y + 1), at(x + 1, y + 1), f.x), f.y);
}

// Half of one and half of the other, on at most four joints.
Hold between(const Hold& a, const Hold& b)
{
    std::vector<std::pair<float, int>> all;
    for (const Hold& h : {a, b}) for (int k = 0; k < 4; ++k) {
        if (h.weights[k] == 0) continue;
        const auto known = std::find_if(all.begin(), all.end(), [&](const auto& x) { return x.second == h.joints[k]; });
        if (known != all.end()) known->first += 0.5f * h.weights[k];
        else all.push_back({0.5f * h.weights[k], h.joints[k]});
    }
    std::sort(all.begin(), all.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
    all.resize(std::min<size_t>(all.size(), 4));
    Hold out{glm::ivec4(0), vec4(0)};
    float sum = 0;
    for (const auto& [weight, joint] : all) sum += weight;
    for (size_t k = 0; k < all.size(); ++k) out.joints[static_cast<int>(k)] = all[k].second, out.weights[static_cast<int>(k)] = all[k].first / sum;
    return out;
}

vec3 bent_by(const Bends& pose, const Hold& hold, vec3 place)
{
    vec3 sum(0);
    for (int k = 0; k < 4; ++k) if (hold.weights[k] != 0) sum += hold.weights[k] * vec3(pose[static_cast<size_t>(hold.joints[k])] * vec4(place, 1));
    return sum;
}

using Edge = std::pair<uint32_t, uint32_t>;
Edge edge(uint32_t a, uint32_t b) { return {std::min(a, b), std::max(a, b)}; }

// A picture of the body at rest that rays can be sent into. The number of a triangle's first index is RayTriangle::first_index.
struct Solid {
    ModelData model;
    RayScene rays;
};
void solid_of(Solid& s, const std::vector<vec3>& places, const std::vector<uint32_t>& indices)
{
    s.model.vertices.assign(places.size(), {});
    for (size_t i = 0; i < places.size(); ++i) s.model.vertices[i].position = places[i];
    s.model.indices = indices;
    s.model.primitives = {{0, static_cast<uint32_t>(indices.size()), 0, static_cast<uint32_t>(places.size()), 0, {}, {}}};
    s.model.materials.resize(1);
    s.model.instances.assign(1, {});
    s.rays = ray_scene_build(s.model);
}

}   // namespace

Pattern pattern_of(const MeshData& mesh, uint32_t side)
{
    std::vector<vec3> places;
    std::vector<vec2> uvs;
    for (const Vertex& v : mesh.vertices) places.push_back(v.position), uvs.push_back(v.uv);
    return pattern_of(places, uvs, mesh.indices, side);
}

// ---- Cutting -------------------------------------------------------------------------------------------

// book-begin: cut
Worn cut(const BentPart& cloth, const Pattern& pattern, const std::vector<char>& folds, const std::vector<float>& height, const std::vector<const BentPart*>& others, const FoldRules& rules)
{
    Worn w{cloth, 0, 0, {}, pattern.of_corner, {}, {}};
    MeshData& mesh = w.part.mesh;
    uint32_t points = 0;
    MeshData all = mesh;
    for (const BentPart* o : others) all.vertices.insert(all.vertices.end(), o->mesh.vertices.begin(), o->mesh.vertices.end());
    std::vector<uint32_t> point = points_of(all, points);
    std::vector<char> still(points, 0);                      // shoes; and where cloth ends at a wrist or a neck, nothing moves
    for (size_t i = mesh.vertices.size(); i < point.size(); ++i) still[point[i]] = 1;
    for (size_t i = 0; i < mesh.vertices.size() && rules.mistake != kBreakShoes; ++i) if (!folds[w.piece[i]]) still[point[i]] = 1;
    w.point.assign(point.begin(), point.begin() + static_cast<ptrdiff_t>(mesh.vertices.size()));
    w.out.assign(points, vec3(0));
    for (size_t i = 0; i < w.point.size(); ++i) w.out[w.point[i]] += mesh.vertices[i].normal;
    for (vec3& n : w.out) n = glm::length(n) > 0.01f ? glm::normalize(n) : vec3(0);
    const auto place = [&](uint32_t corner) { return mesh.vertices[corner].position; };
    // How much further out the middle of an edge lies than a straight line, if its ends face different ways: an eighth of its length times how far they turn.
    const auto bulge = [&](uint32_t a, uint32_t b) {
        const vec3 along = place(b) - place(a), n = w.out[w.point[a]], m = w.out[w.point[b]];
        return glm::dot(n, m) > 0.3f ? (glm::dot(m, along) * m - glm::dot(n, along) * n) / 8.0f : vec3(0);
    };
    const auto off = [&](uint32_t a, uint32_t b) {
        const vec2 from = mesh.vertices[a].uv, to = mesh.vertices[b].uv;
        const float first = height_at(height, pattern.side, from), last = height_at(height, pattern.side, to);
        float worst = glm::length(bulge(a, b));
        for (const float t : {0.25f, 0.5f, 0.75f}) worst = std::max(worst, std::abs(height_at(height, pattern.side, glm::mix(from, to, t)) - glm::mix(first, last, t)));
        return worst;
    };
    for (int round = 0; round < 4; ++round) {
        // Both sides of a seam are asked, and both are cut if one of them wants it: or a gap would open between them.
        std::map<Edge, uint32_t> middle_point;
        std::map<Edge, uint32_t> middle;                     // the same by corners
        const auto key = [&](uint32_t a, uint32_t b) { return rules.mistake == kBreakOneSide ? edge(a, b) : edge(w.point[a], w.point[b]); };
        for (size_t t = 0; t < mesh.indices.size(); t += 3) for (size_t k = 0; k < 3; ++k) {
            const uint32_t a = mesh.indices[t + k], b = mesh.indices[t + (k + 1) % 3];
            if (still[w.point[a]] && still[w.point[b]]) continue;
            if (glm::distance(place(a), place(b)) > rules.shortest && off(a, b) > rules.off) middle_point.try_emplace(key(a, b), ~0u);
        }
        if (middle_point.empty()) break;
        const auto cut_edge = [&](uint32_t a, uint32_t b) {
            const auto wanted = middle_point.find(key(a, b));
            if (wanted == middle_point.end()) return ~0u;
            const auto [known, is_new] = middle.try_emplace(edge(a, b), static_cast<uint32_t>(mesh.vertices.size()));
            if (!is_new) return known->second;
            if (a > b) std::swap(a, b);
            const Vertex u = mesh.vertices[a], v = mesh.vertices[b];
            Vertex m{0.5f * (u.position + v.position) + bulge(a, b), u.normal + v.normal, 0.5f * (u.uv + v.uv)};
            m.normal = glm::length(m.normal) > 0.01f ? glm::normalize(m.normal) : u.normal;
            Hold hold = between(w.part.holds[a], w.part.holds[b]);
            if (wanted->second == ~0u) {
                wanted->second = static_cast<uint32_t>(w.out.size());
                const vec3 n = w.out[w.point[a]] + w.out[w.point[b]];
                w.out.push_back(glm::length(n) > 0.01f ? glm::normalize(n) : w.out[w.point[a]]), still.push_back(0);
            } else {
                // The other side of the seam: the very same place on the very same joints.
                for (uint32_t i = static_cast<uint32_t>(mesh.vertices.size()); i-- > 0;) if (w.point[i] == wanted->second) { m.position = place(i), hold = w.part.holds[i]; break; }
            }
            mesh.vertices.push_back(m), w.part.holds.push_back(hold), w.point.push_back(wanted->second), w.piece.push_back(w.piece[a]);
            return known->second;
        };
        std::vector<uint32_t> now;
        for (size_t t = 0; t < mesh.indices.size(); t += 3) {
            const uint32_t c[3] = {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]};
            const uint32_t m[3] = {cut_edge(c[0], c[1]), cut_edge(c[1], c[2]), cut_edge(c[2], c[0])};
            const int cuts = (m[0] != ~0u) + (m[1] != ~0u) + (m[2] != ~0u);
            const auto add = [&](uint32_t x, uint32_t y, uint32_t z) { now.insert(now.end(), {x, y, z}); };
            if (cuts == 0) add(c[0], c[1], c[2]);
            if (cuts == 3) add(c[0], m[0], m[2]), add(m[0], c[1], m[1]), add(m[2], m[1], c[2]), add(m[0], m[1], m[2]);
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = c[k], b = c[(k + 1) % 3], d = c[(k + 2) % 3], ab = m[k], bd = m[(k + 1) % 3], da = m[(k + 2) % 3];
                if (cuts == 1 && ab != ~0u) add(a, ab, d), add(ab, b, d);
                if (cuts != 2 || da != ~0u) continue;
                add(ab, b, bd);
                if (glm::distance(place(ab), place(d)) < glm::distance(place(a), place(bd))) add(a, ab, d), add(ab, bd, d);
                else add(a, ab, bd), add(a, bd, d);
            }
        }
        mesh.indices = std::move(now);
    }
    w.corners = mesh.vertices.size(), w.triangles = mesh.indices.size() / 3;
    // A point at a seam has a height on both sides, which are nearly the same.
    w.height.assign(w.out.size(), 0);
    std::vector<float> times(w.out.size(), 0);
    for (size_t i = 0; i < w.corners; ++i) w.height[w.point[i]] += height_at(height, pattern.side, mesh.vertices[i].uv), ++times[w.point[i]];
    for (size_t p = 0; p < w.height.size(); ++p) w.height[p] = still[p] || times[p] == 0 ? 0 : w.height[p] / times[p];
    // The rest of the body comes behind the cloth.
    uint32_t pieces = pattern.pieces;
    size_t before = pattern.of_corner.size();
    for (const BentPart* o : others) {
        const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
        for (size_t i = 0; i < o->mesh.vertices.size(); ++i) {
            mesh.vertices.push_back(o->mesh.vertices[i]), w.part.holds.push_back(o->holds[i]);
            w.point.push_back(point[before + i]), w.piece.push_back(pieces);
        }
        for (const uint32_t i : o->mesh.indices) mesh.indices.push_back(first + i);
        before += o->mesh.vertices.size(), ++pieces;
    }
    return w;
}
// book-end: cut

BentPart cloth_of(const Worn& w)
{
    BentPart out{w.part.material, {}, {}};
    std::vector<uint32_t> number(w.corners, ~0u);
    for (size_t k = 0; k < 3 * w.triangles; ++k) {
        const uint32_t i = w.part.mesh.indices[k];
        if (number[i] == ~0u) number[i] = static_cast<uint32_t>(out.mesh.vertices.size()), out.mesh.vertices.push_back(w.part.mesh.vertices[i]), out.holds.push_back(w.part.holds[i]);
        out.mesh.indices.push_back(number[i]);
    }
    return out;
}

// ---- What is worn above what ---------------------------------------------------------------------------

Bends bends_of(const Person& person, const JointPlaces& places)
{
    Bends out;
    for (size_t j = 0; j < places.size(); ++j) out.push_back(places[j] * glm::inverse(person.joints[j].bind));
    return out;
}

namespace {

// A body in a pose, and rays into it.
struct Posed {
    std::vector<vec3> places;
    Solid solid;
    std::vector<RayHit> hits;                                // of the last ray, from inside to outside
};
void pose_body(Posed& p, const Worn& w, const std::vector<vec3>& at_rest, const Bends& pose)
{
    p.places.clear();
    for (size_t i = 0; i < at_rest.size(); ++i) p.places.push_back(bent_by(pose, w.part.holds[i], at_rest[i]));
    solid_of(p.solid, p.places, w.part.mesh.indices);
}
constexpr float kReach = 0.060f, kThrough = 0.025f;          // metres: layers further apart, or that have crossed by more, are none
// What faces the same way on the line through a corner: found(first index of a triangle, weights, metres that it lies further out than the corner, straight across).
template <typename Found>
void along_line(Posed& p, const Worn& w, uint32_t corner, vec3 out, const Found& found)
{
    ray_all(p.solid.rays, p.places[corner] - kReach * out, out, 0, 2 * kReach, p.hits);
    const std::vector<RayTriangle>& triangles = p.solid.rays.triangles;
    std::sort(p.hits.begin(), p.hits.end(), [&](const RayHit& a, const RayHit& b) { return a.t != b.t ? a.t < b.t : triangles[a.triangle].first_index < triangles[b.triangle].first_index; });
    for (const RayHit& hit : p.hits) {
        const RayTriangle& t = triangles[hit.triangle];
        const vec3 across = glm::cross(t.e1, t.e2);
        const float same = glm::dot(across, out) / std::max(glm::length(across), 1e-12f);
        if (same < 0.5f || w.piece[w.part.mesh.indices[t.first_index]] == w.piece[corner]) continue;
        found(t.first_index, vec3(1 - hit.u - hit.v, hit.u, hit.v), (hit.t - kReach) * same);
    }
}
std::vector<vec3> places_of(const Worn& w)
{
    std::vector<vec3> out;
    for (const Vertex& v : w.part.mesh.vertices) out.push_back(v.position);
    return out;
}

// How far apart two layers are in a pose; less than 0: what is worn below comes through.
struct Gap {
    float metres = 1;                                        // 1: they do not lie on each other here
    uint32_t first = 0;                                      // the triangle of the other layer
    vec3 weights = {};
};
// All that a line finds of the other layer. A collar lies on itself, so there may be several.
std::vector<Gap> gaps_of(Posed& p, const Worn& w, const Layered& l, const Bends& pose)
{
    const vec3 rest = w.part.mesh.vertices[l.corner].position, out = w.out[w.point[l.corner]];
    const vec3 turned = bent_by(pose, w.part.holds[l.corner], rest + out) - bent_by(pose, w.part.holds[l.corner], rest);
    std::vector<Gap> all;
    if (glm::length(turned) < 0.1f) return all;
    along_line(p, w, l.corner, glm::normalize(turned), [&](uint32_t first, vec3 weights, float further) {
        const float metres = l.below ? further : -further;
        if (w.piece[w.part.mesh.indices[first]] == l.other && metres > -kThrough) all.push_back({metres, first, weights});
    });
    return all;
}
// The one that is closest to a distance.
Gap closest(const std::vector<Gap>& all, float metres)
{
    Gap best;
    for (const Gap& g : all) if (best.metres == 1 || std::abs(g.metres - metres) < std::abs(best.metres - metres)) best = g;
    return best;
}

}   // namespace

// book-begin: layers
// From each corner a line goes inwards and outwards, and notes what else is there that faces the same way. Two pieces that lie on each other may touch or cross, so
// a single line cannot tell which is worn above. All lines between them vote, each with the distance it found.
std::vector<Layered> layers_of(const Worn& w, uint32_t mistake)
{
    constexpr float kCovers = 0.012f;                        // a layer further below than that has nothing to say
    Posed body;
    body.places = places_of(w);
    solid_of(body.solid, body.places, w.part.mesh.indices);
    // Where two pieces are sewn together they touch, and neither is above.
    std::vector<Edge> sewn;                                  // points and the pieces that have them
    for (size_t i = 0; i < w.point.size(); ++i) sewn.push_back({w.point[i], w.piece[i]});
    std::sort(sewn.begin(), sewn.end());
    std::map<Edge, double> votes;                            // of two pieces: above 0 if the first is worn below
    std::vector<Layered> all;
    for (uint32_t i = 0; i < w.part.mesh.vertices.size(); ++i) {
        const vec3 out = w.out[w.point[i]];
        if (out == vec3(0)) continue;
        std::vector<uint32_t> seen;
        along_line(body, w, i, out, [&](uint32_t first, vec3, float further) {
            const uint32_t other = w.piece[w.part.mesh.indices[first]];
            if (further < -kCovers || std::find(seen.begin(), seen.end(), other) != seen.end() || (mistake != kBreakSewn && std::binary_search(sewn.begin(), sewn.end(), Edge{w.point[i], other}))) return;
            seen.push_back(other), all.push_back({i, other, false});
            votes[edge(w.piece[i], other)] += w.piece[i] < other ? further : -further;
        });
    }
    for (Layered& l : all) l.below = (votes[edge(w.piece[l.corner], l.other)] > 0) == (w.piece[l.corner] < l.other);
    return all;
}
// book-end: layers

void keep_apart(Worn& w, const std::vector<Layered>& layers, const std::vector<Bends>& poses)
{
    constexpr float kClose = 0.004f, kTouches = -0.006f;     // metres: what usually comes through by more than that is meant to
    const std::vector<vec3> flat = places_of(w);
    std::vector<std::vector<std::vector<Gap>>> gaps(poses.size());      // [pose][layer]
    share_work(static_cast<uint32_t>(poses.size()), work_threads(), [&](uint32_t k) {
        Posed body;
        pose_body(body, w, flat, poses[k]);
        for (const Layered& l : layers) gaps[k].push_back(gaps_of(body, w, l, poses[k]));
    });
    std::vector<float> lowest(w.height.size(), -1), highest(w.height.size(), 1);
    const auto below = [&](uint32_t point, float most) { highest[point] = std::min(highest[point], most); };
    const auto above = [&](uint32_t point, float least) { lowest[point] = std::max(lowest[point], least); };
    for (size_t n = 0; n < layers.size(); ++n) {
        const uint32_t corner = w.point[layers[n].corner];
        std::vector<float> all;
        for (const std::vector<std::vector<Gap>>& of_pose : gaps) for (const Gap& g : of_pose[n]) {
            if (&g == &of_pose[n][0]) all.push_back(closest(of_pose[n], 0).metres);
            const float half = 0.5f * std::max(g.metres - kClose, 0.0f);       // each of the two gets half of the room between them
            layers[n].below ? below(corner, half) : above(corner, -half);
            for (int k = 0; k < 3; ++k) if (g.weights[k] > 0.01f) {
                const uint32_t point = w.point[w.part.mesh.indices[g.first + static_cast<uint32_t>(k)]];
                layers[n].below ? above(point, -half) : below(point, half);
            }
        }
        if (!layers[n].below || all.empty()) continue;
        // Closer than that in most poses: in with it. A single odd pose shall not dent a skirt.
        std::sort(all.begin(), all.end());
        const float usual = all[all.size() / 10];
        if (usual > kTouches) below(corner, usual - kClose);
    }
    for (size_t i = 0; i < w.corners; ++i) {
        float& h = w.height[w.point[i]];
        h = std::max(std::min(h, highest[w.point[i]]), lowest[w.point[i]]);
    }
}

std::vector<vec3> shape(Worn& w)
{
    std::vector<vec3> flat;
    for (size_t i = 0; i < w.part.mesh.vertices.size(); ++i) {
        vec3& place = w.part.mesh.vertices[i].position;
        flat.push_back(place);
        if (i < w.corners) place += w.height[w.point[i]] * w.out[w.point[i]];
    }
    return flat;
}

std::vector<Through> comes_through(const Worn& w, const std::vector<vec3>& flat, const std::vector<Layered>& layers, const std::vector<Bends>& poses)
{
    constexpr float kFoldsAtMost = 0.030f;                   // metres, of two layers together
    const std::vector<vec3> folded = places_of(w);
    std::vector<Through> worst(poses.size());
    share_work(static_cast<uint32_t>(poses.size()), work_threads(), [&](uint32_t k) {
        Posed now, before;
        pose_body(now, w, folded, poses[k]), pose_body(before, w, flat, poses[k]);
        for (const Layered& l : layers) {
            const std::vector<Gap> were = gaps_of(before, w, l, poses[k]);
            for (const Gap& g : gaps_of(now, w, l, poses[k])) {
                if (were.empty() || -g.metres <= worst[k].metres) continue;
                const float was = closest(were, g.metres).metres, more = -g.metres - std::max(-was, 0.0f);
                if (was - g.metres > kFoldsAtMost) continue;      // no fold does that: the line goes past the rim of a layer and meets something else
                if (more > worst[k].metres) worst[k] = {more, k, l.corner, g.first};
            }
        }
    });
    std::stable_sort(worst.begin(), worst.end(), [](const Through& a, const Through& b) { return a.metres > b.metres; });
    return worst;
}

void flatten(Worn& w, const Through& at)
{
    w.height[w.point[at.corner]] = 0;
    for (uint32_t k = 0; k < 3; ++k) w.height[w.point[w.part.mesh.indices[at.first + k]]] = 0;
}
