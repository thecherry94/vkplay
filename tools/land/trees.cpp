// Trees that grow. A crown is a number of clouds, each at the end of a bough, with gaps between them through which one sees the sky:
// that, more than any leaf, makes a tree look like one. The wood finds its way to all of it by itself (Runions and others, "Modeling Trees with a Space
// Colonization Algorithm", 2007): marks are strewn where leaves shall be, each pulls at the nearest piece of wood, and goes once that has come close.
// How thick a branch is follows from how many ends hang on it.
#include "land.h"

#include <algorithm>
#include <cmath>

namespace land {

//                         name    bark    leaves          height from radius widest lobes tips lobe leaf  leaves shoot droop thick
const TreeKind kLime = {"lime", "bark", "lime leaves", 15.5f, 3.0f, 6.0f, 0.36f, 64, 112, 1.50f, 0.098f, 11, 0.36f, 0.6f, 0.40f};

namespace {

// How far the crown reaches at a height, 0 its lower edge to 1 the top, as a share of its radius.
float reaches(const TreeKind& k, float t)
{
    if (t < 0 || t > 1) return 0;
    if (t < k.widest) return 0.5f + 0.5f * std::sin(kPi / 2 * t / k.widest);
    return std::pow(std::cos(kPi / 2 * (t - k.widest) / (1 - k.widest)), 0.72f);
}

// Wood grows until it has been near all marks. Of two places at the same distance a mark pulls at the lower one: branches rise.
void colonise(Tree& t, std::vector<vec3> marks, float step, float reached, float rising, Rng& rng)
{
    std::vector<int> nearest(marks.size(), 0);
    std::vector<float> cost(marks.size(), 1e9f);
    size_t seen = 0;
    for (int round = 0; round < 400 && !marks.empty(); ++round) {
        for (size_t m = 0; m < marks.size(); ++m) {
            for (size_t n = seen; n < t.nodes.size(); ++n) {
                const vec3 way = marks[m] - t.nodes[n];
                const float far = glm::length(way), c = far * (1 + rising * std::max(0.0f, 0.6f - way.y / std::max(far, 1e-6f)));
                if (c < cost[m]) cost[m] = c, nearest[m] = static_cast<int>(n);
            }
        }
        seen = t.nodes.size();
        std::vector<std::pair<int, vec3>> pulls;
        size_t kept = 0;
        for (size_t m = 0; m < marks.size(); ++m) {
            const vec3 way = marks[m] - t.nodes[static_cast<size_t>(nearest[m])];
            if (glm::length(way) < reached) continue;
            pulls.push_back({nearest[m], glm::normalize(way)});
            marks[kept] = marks[m], cost[kept] = cost[m], nearest[kept] = nearest[m], ++kept;
        }
        marks.resize(kept), cost.resize(kept), nearest.resize(kept);
        std::ranges::stable_sort(pulls, {}, &std::pair<int, vec3>::first);
        for (size_t i = 0; i < pulls.size();) {
            const int from = pulls[i].first;
            vec3 sum(0);
            for (; i < pulls.size() && pulls[i].first == from; ++i) sum += pulls[i].second;
            const vec3 at = t.nodes[static_cast<size_t>(from)];
            const vec3 to = at + step * glm::normalize(glm::normalize(sum + vec3(1e-4f)) + 0.22f * anywhere_on_ball(rng));
            // Two marks on opposite sides would pull the same twig out of the same place for ever.
            bool there = false;
            for (size_t n = t.nodes.size(); n-- > 0 && !there && n + 4000 > t.nodes.size();) there = t.below[n] == from && glm::distance(t.nodes[n], to) < 0.4f * step;
            if (there) continue;
            t.nodes.push_back(to), t.below.push_back(from);
        }
        if (t.nodes.size() == seen) break;
    }
}

}   // namespace

// book-begin: grow
Tree grow(const TreeKind& k, uint64_t seed)
{
    Rng rng(seed);
    Tree t{.kind = k};
    const float crown = k.height - k.crown_from;

    // The trunk: never quite straight, and lost among the boughs above the middle of the crown.
    const vec3 lean = 0.05f * anywhere_on_ball(rng);
    const float bend = rng.in(0, 9);
    for (float y = -0.4f; y < k.crown_from + 0.55f * crown; y += 0.35f) {
        const float s = std::max(y, 0.0f) / k.height;
        t.nodes.push_back({lean.x * y + 0.35f * s * std::sin(5 * s + bend), y, lean.z * y + 0.35f * s * std::cos(4 * s + bend)});
        t.below.push_back(static_cast<int>(t.nodes.size()) - 2);
    }

    // The clouds of leaves, as far from each other as they can be.
    struct Lobe { vec3 at; float radius; };
    std::vector<Lobe> lobes = {{vec3(0, k.height - 0.8f * k.lobe, 0), 0.8f * k.lobe}};
    const uint32_t shape = rng.next();
    const auto edge = [&](float high, float a) {      // nothing grows as round as a formula
        return k.radius * reaches(k, high) * (1 + 0.22f * noise3(vec3(1.3f * std::cos(a), 2.2f * high, 1.3f * std::sin(a)), shape));
    };
    while (static_cast<int>(lobes.size()) < k.lobes) {
        Lobe best{};
        float freest = -1;
        for (int tries = 0; tries < 24; ++tries) {
            const float high = rng.in(0.04f, 0.93f), a = rng.in(0, 2 * kPi), size = k.lobe * rng.in(0.72f, 1.28f) * (1.08f - 0.35f * high);
            const float out = std::max(edge(high, a) - 0.75f * size, 0.0f) * (rng.unit() < 0.18f ? rng.in(0.35f, 0.8f) : rng.in(0.9f, 1.0f));
            const vec3 at(out * std::cos(a), k.crown_from + crown * high, out * std::sin(a));
            float free = 1e9f;
            for (const Lobe& l : lobes) free = std::min(free, glm::distance(l.at, at) / (l.radius + size));
            if (free > freest) freest = free, best = {at, size};
        }
        lobes.push_back(best);
    }

    // First boughs to all of them, then branches into each.
    std::vector<vec3> marks;
    for (const Lobe& l : lobes) marks.push_back(l.at - vec3(0, 0.35f * l.radius, 0));
    colonise(t, marks, 0.32f, 0.5f, 1.6f, rng);
    marks.clear();
    for (const Lobe& l : lobes) {
        for (int i = 0; i < k.tips; ++i) {
            const vec3 way = anywhere_on_ball(rng);
            const float flat = way.y < 0 ? 0.62f : 0.88f;           // a cloud is flat below, where it is dark
            marks.push_back(l.at + vec3(1, flat, 1) * way * (l.radius * std::cbrt(rng.in(0.16f, 1))));
        }
    }
    colonise(t, marks, 0.17f, 0.20f, 0.35f, rng);

    // Wood takes the straighter way.
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<vec3> sum(t.nodes.size(), vec3(0));
        std::vector<int> ends(t.nodes.size(), 0);
        for (size_t n = 1; n < t.nodes.size(); ++n) sum[static_cast<size_t>(t.below[n])] += t.nodes[n], ++ends[static_cast<size_t>(t.below[n])];
        const std::vector<vec3> was = t.nodes;
        for (size_t n = 2; n < t.nodes.size(); ++n) if (ends[n] > 0) t.nodes[n] = 0.5f * was[n] + 0.25f * was[static_cast<size_t>(t.below[n])] + 0.25f * sum[n] / static_cast<float>(ends[n]);
    }

    // Leonardo's rule: a branch is as thick as all together that it divides into.
    constexpr float kRule = 2.2f, kEnd = 0.0022f;
    t.radius.assign(t.nodes.size(), 0);
    for (size_t n = t.nodes.size(); n-- > 0;) {
        t.radius[n] = std::pow(t.radius[n] + std::pow(kEnd, kRule), 1 / kRule);
        if (n > 0) t.radius[static_cast<size_t>(t.below[n])] += std::pow(t.radius[n], kRule);
    }
    // Counted ends alone make a thin trunk or thick twigs. So thick wood is given what this tree is known to have.
    const float grown = std::log(k.thick / 0.006f) / std::log(t.radius[2] / 0.006f);
    for (float& r : t.radius) if (r > 0.006f) r = 0.006f * std::pow(r / 0.006f, grown);

    // Shoots: one at each end, and along whatever is thin, to the left and to the right in turns.
    std::vector<uint8_t> goes_on(t.nodes.size(), 0);
    for (size_t n = 1; n < t.nodes.size(); ++n) goes_on[static_cast<size_t>(t.below[n])] = 1;
    const vec3 middle(0, k.crown_from + 0.35f * crown, 0);
    int turn = 0;
    for (size_t n = 1; n < t.nodes.size(); ++n) {
        if (t.radius[n] > 0.0075f) continue;
        const vec3 along = glm::normalize(t.nodes[n] - t.nodes[static_cast<size_t>(t.below[n])]), out = glm::normalize(t.nodes[n] - middle);
        const vec3 up = glm::normalize(vec3(0, 1, 0) + 0.35f * out + 0.35f * anywhere_on_ball(rng));
        vec3 way = along;
        if (goes_on[n]) way = glm::vec3(glm::rotate(mat4(1), (turn++ % 2 ? 0.95f : -0.95f) + rng.in(-0.3f, 0.3f), up) * glm::vec4(along, 0));
        way = glm::normalize(way + 0.35f * out + vec3(0, -0.12f, 0) + 0.2f * anywhere_on_ball(rng));
        t.shoots.push_back({frame(t.nodes[n], way, up, rng.in(0.82f, 1.15f)), static_cast<int>(rng.next() % kShoots)});
    }
    return t;
}
// book-end: grow

MeshData wood(const Tree& t, const Detail& detail)
{
    const size_t count = t.nodes.size();
    std::vector<int> main(count, -1);           // where the thickest branch goes on
    for (size_t n = 1; n < count; ++n) {
        int& best = main[static_cast<size_t>(t.below[n])];
        if (best < 0 || t.radius[n] > t.radius[static_cast<size_t>(best)]) best = static_cast<int>(n);
    }
    MeshData all;
    for (size_t first = 0; first < count; ++first) {
        const int from = t.below[first];
        if (from >= 0 && main[static_cast<size_t>(from)] == static_cast<int>(first)) continue;      // part of the branch it goes on from
        if (t.radius[first] < detail.thinnest) continue;
        std::vector<vec3> path;
        std::vector<float> thick;
        if (from >= 0) path.push_back(t.nodes[static_cast<size_t>(from)]), thick.push_back(std::min(1.25f * t.radius[first], t.radius[static_cast<size_t>(from)]));
        for (int n = static_cast<int>(first); n >= 0 && t.radius[static_cast<size_t>(n)] >= detail.thinnest; n = main[static_cast<size_t>(n)]) {
            const vec3 at = t.nodes[static_cast<size_t>(n)];
            const float r = t.radius[static_cast<size_t>(n)];
            // What is nearly straight needs no ring here. The last one always stays.
            if (path.size() > 1) {
                const vec3 a = path[path.size() - 2], b = path.back();
                const float off = glm::length(glm::cross(b - a, at - a)) / std::max(glm::distance(a, at), 1e-6f);
                if (off < 0.12f * r + 0.004f && glm::distance(a, at) < 9 * r + 0.25f) path.pop_back(), thick.pop_back();
            }
            path.push_back(at), thick.push_back(r);
        }
        if (path.size() < 2) continue;
        const float r0 = thick[from >= 0 ? 1 : 0];
        const int sides = std::min(r0 > 0.12f ? 14 : r0 > 0.04f ? 8 : r0 > 0.012f ? 5 : 3, detail.most_sides);
        MeshData m;
        vec3 side = glm::normalize(glm::cross(path[1] - path[0], vec3(0.31f, 0.2f, 0.93f)));
        float along = 0;
        const float around = r0 > 0.1f ? std::max(std::round(2 * kPi * r0), 1.0f) : 2 * kPi * r0;       // metres that the picture of the bark covers
        for (size_t i = 0; i < path.size(); ++i) {
            const vec3 d = glm::normalize(path[std::min(i + 1, path.size() - 1)] - path[i > 0 ? i - 1 : 0]);
            side = glm::normalize(side - d * glm::dot(side, d));
            const vec3 across = glm::cross(d, side);
            if (i > 0) along += glm::distance(path[i], path[i - 1]);
            for (int s = 0; s <= sides; ++s) {
                const float a = 2 * kPi * static_cast<float>(s % sides) / static_cast<float>(sides);
                float r = thick[i];
                if (from < 0) {                 // roots begin where the trunk ends
                    const float low = std::exp(-std::max(path[i].y, 0.0f) / 0.42f);
                    r *= 1 + low * (0.30f + 0.26f * std::sin(5 * a + 1)) + 0.06f * std::sin(3 * a + 2 * path[i].y);
                }
                const vec3 out = side * std::cos(a) + across * std::sin(a);
                m.vertices.push_back({path[i] + out * r, out, {around * static_cast<float>(s) / static_cast<float>(sides), along}});
            }
        }
        const auto row = static_cast<uint32_t>(sides + 1);
        for (uint32_t i = 0; i + 1 < static_cast<uint32_t>(path.size()); ++i) {
            for (uint32_t s = 0; s < static_cast<uint32_t>(sides); ++s) {
                const uint32_t a = i * row + s, b = a + 1, c = a + row, e = c + 1;
                m.indices.insert(m.indices.end(), {a, b, e, a, e, c});
            }
        }
        append(all, m);
    }
    return all;
}

// A leaf lies along +X from its stalk to its tip, its upper side to +Y. Folded a little along the middle, and its tip hangs.
static void leaf(MeshData& to, const mat4& at, float length, int picture, int triangles)
{
    struct Point { float x, z; };
    static constexpr Point six[] = {{0, 0}, {0.5f, 0}, {1, 0}, {0.10f, 0.34f}, {0.48f, 0.46f}, {0.10f, -0.34f}, {0.48f, -0.46f}};
    static constexpr Point two[] = {{0, 0}, {1, 0}, {0.40f, 0.52f}, {0.40f, -0.52f}};      // as large as the other
    static constexpr uint32_t of_six[] = {0, 3, 1, 1, 3, 4, 1, 4, 2, 0, 1, 5, 1, 6, 5, 1, 2, 6}, of_two[] = {0, 2, 1, 0, 1, 3};
    const std::span<const Point> points = triangles > 2 ? std::span<const Point>(six) : two;
    MeshData m;
    const vec2 corner(static_cast<float>(picture % 4), static_cast<float>(picture / 4));
    for (const Point p : points) {
        const vec3 place(p.x * length, (0.30f * std::abs(p.z) - 0.22f * p.x * p.x) * length, p.z * length);
        m.vertices.push_back({glm::vec3(at * glm::vec4(place, 1)), {}, (corner + vec2(0.04f + 0.92f * p.x, 0.5f + 0.94f * p.z)) / vec2(4, 2)});
    }
    if (triangles > 2) m.indices.assign(std::begin(of_six), std::end(of_six));
    else m.indices.assign(std::begin(of_two), std::end(of_two));
    flat_normals(m);
    append(to, m);
}

MeshData shoot_mesh(const TreeKind& k, int number, const Detail& detail, uint64_t seed)
{
    Rng rng(seed * 131 + static_cast<uint64_t>(number));
    MeshData m;
    std::vector<vec3> stem;
    const float curl = rng.in(-0.25f, 0.25f), hang = rng.in(0.05f, 0.30f);
    const auto at = [&](float t) { return k.shoot * vec3(t, 0.10f * t - hang * t * t, curl * t * t); };
    if (detail.share > 0.5f) {
        const vec2 brown(0.002f, 0.004f);       // a corner of the picture of the leaves
        for (int i = 0; i <= 3; ++i) stem.push_back(at(static_cast<float>(i) / 3));
        MeshData strip = ribbon(stem, std::vector<vec3>(4, vec3(0, 0.5f, 0.87f)), {0.0045f, 0.004f, 0.003f, 0}, 0, 1);
        for (Vertex& v : strip.vertices) v.uv = brown;
        append(m, strip);
    }
    const float larger = 1 / std::sqrt(detail.share);
    for (int i = 0; i < k.per_shoot; ++i) {
        const float t = (static_cast<float>(i) + 0.8f) / static_cast<float>(k.per_shoot), side = i % 2 ? 1.0f : -1.0f;
        const float open = i + 1 == k.per_shoot ? 0.1f * side : side * rng.in(0.45f, 1.40f), hangs = k.droop * rng.in(0.1f, 1.5f);
        const float size = k.leaf * rng.in(0.6f, 1.2f) * (1.05f - 0.35f * t);
        const vec3 way(std::cos(open), -hangs, std::sin(open)), up = vec3(0.25f, 1, 0) + 0.65f * anywhere_on_ball(rng);
        const int any = static_cast<int>(rng.next() % 4), picture = detail.picture < 0 ? any : detail.picture;
        const vec3 stalk = at(t) + vec3(0, 0, side * 0.018f);
        if (rng.unit() > detail.share) continue;
        leaf(m, frame(stalk, way, up), size * larger, picture, detail.leaf_triangles);
    }
    return m;
}

MeshData foliage(const Tree& t, const Detail& detail)
{
    std::vector<MeshData> kinds;
    for (int i = 0; i < kShoots * 4; ++i) kinds.push_back(shoot_mesh(t.kind, i, detail, 7));
    MeshData all;
    for (size_t i = 0; i < t.shoots.size(); ++i) {
        MeshData one = moved(kinds[static_cast<size_t>(t.shoots[i].kind) + kShoots * (i % 4)], t.shoots[i].at);
        append(all, one);
    }
    return all;
}

}   // namespace land
