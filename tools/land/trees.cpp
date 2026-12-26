// Trees that grow. A crown is a number of clouds, each at the end of a bough, with dark gaps between them:
// that, more than any leaf, makes a tree look like one. The wood finds its way to all of it by itself (Runions and others, "Modeling Trees with a Space
// Colonization Algorithm", 2007): marks are strewn where leaves shall be, each pulls at the nearest piece of wood, and goes once that has come close.
// How thick a branch is follows from how many ends hang on it. A spruce follows a plan instead: rings of branches around a mast.
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace land {

// Heights and crowns after plants.md. A lime in the open keeps its lower boughs; a birch hangs; a spruce is a cone.
//                           name     bark          habit           height from radius widest lobes tips lobe leaf  outline stalk leaves shoot droop shade thick picture
const TreeKind kLime =   {"lime",   "bark",       Habit::Broad,   19.0f, 2.4f, 7.4f, 0.34f, 92, 90, 1.55f, 0.074f, 0, 0.040f, 12, 0.36f, 0.6f, 135, 0.46f, 0, 8, 24};
const TreeKind kOak =    {"oak",    "bark",       Habit::Broad,   17.0f, 2.8f, 8.6f, 0.42f, 104, 84, 1.50f, 0.112f, 1, 0, 9, 0.26f, 0.3f, 100, 0.52f, 8, 8, 26};
const TreeKind kBirch =  {"birch",  "birch bark", Habit::Weeping, 17.5f, 3.2f, 3.5f, 0.30f, 66, 58, 0.95f, 0.060f, 2, 0.024f, 17, 0.55f, 0.9f, 40, 0.17f, 16, 4, 27};
const TreeKind kSpruce = {"spruce", "bark",       Habit::Conifer, 22.0f, 0.7f, 3.9f, 0.00f, 0, 0, 0, 0.170f, 3, 0, 13, 0.50f, 0.5f, 0, 0.22f, 30, 2, 29};
const TreeKind kApple =  {"apple",  "bark",       Habit::Broad,    5.6f, 1.5f, 2.9f, 0.45f, 38, 46, 0.72f, 0.068f, 2, 0.022f, 10, 0.24f, 0.4f, 34, 0.13f, 16, 4, 28};
const TreeKind kBush =   {"bush",   "bark",       Habit::Bush,    3.2f, 0.1f, 1.9f, 0.40f, 26, 40, 0.62f, 0.055f, 0, 0.012f, 9, 0.22f, 0.4f, 26, 0.045f, 20, 4, 28};

namespace {

// One half of a leaf's outline between stalk (0, 0) and tip (1, 0): how far along, how far out.
struct Outline { std::vector<vec2> half; float narrow; std::vector<vec2> close; };       // close: the same for whoever stands below it
const Outline kOutlines[] = {
    {{{0.05f, 0.32f}, {0.27f, 0.47f}, {0.62f, 0.32f}}, 1.00f, {{-0.06f, 0.14f}, {-0.02f, 0.30f}, {0.11f, 0.43f}, {0.29f, 0.48f}, {0.48f, 0.43f}, {0.66f, 0.29f}, {0.84f, 0.12f}}},                               // a heart: lime
    {{{0.30f, 0.28f}, {0.48f, 0.17f}, {0.74f, 0.34f}}, 0.95f, {{0.18f, 0.18f}, {0.30f, 0.12f}, {0.46f, 0.29f}, {0.55f, 0.18f}, {0.76f, 0.34f}, {0.92f, 0.20f}}},   // lobes: oak
    {{{0.30f, 0.38f}}, 0.92f, {{0.08f, 0.20f}, {0.30f, 0.40f}, {0.62f, 0.22f}}},                                                          // a rhombus: birch
    {{{0.40f, 0.42f}}, 0.20f, {}},                                                                       // a twig with its needles: spruce
};

// How far the crown reaches at a height, 0 its lower edge to 1 the top, as a share of its radius.
float reaches(const TreeKind& k, float t)
{
    if (t < 0 || t > 1) return 0;
    if (t < k.widest) return 0.62f + 0.38f * std::sin(kPi / 2 * t / k.widest);
    return std::pow(std::cos(kPi / 2 * (t - k.widest) / (1 - k.widest)), k.habit == Habit::Weeping ? 0.95f : 0.58f);
}

// Wood grows until it has been near all marks. Of two places at the same distance a mark pulls at the lower one: branches rise.
void colonise(Tree& t, std::vector<vec3> marks, float step, float reached, float rising, Rng& rng)      // nothing grows out of the trunk below the crown
{
    const float lowest = 0.82f * t.kind.crown_from;
    std::vector<int> nearest(marks.size(), 0);
    std::vector<float> cost(marks.size(), 1e9f);
    size_t seen = 0;
    for (int round = 0; round < 400 && !marks.empty(); ++round) {
        for (size_t m = 0; m < marks.size(); ++m) {
            for (size_t n = seen; n < t.nodes.size(); ++n) {
                if (t.nodes[n].y < lowest) continue;
                const vec3 way = marks[m] - t.nodes[n];
                const float away = glm::length(way), c = away * (1 + rising * std::max(0.0f, 0.6f - way.y / std::max(away, 1e-6f)));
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

// Leonardo's rule: a branch is as thick as all together that it divides into. Counted ends alone make a thin trunk or thick
// twigs, so thick wood is given what this tree is known to have.
void thicken(Tree& t)
{
    constexpr float kRule = 2.2f, kEnd = 0.0022f, kThin = 0.006f;
    t.radius.assign(t.nodes.size(), 0);
    for (size_t n = t.nodes.size(); n-- > 0;) {
        t.radius[n] = std::pow(t.radius[n] + std::pow(kEnd, kRule), 1 / kRule);
        if (n > 0) t.radius[static_cast<size_t>(t.below[n])] += std::pow(t.radius[n], kRule);
    }
    const float grown = std::log(t.kind.thick / kThin) / std::log(std::max(t.radius[2], 1.2f * kThin) / kThin);
    for (float& r : t.radius) if (r > kThin) r = kThin * std::pow(r / kThin, grown);
}

struct Lobe { vec3 at; float radius; };

// The clouds of leaves, as far from each other as they can be.
std::vector<Lobe> clouds(const TreeKind& k, Rng& rng)
{
    const float crown = k.height - k.crown_from;
    std::vector<Lobe> lobes = {{vec3(0, k.height - 0.8f * k.lobe, 0), 0.8f * k.lobe}};
    const uint32_t shape = rng.next();
    const auto edge = [&](float high, float a) {      // nothing grows as round as a formula
        return k.radius * reaches(k, high) * (1 + 0.24f * noise3(vec3(1.3f * std::cos(a), 2.2f * high, 1.3f * std::sin(a)), shape));
    };
    while (static_cast<int>(lobes.size()) < k.lobes) {
        Lobe best{};
        float freest = -1;
        for (int tries = 0; tries < 24; ++tries) {
            const float high = rng.in(0.03f, 0.94f), a = rng.in(0, 2 * kPi), size = k.lobe * rng.in(0.70f, 1.30f) * (1.08f - 0.35f * high);
            const float out = std::max(edge(high, a) - 0.75f * size, 0.0f) * (rng.unit() < 0.16f ? rng.in(0.35f, 0.8f) : rng.in(0.9f, 1.0f));
            const vec3 at(out * std::cos(a), k.crown_from + crown * high, out * std::sin(a));
            float free = 1e9f;
            for (const Lobe& l : lobes) free = std::min(free, glm::distance(l.at, at) / (l.radius + size));
            if (free > freest) freest = free, best = {at, size};
        }
        lobes.push_back(best);
    }
    return lobes;
}

// A mast, and rings of branches around it that get shorter towards the top. Below they hang, above they rise, and all turn up at their tips.
void grow_in_rings(Tree& t, Rng& rng)
{
    const TreeKind& k = t.kind;
    for (float y = -0.4f; y < k.height; y += 0.21f) t.nodes.push_back({0.03f * std::sin(y), y, 0.03f * std::cos(1.3f * y)}), t.below.push_back(static_cast<int>(t.nodes.size()) - 2);
    const int mast = static_cast<int>(t.nodes.size());
    for (int ring = 0;; ++ring) {
        const float y = k.crown_from + 0.41f * static_cast<float>(ring), high = (y - k.crown_from) / (k.height - k.crown_from);
        if (high > 0.985f) break;
        const float turned = rng.in(0, 2 * kPi);
        const int branches = 5 + static_cast<int>(rng.next() % 3);
        for (int b = 0; b < branches; ++b) {
            const float a = turned + 2 * kPi * (static_cast<float>(b) + rng.in(-0.25f, 0.25f)) / static_cast<float>(branches), length = k.radius * std::pow(1 - high, 0.82f) * rng.in(0.72f, 1.12f) + 0.12f;
            const float start = glm::mix(-0.30f, 0.75f, high * high), step = 0.24f;
            const vec3 out(std::cos(a), 0, std::sin(a));
            int from = std::min(static_cast<int>((y + 0.4f + rng.in(-0.1f, 0.1f)) / 0.21f), mast - 1);
            for (float gone = step; gone < length + step; gone += step) {
                const float s = std::min(gone / length, 1.0f), rises = start - 0.35f * s + 0.75f * s * s * s;
                t.nodes.push_back(t.nodes[static_cast<size_t>(from)] + step * glm::normalize(out + vec3(0, rises, 0) + 0.10f * anywhere_on_ball(rng)));
                t.below.push_back(from);
                from = static_cast<int>(t.nodes.size()) - 1;
                const vec3 along = glm::normalize(t.nodes.back() - t.nodes[static_cast<size_t>(t.below.back())]);
                const float left = std::max(length - gone, 0.0f), size = std::min(0.62f + 0.36f * left, 1.30f) * rng.in(0.85f, 1.15f);
                const int light = s > 0.62f ? 0 : s > 0.3f ? 1 : 2;
                for (int i = 0; i < 4; ++i) {           // two to the sides, two that hang
                    const float side = i % 2 ? 1.0f : -1.0f, hangs = i < 2 ? 0.20f + 0.3f * left / k.radius : rng.in(0.9f, 1.7f);
                    const vec3 way = glm::normalize((i < 2 ? 1.0f : 0.5f) * along + side * (i < 2 ? rng.in(0.7f, 1.2f) : rng.in(0.1f, 0.6f)) * vec3(-out.z, 0, out.x) - vec3(0, hangs, 0));
                    t.shoots.push_back({frame(t.nodes.back(), way, vec3(0, 1, 0) + 0.25f * anywhere_on_ball(rng), size), static_cast<int>(rng.next() % (kShapes - 4)), light});
                }
                if (left <= 0) t.shoots.push_back({frame(t.nodes.back(), along, vec3(0, 1, 0), 0.8f), static_cast<int>(rng.next() % (kShapes - 4)), 0});
            }
        }
    }
    for (int i = 0; i < 6; ++i) t.shoots.push_back({frame({0, k.height - 0.15f * static_cast<float>(i), 0}, vec3(0, 1, 0) + 0.5f * anywhere_on_ball(rng), {1, 0, 0}, 0.8f), i, 0});
    thicken(t);
}

}   // namespace

// book-begin: grow
Tree grow(const TreeKind& k, uint64_t seed)
{
    Rng rng(seed);
    Tree t{.kind = k};
    if (k.habit == Habit::Conifer) {
        grow_in_rings(t, rng);
        return t;
    }
    const float crown = k.height - k.crown_from;

    // The trunk: never quite straight, and lost among the boughs above the middle of the crown. A bush has none.
    const vec3 lean = 0.05f * anywhere_on_ball(rng);
    const float bend = rng.in(0, 9), trunk = k.habit == Habit::Bush ? 0.2f : k.crown_from + (k.habit == Habit::Weeping ? 0.85f : 0.55f) * crown;
    for (float y = k.habit == Habit::Bush ? -0.2f : -0.4f; y < trunk; y += k.habit == Habit::Bush ? 0.12f : 0.35f) {
        const float s = std::max(y, 0.0f) / k.height;
        t.nodes.push_back({lean.x * y + 0.35f * s * std::sin(5 * s + bend), y, lean.z * y + 0.35f * s * std::cos(4 * s + bend)});
        t.below.push_back(static_cast<int>(t.nodes.size()) - 2);
    }

    // First boughs to all of the clouds, then branches into each.
    const std::vector<Lobe> lobes = clouds(k, rng);
    std::vector<vec3> marks;
    for (const Lobe& l : lobes) marks.push_back(l.at - vec3(0, 0.35f * l.radius, 0));
    const float small = k.lobe / 1.5f;
    colonise(t, marks, 0.32f * std::min(small, 1.0f), 0.5f * std::min(small, 1.0f), 1.6f, rng);
    marks.clear();
    for (const Lobe& l : lobes) {
        for (int i = 0; i < k.tips; ++i) {
            const vec3 way = anywhere_on_ball(rng);
            const float flat = way.y < 0 ? 0.62f : 0.88f;           // a cloud is flat below, where it is dark
            marks.push_back(l.at + vec3(1, flat, 1) * way * (l.radius * std::cbrt(rng.in(0.22f, 1))));
        }
    }
    colonise(t, marks, 0.17f * small, 0.20f * small, 0.35f, rng);

    // Wood takes the straighter way.
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<vec3> sum(t.nodes.size(), vec3(0));
        std::vector<int> ends(t.nodes.size(), 0);
        for (size_t n = 1; n < t.nodes.size(); ++n) sum[static_cast<size_t>(t.below[n])] += t.nodes[n], ++ends[static_cast<size_t>(t.below[n])];
        const std::vector<vec3> was = t.nodes;
        for (size_t n = 2; n < t.nodes.size(); ++n) if (ends[n] > 0) t.nodes[n] = 0.5f * was[n] + 0.25f * was[static_cast<size_t>(t.below[n])] + 0.25f * sum[n] / static_cast<float>(ends[n]);
    }
    thicken(t);

    // Shoots: one at each end, and along whatever is thin, to the left and to the right in turns.
    std::vector<uint8_t> goes_on(t.nodes.size(), 0);
    for (size_t n = 1; n < t.nodes.size(); ++n) goes_on[static_cast<size_t>(t.below[n])] = 1;
    const vec3 middle(0, k.crown_from + 0.35f * crown, 0);
    const auto cloud_around = [&](vec3 at) {
        const Lobe* nearest = &lobes[0];
        for (const Lobe& l : lobes) if (glm::distance(at, l.at) / l.radius < glm::distance(at, nearest->at) / nearest->radius) nearest = &l;
        return *nearest;
    };
    int turn = 0;
    for (size_t n = 1; n < t.nodes.size(); ++n) {
        if (t.radius[n] > 0.0075f) continue;
        const vec3 along = glm::normalize(t.nodes[n] - t.nodes[static_cast<size_t>(t.below[n])]), out = glm::normalize(t.nodes[n] - middle);
        const vec3 up = glm::normalize(vec3(0, 1, 0) + 0.35f * out + 0.35f * anywhere_on_ball(rng));
        vec3 way = along;
        if (goes_on[n]) way = glm::vec3(glm::rotate(mat4(1), (turn++ % 2 ? 0.95f : -0.95f) + rng.in(-0.3f, 0.3f), up) * glm::vec4(along, 0));
        way = k.habit == Habit::Weeping ? glm::normalize(0.55f * way + 0.25f * out + vec3(0, -0.95f, 0) + 0.2f * anywhere_on_ball(rng))
                                        : glm::normalize(way + 0.35f * out + vec3(0, -0.12f, 0) + 0.2f * anywhere_on_ball(rng));
        const Lobe l = cloud_around(t.nodes[n]);
        const vec3 off = (t.nodes[n] - l.at) / l.radius;
        const float sun = 0.5f * glm::length(off) + 0.35f * off.y + 0.35f * glm::dot(off, out) + rng.in(-0.12f, 0.12f);
        t.shoots.push_back({frame(t.nodes[n], way, up, rng.in(0.82f, 1.15f)), static_cast<int>(rng.next() % (kShapes - 4)), sun > 0.72f ? 0 : sun > 0.38f ? 1 : 2});
    }
    // Inside each cloud large leaves lie in the shade, near some piece of wood.
    for (const Lobe& l : lobes) {
        std::vector<vec3> near_by;
        for (const vec3 n : t.nodes) if (glm::distance(n, l.at) < 1.1f * l.radius) near_by.push_back(n);
        if (near_by.empty()) near_by.push_back(l.at);
        for (int i = 0; i < k.shade; ++i) {
            // Every other one hangs behind the clouds, so that the gaps between them are dark and not blue.
            const vec3 inside = i % 2 ? l.at : glm::mix(middle, l.at, rng.in(0.55f, 0.85f));
            const vec3 at = inside + vec3(1, 0.75f, 1) * anywhere_on_ball(rng) * ((i % 2 ? 0.78f : 1.25f) * l.radius * std::cbrt(rng.unit()));
            const vec3 wood = *std::ranges::min_element(near_by, {}, [&](vec3 n) { return glm::distance(n, at); });
            t.shoots.push_back({frame(glm::mix(at, wood, 0.45f), anywhere_on_ball(rng) * vec3(1, 0.2f, 1) + vec3(0.01f), vec3(0, 1, 0) + 0.5f * glm::normalize(at - middle), rng.in(0.8f, 1.2f)), kShapes - 4 + static_cast<int>(rng.next() % 4), 2, wood});
        }
    }
    return t;
}
// book-end: grow

// Roots begin where the trunk ends. How much thicker it is there than what hangs on it asks for.
static float foot(const TreeKind& k, float a, float y)
{
    const float low = k.thick > 0.1f ? 1.0f : 0.0f, out = low * std::exp(-std::max(y, 0.0f) / 0.34f), root = 0.5f + 0.5f * std::sin(5 * a + 1 + 0.6f * std::sin(2 * a));
    return 1 + out * (0.16f + 0.62f * root * root) + 0.05f * low * std::sin(3 * a + 2 * y);
}

// The lowest three metres of a trunk beside the track: its bark has real ridges, as high as those of its picture. At its upper end it is the trunk that goes on, of `sides` sides.
static MeshData ridged_trunk(const Tree& t, int sides)
{
    constexpr int kAround = 132, kRings = 88;
    constexpr float kLow = -0.35f, kHigh = 3.0f;
    const auto along_trunk = [&](float y) {
        size_t n = 1;
        while (n + 1 < t.nodes.size() && t.below[n + 1] == static_cast<int>(n) && t.nodes[n].y < y) ++n;
        const float s = std::clamp((y - t.nodes[n - 1].y) / (t.nodes[n].y - t.nodes[n - 1].y), 0.0f, 1.0f);
        return glm::vec4(glm::mix(t.nodes[n - 1], t.nodes[n], s), glm::mix(t.radius[n - 1], t.radius[n], s));
    };
    const float repeats = std::max(std::round(2 * kPi * t.kind.thick), 1.0f), corner = 2 * kPi / static_cast<float>(sides);
    MeshData m;
    for (int ring = 0; ring <= kRings; ++ring) {
        const float up = static_cast<float>(ring) / kRings, y = glm::mix(kLow, kHigh, up), ends = ramp(0.86f, 1.0f, up);
        const glm::vec4 middle = along_trunk(y);
        for (int s = 0; s <= kAround; ++s) {
            const float a = 2 * kPi * static_cast<float>(s % kAround) / kAround;
            const vec2 uv(repeats * static_cast<float>(s) / kAround, y);
            const float flat = std::cos(corner / 2) / std::cos(std::fmod(a, corner) - corner / 2);         // of the trunk above, which has corners
            const float r = middle.w * foot(t.kind, a, y) * glm::mix(1.0f, 0.97f * flat, ends) + (1 - ends) * kBarkDeep * (bark_height(uv) - 0.4f);
            const vec3 out(std::cos(a), 0, std::sin(a));
            m.vertices.push_back({vec3(middle) + r * out, out, uv});
        }
    }
    constexpr uint32_t kRow = kAround + 1;
    for (uint32_t i = 0; i < kRings; ++i) for (uint32_t s = 0; s < kAround; ++s) m.indices.insert(m.indices.end(), {i * kRow + s, (i + 1) * kRow + s + 1, i * kRow + s + 1, i * kRow + s, (i + 1) * kRow + s, (i + 1) * kRow + s + 1});
    // The normals of the smooth trunk: the picture of the bark has the ridges in it already.
    return m;
}

static MeshData wood_between(const Tree& t, const Detail& detail, float from_radius, float to_radius)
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
        if (t.radius[first] < std::max(detail.thinnest, from_radius) || t.radius[first] >= to_radius) continue;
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
        if (from < 0 && detail.fine_below > 0 && r0 > 0.2f) append(all, ridged_trunk(t, sides));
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
                if (from < 0) r *= foot(t.kind, a, path[i].y);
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

MeshData wood(const Tree& t, const Detail& detail) { return wood_between(t, detail, 0, 1e9f); }

// How one leaf differs from the others: folded along the middle, hanging down to its tip, twisted.
struct Curl { float folds = 0.30f, hangs = 0.22f, twists = 0; };

// A leaf lies along +X from its stalk to its tip, its upper side to +Y. `close`: with all corners of its outline and a rib that bends.
static void leaf(MeshData& to, const mat4& at, float length, int picture, int outline, bool folded, bool close = false, Curl curl = {})
{
    const Outline& o = kOutlines[outline];
    std::vector<vec2> half = close && !o.close.empty() ? o.close : o.half;
    if (!folded) {                      // a rhombus as large as the leaf
        float area = 0;
        vec2 last(0);
        for (const vec2 p : half) area += (p.x - last.x) * (p.y + last.y) / 2, last = p;
        half = {{0.42f, 2 * (area + (1 - last.x) * last.y / 2)}};
    }
    MeshData m;
    const vec2 corner(static_cast<float>(picture % 8), static_cast<float>(picture / 8));
    const auto point = [&](float x, float z) {
        const vec3 place(x * length, (curl.folds * std::abs(z) - curl.hangs * x * x + curl.twists * x * z) * length, z * o.narrow * length);
        m.vertices.push_back({glm::vec3(at * glm::vec4(place, 1)), {}, (corner + vec2(0.04f + 0.92f * std::max(x, 0.0f), 0.5f + 0.94f * std::clamp(z, -0.5f, 0.5f))) / vec2(8, 4)});
        return static_cast<uint32_t>(m.vertices.size()) - 1;
    };
    const uint32_t stalk = point(0, 0), tip = point(1, 0);
    std::vector<uint32_t> rib;          // between the two
    if (folded) rib = close ? std::vector<uint32_t>{point(0.30f, 0), point(0.66f, 0)} : std::vector<uint32_t>{point(0.5f, 0)};
    else rib = {stalk};
    for (const float side : {1.0f, -1.0f}) {
        const auto face = [&](uint32_t a, uint32_t b, uint32_t c) { m.indices.insert(m.indices.end(), {a, side > 0 ? b : c, side > 0 ? c : b}); };
        uint32_t last = stalk;
        size_t on = 0;                  // from which point of the rib its triangles come
        for (size_t i = 0; i <= half.size(); ++i) {
            const uint32_t next = i < half.size() ? point(half[i].x, side * half[i].y) : tip;
            if (on + 1 < rib.size() && i > 0 && half[i - 1].x > 0.35f) face(rib[on], last, rib[on + 1]), ++on;
            if (last != rib[on] && next != rib[on]) face(rib[on], last, next);
            last = next;
        }
    }
    flat_normals(m);
    append(to, m);
}

// Wood as thin as a straw: three sides.
static void twig(MeshData& to, const std::vector<vec3>& path, float r0, float r1)
{
    MeshData m;
    const vec3 along = glm::normalize(path.back() - path.front()), side = glm::normalize(glm::cross(along, std::abs(along.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), up = glm::cross(side, along);
    for (size_t i = 0; i < path.size(); ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(path.size() - 1), r = glm::mix(r0, r1, t);
        for (int s = 0; s < 3; ++s) {
            const float a = 2.0944f * static_cast<float>(s);
            const vec3 out = std::cos(a) * side + std::sin(a) * up;
            m.vertices.push_back({path[i] + r * out, out, {0.02f * static_cast<float>(s), 0.1f * t}});
        }
    }
    for (uint32_t i = 0; i + 1 < path.size(); ++i) {
        for (uint32_t s = 0; s < 3; ++s) {
            const uint32_t a = 3 * i + s, b = 3 * i + (s + 1) % 3;
            m.indices.insert(m.indices.end(), {a, b, b + 3, a, b + 3, a + 3});
        }
    }
    append(to, m);
}

// Few of the large leaves can be spared: they are what keeps the sky out.
static float leaf_share(const Detail& detail, bool tuft) { return tuft ? std::sqrt(detail.share) : detail.share; }

MeshData shoot_mesh(const TreeKind& k, int shape, int light, const Detail& detail, uint64_t seed, bool fine, MeshData* stalks)
{
    Rng rng(seed * 131 + static_cast<uint64_t>(shape) + 1000 * static_cast<uint64_t>(light));
    MeshData m;
    const bool conifer = k.habit == Habit::Conifer, tuft = shape >= kShapes - 4;
    const float share = leaf_share(detail, tuft), larger = 1 / std::sqrt(share);
    const int leaves = tuft ? 6 : k.per_shoot, only = share * static_cast<float>(leaves) < 1 ? static_cast<int>(rng.next() % static_cast<uint32_t>(leaves)) : -1;      // see foliage()
    const auto stays = [&](int i) { return only >= 0 ? i == only : rng.unit() <= share; };
    // Leaves in the sun are smaller and lighter, those in the shade larger and dark, and the youngest, at the tip, the lightest of all.
    const auto picture = [&](bool young) {
        const int part = std::max(k.tones / 4, 1), any = static_cast<int>(rng.next() % static_cast<uint32_t>(k.tones == 8 ? 3 : part)), first = k.tones == 8 ? 3 * light : light == 0 ? 0 : k.tones * (light + 1) / 4;
        return detail.from_afar ? k.far_picture : k.picture + std::min(young && light < 2 ? any / 2 : first + any, k.tones - 1);
    };
    const auto stalk_to = [&](vec3 begins, vec3 ends) {
        const vec3 across = glm::normalize(glm::cross(ends - begins, vec3(0.2f, 1, 0.1f))) * 0.0009f, thick = glm::normalize(glm::cross(ends - begins, across)) * 0.0009f;
        const vec2 uv(0.5f, 0.5f);
        triangle(*stalks, begins - across, ends, begins + across, uv, uv, uv);
        if (fine) triangle(*stalks, begins - thick, ends, begins + thick, uv, uv, uv);
    };
    if (tuft) {
        for (int i = 0; i < 6; ++i) {
            const float a = 2 * kPi * (static_cast<float>(i) + rng.in(-0.3f, 0.3f)) / 6;
            const vec3 way(std::cos(a), rng.in(-0.45f, 0.15f), std::sin(a));
            const mat4 at = frame(0.05f * way, way, vec3(0, 1, 0) + 0.4f * anywhere_on_ball(rng));
            const int color = picture(false);
            const float size = (fine ? 1.25f : 1.62f) * k.leaf * rng.in(0.7f, 1.25f) * larger;
            if (!stays(i)) continue;
            leaf(m, at, size, color, k.outline, fine);
            if (fine && stalks) stalk_to({}, 0.05f * way);
        }
        return m;
    }
    const float curl = rng.in(-0.25f, 0.25f), hang = rng.in(0.05f, 0.30f);
    const auto at = [&](float t) { return k.shoot * vec3(t, 0.10f * t - hang * t * t, curl * t * t); };
    const bool whole = detail.share > 0.6f && !conifer;
    if (whole && stalks) twig(*stalks, fine ? std::vector<vec3>{at(0), at(0.33f), at(0.67f), at(1)} : std::vector<vec3>{at(0), at(0.55f), at(1)}, 0.0024f, 0.0010f);
    const float of_light = light == 0 ? 0.88f : light == 1 ? 1.0f : 1.14f;
    for (int i = 0; i < k.per_shoot; ++i) {
        const bool last = i + 1 == k.per_shoot;
        const float t = (static_cast<float>(i) + 0.8f) / static_cast<float>(k.per_shoot), side = i % 2 ? 1.0f : -1.0f;
        const float open = last ? 0.1f * side : side * (conifer ? rng.in(0.75f, 1.05f) : rng.in(0.55f, 1.35f)), hangs = k.droop * rng.in(0.1f, 1.5f);
        const float size = conifer ? k.leaf * rng.in(0.8f, 1.15f) * (1.9f - 1.2f * t) : k.leaf * of_light * (0.62f + 0.62f * rng.unit() * rng.unit() + 0.22f * rng.unit()) * (1.12f - 0.42f * t);
        const vec3 way(std::cos(open), -hangs, std::sin(open)), up = vec3(0.25f, 1, 0) + (conifer ? 0.3f : 0.50f) * anywhere_on_ball(rng);
        // Its stalk leaves the twig at an angle, rises a little and lets the leaf hang from its end.
        const vec3 begins = at(std::min(t, 1.0f)), ends = begins + k.stalk * rng.in(0.75f, 1.25f) * glm::normalize(vec3(0.55f + (last ? 1.0f : 0.0f), rng.in(-0.10f, 0.45f), last ? 0.0f : side));
        const Curl curls = {rng.in(0.16f, 0.52f), rng.in(0.06f, 0.42f), rng.in(-0.45f, 0.45f)};
        const int color = picture(t > 0.8f);
        if (!stays(i)) continue;
        if (whole && stalks && k.stalk > 0) stalk_to(begins, ends);
        leaf(m, frame(ends, way, up), size * larger, color, k.outline, detail.folded && !conifer, fine, detail.folded ? curls : Curl{});
    }
    return m;
}

MeshData foliage(const Tree& t, const Detail& detail, MeshData* stalks)
{
    constexpr int kSeeds = 4;
    struct Made { MeshData leaves, stalks; };
    enum { Plain, Folded, Fine };           // from above to where one stands
    std::vector<Made> made[3];
    const bool tall = detail.fine_below > 0 && t.kind.habit != Habit::Bush;         // nobody stands below a bush
    const auto wanted = [&](float y) { return !detail.folded ? Plain : !tall ? Folded : y < detail.fine_below ? Fine : y < detail.folded_below ? Folded : Plain; };
    Detail plain = detail;
    plain.folded = false;
    for (int how = Plain; how <= Fine; ++how) {
        if (how != wanted(1e9f) && how != wanted(0) && !(tall && how == Folded)) continue;
        for (int i = 0; i < kShapes * 3 * kSeeds; ++i) {
            Made one;
            one.leaves = shoot_mesh(t.kind, i % kShapes, i / kShapes % 3, how == Plain ? plain : detail, 7 + static_cast<uint64_t>(i / (3 * kShapes)), how == Fine, &one.stalks);
            made[how].push_back(std::move(one));
        }
    }
    MeshData all;
    float leaves_due = 0.5f, tufts_due = 0.5f;
    for (size_t i = 0; i < t.shoots.size(); ++i) {
        const Shoot& s = t.shoots[i];
        // Where less than one leaf of a shoot is left, most shoots go and the others have one. (Leaves alone cannot be left out by chance then: all shoots are made from a few, and those may be left with none.)
        const float left = s.shape >= kShapes - 4 ? 6 * leaf_share(detail, true) : static_cast<float>(t.kind.per_shoot) * leaf_share(detail, false);
        if (left < 1) {
            float& due = s.shape >= kShapes - 4 ? tufts_due : leaves_due;       // evenly along the wood, and exactly as many as there should be
            if ((due += left) < 1) continue;
            due -= 1;
        }
        const Made& one = made[wanted(s.at[3].y)][static_cast<size_t>(s.shape + kShapes * (s.light + 3 * static_cast<int>(i % kSeeds)))];
        append(all, moved(one.leaves, s.at));
        if (stalks) append(*stalks, moved(one.stalks, s.at));
        // The tufts inside the clouds hang on a twig of their own.
        if (const vec3 to = s.at[3]; stalks && s.shape >= kShapes - 4 && wanted(to.y) == Fine) twig(*stalks, {s.from, 0.5f * (s.from + to) + vec3(0, 0.12f * glm::distance(s.from, to), 0), to}, 0.0026f, 0.0012f);
    }
    return all;
}

std::vector<Part> tree_parts(const Tree& t, const Detail& detail)
{
    // Twigs, less than 3.6 cm thick, are brown on a birch as well, and nobody is held up by them.
    MeshData thin = wood_between(t, detail, 0, 0.018f), leaves = foliage(t, detail, &thin);
    std::vector<Part> parts = {{t.kind.bark, wood_between(t, detail, 0.018f, 1e9f)}, {detail.from_afar ? "far leaves" : "leaves", std::move(leaves)}, {"twigs", std::move(thin)}};
    std::erase_if(parts, [](const Part& p) { return p.mesh.indices.empty(); });
    return parts;
}

CrownNumbers crown_numbers(const Tree& t, const Detail& detail)
{
    const TreeKind& k = t.kind;
    CrownNumbers n{};
    for (const Shoot& s : t.shoots) n.leaves += s.shape < kShapes - 4 ? static_cast<size_t>(k.per_shoot) : 6;
    MeshData all = foliage(t, detail);
    float area = 0;
    for (size_t i = 0; i < all.indices.size(); i += 3) {
        const vec3 a = all.vertices[all.indices[i]].position;
        area += glm::length(glm::cross(all.vertices[all.indices[i + 1]].position - a, all.vertices[all.indices[i + 2]].position - a)) / 2;
    }
    n.leaf_area_index = area / (kPi * k.radius * k.radius);
    append(all, wood(t, detail));
    // Everything is laid flat on a grid of 2 cm; what stays empty in the middle of the crown is sky.
    constexpr float kFine = 0.02f;
    const int wide = static_cast<int>(1.3f * k.radius / kFine), high = static_cast<int>(0.6f * (k.height - k.crown_from) / kFine);
    const vec2 corner(-0.65f * k.radius, k.crown_from + 0.12f * (k.height - k.crown_from));
    std::vector<uint8_t> covered(static_cast<size_t>(wide) * high);
    for (size_t i = 0; i < all.indices.size(); i += 3) {
        vec2 p[3];
        for (size_t c = 0; c < 3; ++c) p[c] = (vec2(all.vertices[all.indices[i + c]].position) - corner) / kFine;
        const auto across = [](vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; };
        const float whole = across(p[1] - p[0], p[2] - p[0]);
        if (std::abs(whole) < 1e-6f) continue;
        const vec2 lo = glm::max(glm::min(p[0], glm::min(p[1], p[2])), vec2(0)), hi = glm::min(glm::max(p[0], glm::max(p[1], p[2])), vec2(wide - 1, high - 1));
        for (int y = static_cast<int>(lo.y); y <= static_cast<int>(hi.y) && hi.x >= 0 && hi.y >= 0; ++y) {
            for (int x = static_cast<int>(lo.x); x <= static_cast<int>(hi.x); ++x) {
                const vec2 at(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                const float b = across(at - p[0], p[2] - p[0]) / whole, c = across(p[1] - p[0], at - p[0]) / whole;
                if (b >= 0 && c >= 0 && b + c <= 1) covered[static_cast<size_t>(y) * wide + static_cast<size_t>(x)] = 1;
            }
        }
    }
    size_t inside = 0, sky = 0;
    for (int y = 0; y < high; ++y) {
        const float t = 0.12f + 0.6f * static_cast<float>(y) / static_cast<float>(high), reach = 0.6f * k.radius * (k.habit == Habit::Conifer ? std::pow(1 - t, 0.82f) : reaches(k, t));
        for (int x = 0; x < wide; ++x) {
            if (std::abs(corner.x + kFine * static_cast<float>(x)) > reach) continue;
            ++inside;
            sky += covered[static_cast<size_t>(y) * wide + static_cast<size_t>(x)] == 0;
        }
    }
    n.sky = static_cast<float>(sky) / static_cast<float>(inside);
    return n;
}

const Detail kDetails[4] = {{.fine_below = 5.2f, .folded_below = 9.0f}, {false, 0, 0, 0.38f, 0.008f, 8}, {false, 0, 0, 0.05f, 0.03f, 5, true}, {false, 0, 0, 0.006f, 0.10f, 3, true}};

bool write_tree(const std::string& name, const std::filesystem::path& dir)
{
    for (const TreeKind* k : {&kLime, &kOak, &kBirch, &kSpruce, &kBush}) {
        if (name != k->name) continue;
        const Tree t = grow(*k, 1);
        float x = 0;
        for (const Detail& d : kDetails) {
            const CrownNumbers n = crown_numbers(t, d);
            const std::vector<Part> parts = tree_parts(t, d);
            size_t triangles = 0;
            for (const Part& p : parts) triangles += p.mesh.indices.size() / 3;
            std::printf("%-7s %7zu leaves, %4.1f square metres of them per square metre of ground, %4.1f %% sky in its middle; %zu triangles\n", k->name, n.leaves, n.leaf_area_index, 100 * n.sky, triangles);
            file().object(k->name, parts, at(x, 0, 0));
            x += 2.6f * k->radius;
        }
        file().object("ground", {{"soil", finish(sheet(4, 4, [](float u, float v) { return vec3(400 * u - 200, 0, 200 - 400 * v); }, [](float u, float v) { return vec2(u, v) * 200.0f; }))}});
        return file().write(dir, "tree", "make_land");
    }
    std::printf("no tree is called %s\n", name.c_str());
    return false;
}

}   // namespace land
