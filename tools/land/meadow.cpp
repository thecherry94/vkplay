// A hay meadow in June. What one sees from standing height is not blades but the fine stalks above them with their heads, purple-brown and straw, and
// flowers among them in patches. Blades fill what is below. Everything in one square is one mesh with one material: its colours are all in one picture (pictures.cpp).
#include "plants.h"

#include <algorithm>
#include <cmath>

namespace land {

vec2 swatch(int which, float light) { return {(static_cast<float>(which) + 0.5f) / 16, 0.52f + 0.46f * std::clamp(light, 0.0f, 1.0f)}; }
float shade(Rng& rng, float dry)
{
    const int column = rng.unit() < dry ? kShades - 1 - static_cast<int>(rng.next() % 4) : static_cast<int>(rng.next() % (kShades - 4));
    return (static_cast<float>(column) + 0.5f) / static_cast<float>(kShades);
}

std::vector<vec3> bow(vec3 root, float a, float high, float out, float hang, int pieces)
{
    const vec3 d(std::cos(a), 0, std::sin(a)), over = root + vec3(0, high * 0.72f, 0) + d * out * 0.18f, tip = root + vec3(0, high * (1 - hang), 0) + d * out;
    std::vector<vec3> path;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces);
        path.push_back((1 - t) * (1 - t) * root + 2 * t * (1 - t) * over + t * t * tip);
    }
    return path;
}

void blade(MeshData& to, Rng& rng, vec3 root, float high, float wide, float dry, int pieces, Look look, float towards)
{
    const float a = towards < 0 ? rng.in(0, 2 * kPi) : towards, out = high * rng.in(0.12f, 0.85f), twist = rng.in(-0.7f, 0.7f);
    const std::vector<vec3> path = bow(root, a, high, out, rng.in(0.02f, 0.45f) * out / high, pieces);
    std::vector<vec3> sides;
    std::vector<float> widths;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces), b = a + kPi / 2 + twist * t;
        sides.push_back({std::cos(b), 0.25f * std::sin(9 * twist), std::sin(b)});
        widths.push_back(i == pieces ? 0 : wide * (0.75f + 0.5f * t) * (t > 0.7f ? 0.7f : 1.0f));
    }
    const float u = shade(rng, dry), half = kShadeWide / 2;
    MeshData m = look == Look::Close ? folded(path, sides, widths, 0.22f, u - half, u + half) : ribbon(path, sides, widths, u - half, u + half);
    for (Vertex& v : m.vertices) v.uv.y = 0.01f + 0.47f * v.uv.y;
    append(to, m);
}

// Close up a stalk has three sides, and at 2 mm nobody counts them.
std::vector<vec3> stalk(MeshData& to, Rng& rng, vec3 root, float high, float wide, int color, Look look)
{
    const float a = rng.in(0, 2 * kPi);
    const std::vector<vec3> path = bow(root, a, high, high * rng.in(0.03f, 0.28f), 0.03f, 3);
    const float b = rng.in(0, 2 * kPi);
    MeshData m;
    if (look == Look::Close) {
        for (uint32_t i = 0; i < 4; ++i) {
            const float t = static_cast<float>(i) / 3, r = 0.58f * wide * (1 - 0.4f * t);
            for (uint32_t s = 0; s < 3; ++s) {
                const vec3 to_side(std::cos(b + 2.0944f * static_cast<float>(s)), 0, std::sin(b + 2.0944f * static_cast<float>(s)));
                m.vertices.push_back({path[i] + r * to_side, to_side, swatch(color, 0.2f + 0.7f * t)});
                if (i < 3) for (const uint32_t n : {0u, 3u, 1u, 1u, 3u, 4u}) m.indices.push_back(3 * i + (n % 3 + s) % 3 + n / 3 * 3);
            }
        }
    } else {
        m = ribbon(path, std::vector<vec3>(4, vec3(std::cos(b), 0, std::sin(b))), {wide, wide, wide * 0.8f, wide * 0.6f}, 0, 0);
        for (Vertex& v : m.vertices) v.uv = swatch(color, 0.2f + 0.7f * v.uv.y);
    }
    append(to, m);
    return path;
}

void broad_leaf(MeshData& to, Rng& rng, vec3 root, float a, float length, float wide, float rise, float hang, float widest, int pieces)
{
    const vec3 way(std::cos(a), 0, std::sin(a)), side(-std::sin(a), rng.in(-0.25f, 0.25f), std::cos(a));
    std::vector<vec3> path;
    std::vector<float> widths;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces);
        path.push_back(root + way * (length * t) + vec3(0, length * (rise * t - hang * t * t), 0));
        widths.push_back(i == pieces ? 0 : wide * std::max(std::sin(kPi * std::pow(t, std::log(0.5f) / std::log(widest))), 0.16f));
    }
    const float u = shade(rng, 0.03f), half = kShadeWide / 2;
    MeshData m = folded(path, std::vector<vec3>(path.size(), glm::normalize(side)), widths, 0.16f, u - half, u + half);
    for (Vertex& v : m.vertices) v.uv.y = 0.05f + 0.33f * v.uv.y;          // without the pale root and the dry tip
    append(to, m);
}

namespace {

// Two triangles that meet along the middle: a spikelet, a petal, a small leaf.
void scale(MeshData& to, vec3 from, vec3 way, vec3 side, float wide, vec2 uv, float widest = 0.45f)
{
    const vec3 mid = from + way * widest, tip = from + way;
    MeshData m;
    m.vertices = {{from, {}, uv}, {mid + side * (wide / 2), {}, uv}, {tip, {}, uv}, {mid - side * (wide / 2), {}, uv}};
    m.indices = {0, 1, 2, 0, 2, 3};
    flat_normals(m);
    append(to, m);
}

// A husk: a boat, pointed at both ends, whole from everywhere. Not closed: light would have to go through two walls then, and a head of grass is golden
// against the sun, not brown.
void grain(MeshData& to, vec3 from, vec3 way, vec3 side, float wide, vec2 uv)
{
    const vec3 mid = from + 0.45f * way, tip = from + way, keel = mid + 0.55f * wide * glm::normalize(glm::cross(way, side));
    for (const float s : {0.5f, -0.5f}) {
        const vec3 rim = mid + s * wide * side;
        triangle(to, from, keel, rim, uv, uv, uv);
        triangle(to, tip, rim, keel, uv, uv, uv);
    }
}

}   // namespace

// The head of oat-grass as one sees it from a metre away: at each knot of the stalk a handful of hair-thin twigs of different lengths, and at the end of each a spikelet or two that hang, silvery green, with a bristle.
static void oat_head(MeshData& to, Rng& rng, const std::vector<vec3>& path, int color)
{
    const vec3 top = path.back(), along = glm::normalize(path[path.size() - 1] - path[path.size() - 2]);
    const float length = std::min(rng.in(0.13f, 0.21f), 0.95f * glm::distance(path[path.size() - 1], path[path.size() - 2]));
    constexpr int kKnots = 7;
    for (int knot = 0; knot < kKnots; ++knot) {
        const float t = std::pow(static_cast<float>(knot) / (kKnots - 1), 0.85f), turned = rng.in(0, 7);
        const vec3 node = top - along * (length * (1 - t));
        const int twigs = knot + 1 == kKnots ? 1 : 4 - knot / 3;
        for (int i = 0; i < twigs; ++i) {
            const float a = turned + (knot % 2 ? 0.0f : 0.8f) + 1.5f * static_cast<float>(i) / static_cast<float>(twigs) * 2, reach = (0.040f - 0.026f * t) * rng.in(0.45f, 1.15f);
            const vec3 out(std::cos(a), 0, std::sin(a)), over = node + reach * (0.55f * out + 0.75f * along), end = node + reach * (0.95f * out + 0.95f * along) - vec3(0, 0.12f * reach, 0);
            const vec3 across = glm::normalize(glm::cross(end - node, along) + vec3(1e-4f, 0, 0));
            for (const vec3 flat : {across, glm::normalize(glm::cross(across, end - node))}) {      // two across each other: one alone vanishes seen from its edge
                MeshData thread = ribbon({node, over, end}, std::vector<vec3>(3, flat), {0.0008f, 0.0006f, 0.0005f}, 0, 0);
                for (Vertex& v : thread.vertices) v.uv = swatch(Stalk, 0.55f);
                append(to, thread);
            }
            for (const vec3 from : {end, over}) {
                if (from == over && rng.unit() < 0.45f) continue;
                const vec3 way = glm::normalize(0.55f * along + 0.5f * out + vec3(rng.in(-0.25f, 0.25f), rng.in(-0.75f, 0.1f), rng.in(-0.25f, 0.25f))) * rng.in(0.0068f, 0.0090f), side = glm::normalize(glm::cross(way, vec3(std::sin(a), 0.4f, std::cos(a))));
                const vec2 uv = swatch(rng.unit() < 0.35f ? HeadGreen : color, rng.in(0.35f, 1));
                grain(to, from, way, side, 0.0023f, uv);
                triangle(to, from + 0.5f * way - 0.0002f * side, from + 0.5f * way + 0.0002f * side, from + 1.75f * way + 0.0015f * side, uv, uv, uv);
            }
        }
    }
}

// The heads by which one knows grasses apart. How: Close is for those beside the track, where one looks down on them from a metre.
void head(MeshData& to, Rng& rng, const std::vector<vec3>& path, int kind, Look look)
{
    const vec3 top = path.back(), along = glm::normalize(path[path.size() - 1] - path[path.size() - 2]);
    const int color = kind == 0 ? (rng.unit() < 0.6f ? HeadPurple : HeadStraw) : kind == 1 ? HeadGreen : rng.unit() < 0.3f ? HeadPurple : HeadGreen;
    if (kind == 0 && look == Look::Close) return oat_head(to, rng, path, color);
    if (kind == 2) {                    // foxtail: a slim spike with bristles all over it
        const float length = rng.in(0.045f, 0.080f), r = look == Look::Close ? 0.0021f : 0.0028f;
        const mat4 at = frame(top - along * 0.4f * length, along, {0.3f, 1, 0.1f});
        MeshData m;
        for (int ring = 0; ring < 4; ++ring) {
            const float t = static_cast<float>(ring) / 3, w = r * (ring == 0 ? 0.7f : ring == 3 ? 0.35f : 1.0f);
            for (int s = 0; s < 4; ++s) {
                const float a = static_cast<float>(s) * kPi / 2;
                const vec3 out(0, std::cos(a), std::sin(a));
                m.vertices.push_back({vec3(at * glm::vec4(vec3(length * t, 0, 0) + w * out, 1)), vec3(at * glm::vec4(out, 0)), swatch(color, 0.3f + 0.5f * t)});
            }
        }
        for (uint32_t ring = 0; ring < 3; ++ring) {
            for (uint32_t s = 0; s < 4; ++s) {
                const uint32_t a = 4 * ring + s, b = 4 * ring + (s + 1) % 4;
                m.indices.insert(m.indices.end(), {a, b, b + 4, a, b + 4, a + 4});
            }
        }
        append(to, m);
        const int bristles = look == Look::Close ? 46 : 14;
        for (int i = 0; i < bristles; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(bristles), a = 2.4f * static_cast<float>(i);
            const vec3 out = vec3(at * glm::vec4(0.9f, std::cos(a), std::sin(a), 0)), from = vec3(at * glm::vec4(length * t * 0.96f, 0, 0, 1));
            scale(to, from, out * (look == Look::Close ? 0.0052f : 0.0065f), glm::normalize(glm::cross(out, along)), look == Look::Close ? 0.0013f : 0.0022f, swatch(color, rng.in(0.4f, 1)));
        }
        return;
    }
    const int spikelets = kind == 0 ? 15 : 9;       // oat-grass: loose, all round; cocksfoot: a few thick clumps
    // Twigs come from the last straight piece of the stalk, and the topmost one from its very tip.
    const float length = std::min(kind == 0 ? rng.in(0.12f, 0.20f) : rng.in(0.06f, 0.10f), 0.95f * glm::distance(path[path.size() - 1], path[path.size() - 2]));
    for (int i = 0; i < spikelets; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(spikelets - 1), a = 2.4f * static_cast<float>(i) + rng.in(-0.4f, 0.4f), reach = (kind == 0 ? 0.030f : 0.012f) * (1.1f - t);
        const vec3 node = top - along * (length * (1 - t)), from = node + reach * vec3(std::cos(a), 0.4f, std::sin(a));
        const vec3 way = glm::normalize(along + 0.7f * vec3(std::cos(a), rng.in(-0.6f, 0.3f), std::sin(a))) * (kind == 0 ? 0.011f : 0.014f), side = glm::normalize(glm::cross(way, vec3(std::sin(a), 0.4f, std::cos(a))));
        if (kind == 0 && look != Look::Far) triangle(to, node, node + along * 0.0011f, from, swatch(Stalk, 0.6f), swatch(Stalk, 0.6f), swatch(color, 0.5f));      // the hair it hangs on
        if (look != Look::Close) {
            scale(to, kind == 0 ? from : node, way, side, kind == 0 ? 0.0036f : 0.0085f, swatch(color, rng.in(0.2f, 1)));
        } else {                        // a clump of husks, pressed together
            for (int g = 0; g < 5; ++g) grain(to, node + (from - node) * (0.15f * static_cast<float>(g)), glm::normalize(way + 0.006f * anywhere_on_ball(rng)) * 0.0085f, side, 0.0030f, swatch(color, rng.in(0.2f, 1)));
        }
    }
}

namespace {

Look g_look = Look::Near;                // of the square that is being made

// ---- Flowers: size and number after what grows in such meadows (plants.md) ----

void petals(MeshData& to, Rng& rng, const mat4& at, int count, float inner, float length, float wide, float rise, int color)
{
    for (int i = 0; i < count; ++i) {
        const float a = 2 * kPi * (static_cast<float>(i) + rng.in(-0.12f, 0.12f)) / static_cast<float>(count);
        const vec3 out(std::cos(a), 0, std::sin(a)), way = glm::normalize(out + vec3(0, rise + rng.in(-0.12f, 0.12f), 0)) * length;
        const auto w = [&](vec3 v, float s) { return vec3(at * glm::vec4(v, s)); };
        scale(to, w(out * inner, 1), w(way, 0), w(vec3(-out.z, 0, out.x), 0), wide, swatch(color, rng.in(0.55f, 1)), 0.62f);
    }
}
void button(MeshData& to, const mat4& at, float radius, float high, int color)
{
    MeshData m;
    m.vertices.push_back({vec3(at * glm::vec4(0, high, 0, 1)), {}, swatch(color, 0.9f)});
    for (int i = 0; i < 6; ++i) {
        const float a = kPi / 3 * static_cast<float>(i);
        m.vertices.push_back({vec3(at * glm::vec4(radius * std::cos(a), 0, radius * std::sin(a), 1)), {}, swatch(color, 0.4f)});
    }
    for (uint32_t i = 0; i < 6; ++i) m.indices.insert(m.indices.end(), {0, 1 + (i + 1) % 6, 1 + i});
    flat_normals(m);
    append(to, m);
}
mat4 upright(const std::vector<vec3>& path, Rng& rng, float turned)
{
    const vec3 along = glm::normalize(path.back() - path[path.size() - 2] + vec3(0, 0.03f, 0));
    const vec3 up = glm::normalize(along + turned * anywhere_on_ball(rng));
    return frame(path.back(), glm::cross(up, vec3(0.1f, 0.2f, 1)), up);
}

void daisy(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.38f, 0.68f), 0.0024f, Stalk, g_look);
    const mat4 at = upright(path, rng, 0.45f);
    petals(to, rng, at, 15, 0.006f, 0.0165f, 0.0062f, 0.08f, White);
    button(to, at * glm::translate(mat4(1), {0, 0.0005f, 0}), 0.0072f, 0.004f, DeepYellow);
    button(to, at, 0.0068f, -0.003f, FlowerGreen);             // the calyx, which holds it all together
}
void buttercup(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.42f, 0.78f), 0.0018f, Stalk, g_look);
    for (int i = 0; i < 3; ++i) {
        std::vector<vec3> way = i == 0 ? path : stalk(to, rng, path[2], rng.in(0.10f, 0.22f), 0.0012f, Stalk, g_look);
        petals(to, rng, upright(way, rng, 0.4f), 5, 0.001f, 0.0115f, 0.0115f, 0.75f, Yellow);
    }
}
}   // namespace
void ball(MeshData& to, Rng& rng, vec3 at, float radius, int scales, float long_, int color)
{
    for (int i = 0; i < scales; ++i) {
        vec3 out = anywhere_on_ball(rng);
        out.y = std::abs(out.y) * 1.2f - 0.25f;
        // From the middle outwards, where all of them grow together.
        scale(to, at + out * 0.0008f, glm::normalize(out + vec3(0, 0.3f, 0)) * (long_ + 0.45f * radius), glm::normalize(glm::cross(out, vec3(0.3f, 1, 0.2f))), long_ * 0.36f, swatch(color, rng.in(0.1f, 1)), 0.62f);
    }
}
namespace {
void clover(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.09f, 0.30f), 0.0020f, Stalk, g_look);
    ball(to, rng, path.back(), 0.012f, 26, 0.0125f, Pink);
}
void knapweed(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.40f, 0.75f), 0.0024f, Stalk, g_look);
    ball(to, rng, path.back(), 0.007f, 8, 0.012f, FlowerGreen);
    petals(to, rng, upright(path, rng, 0.3f), 14, 0.0015f, 0.0205f, 0.0045f, 0.45f, Violet);
}
void sage(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.36f, 0.62f), 0.0028f, Stalk, g_look);
    for (int i = 0; i < 26; ++i) {
        const float t = static_cast<float>(i) / 26, a = 2.1f * static_cast<float>(i);
        const vec3 at = glm::mix(path[2], path[3], t), out(std::cos(a), 0.45f, std::sin(a));
        scale(to, at, out * (0.017f * (1.15f - 0.7f * t)), glm::normalize(glm::cross(out, vec3(0, 1, 0))), 0.0075f, swatch(i % 4 == 3 ? FlowerGreen : Blue, rng.in(0.2f, 1)));
    }
}

void sorrel(MeshData& to, Rng& rng, vec3 root)      // rust-red clouds of tiny seeds above the grass
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.55f, 0.90f), 0.0030f, Rust, g_look);
    for (int i = 0; i < 34; ++i) {
        const float t = static_cast<float>(i) / 33, a = 2.4f * static_cast<float>(i), out = 0.028f * (1.1f - t);
        const vec3 node = glm::mix(path[2], path[3], t), at = node + out * vec3(std::cos(a), 0.6f, std::sin(a));
        triangle(to, node, node + vec3(0, 0.0011f, 0), at, swatch(Rust, 0.4f), swatch(Rust, 0.4f), swatch(Rust, 0.4f));       // the twig it sits on
        scale(to, at, 0.0058f * glm::normalize(vec3(std::cos(a), rng.in(-0.8f, 0.4f), std::sin(a))), vec3(-std::sin(a), 0, std::cos(a)), 0.0048f, swatch(i % 5 ? Rust : HeadGreen, rng.in(0.2f, 1)));
    }
}

// What grows in each kind of meadow: tufts of blades, stalks with heads, and flowers, all per square metre.
struct Mix {
    float tufts, low, high, wide, dry;              // blades: their lengths, how wide, how many are dry
    float stalks, stalk_low, stalk_high, dry_stalks;
    float daisies, buttercups, clovers, knapweeds, sages, sorrels;
};
constexpr Mix kMixes[] = {
    {115, 0.20f, 0.56f, 1.0f, 0.13f,  115, 0.55f, 1.00f, 0.25f,   3, 2, 1, 1, 1, 0},        // tall
    {120, 0.18f, 0.50f, 1.0f, 0.12f,  70, 0.50f, 0.92f, 0.25f,    26, 13, 10, 5, 7, 1},     // flowers
    {125, 0.34f, 0.72f, 1.4f, 0.03f,  30, 0.60f, 0.98f, 0.05f,    0, 2, 6, 0, 0, 1},        // lush: dark green, where the ground is damp and rich
    {140, 0.09f, 0.30f, 0.9f, 0.38f,  95, 0.32f, 0.62f, 0.60f,    9, 0, 4, 2, 6, 0},        // dry: low and straw-coloured, on stony places
    {125, 0.18f, 0.44f, 1.0f, 0.07f,  42, 0.45f, 0.80f, 0.12f,    2, 52, 6, 0, 0, 2},       // buttercups
    {115, 0.20f, 0.50f, 1.0f, 0.12f,  75, 0.52f, 0.92f, 0.25f,    3, 6, 2, 1, 0, 20},       // sorrel
    {300, 0.04f, 0.15f, 0.6f, 0.10f,  0, 0, 0, 0,                 0, 0, 4, 0, 0, 0},        // short, trodden
};

}   // namespace

// book-begin: sward
void sward(std::vector<Part>& parts, Sward kind, float size, uint64_t seed, float density, Look look)
{
    Rng rng(seed * 977 + 13);
    MeshData m;
    const Mix& mix = kMixes[static_cast<int>(kind)];
    const int pieces = look == Look::Far ? (density < 0.2f ? 1 : 2) : 4;
    g_look = look;
    // Roots stand in cells, one in each: chance alone leaves bare spots and crowds.
    const auto strewn = [&](float per_metre, const auto& plant) {
        const int n = static_cast<int>(std::lround(size * std::sqrt(per_metre * density)));
        for (int i = 0; i < n * n; ++i) {
            const float x = (static_cast<float>(i % n) + rng.unit()) / static_cast<float>(n) - 0.5f, z = (static_cast<float>(i / n) + rng.unit()) / static_cast<float>(n) - 0.5f;
            plant(vec3(x * size, 0, z * size));
        }
    };
    const float wider = 1 / std::sqrt(std::min(density, 1.0f));     // fewer blades are wider ones
    strewn(mix.tufts, [&](vec3 at) {
        const float tall = rng.in(0.7f, 1.2f);
        for (int blades = static_cast<int>(rng.in(7, 14)); blades-- > 0;) {
            const vec3 root = at + 0.028f * vec3(rng.in(-1, 1), 0, rng.in(-1, 1));
            blade(m, rng, root, tall * rng.in(mix.low, mix.high), wider * mix.wide * rng.in(0.0034f, 0.0066f), mix.dry, pieces, look);
        }
    });
    const bool low = kind == Sward::Short;
    strewn(low ? 45.0f : look == Look::Far ? 34.0f : 64.0f, [&](vec3 at) {                      // broad leaves near the ground: plantain, sorrel, clover
        for (int leaves = 5; leaves-- > 0;) blade(m, rng, at, low ? rng.in(0.03f, 0.08f) : rng.in(0.10f, 0.26f), rng.in(0.012f, 0.026f), 0.02f, 3, look);
    });
    int which = 0;
    strewn(mix.stalks, [&](vec3 at) {
        const int grass = which++ % 5 < 3 ? 0 : which % 2 ? 1 : 2;
        const float high = rng.in(mix.stalk_low, mix.stalk_high) * (grass == 0 ? 1.0f : 0.84f);
        head(m, rng, stalk(m, rng, at, high, wider * 0.0021f, rng.unit() < mix.dry_stalks ? DryStalk : Stalk, look), grass, look);
    });
    strewn(mix.daisies, [&](vec3 at) { daisy(m, rng, at); });
    strewn(mix.buttercups, [&](vec3 at) { buttercup(m, rng, at); });
    strewn(mix.clovers, [&](vec3 at) { clover(m, rng, at); });
    strewn(mix.knapweeds, [&](vec3 at) { knapweed(m, rng, at); });
    strewn(mix.sages, [&](vec3 at) { sage(m, rng, at); });
    strewn(mix.sorrels, [&](vec3 at) { sorrel(m, rng, at); });
    parts.push_back({"meadow", std::move(m)});
}
// book-end: sward

}   // namespace land
