// A hay meadow in June. What one sees from standing height is not blades but the fine stalks above them with their heads, purple-brown and straw, and
// flowers among them in patches. Blades fill what is below. Everything in one square is one mesh with one material: its colours are all in one picture (pictures.cpp).
#include "land.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

constexpr int kShades = 32;             // columns of the picture's upper half, each a blade from root (v = 0) to tip; the last four are dry
enum Swatch { White, Yellow, DeepYellow, Pink, Violet, Blue, Stalk, DryStalk, HeadPurple, HeadStraw, HeadGreen, FlowerGreen };

vec2 swatch(int which, float light) { return {(static_cast<float>(which) + 0.5f) / 16, 0.52f + 0.46f * std::clamp(light, 0.0f, 1.0f)}; }
float shade(Rng& rng, float dry)
{
    const int column = rng.unit() < dry ? kShades - 1 - static_cast<int>(rng.next() % 4) : static_cast<int>(rng.next() % (kShades - 4));
    return (static_cast<float>(column) + 0.5f) / static_cast<float>(kShades);
}

// A curve that rises from `root` and leans over: `out` metres to the side at its tip.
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

void blade(MeshData& to, Rng& rng, vec3 root, float high, float wide, float dry, int pieces)
{
    const float a = rng.in(0, 2 * kPi), out = high * rng.in(0.12f, 0.85f), twist = rng.in(-0.7f, 0.7f);
    const std::vector<vec3> path = bow(root, a, high, out, rng.in(0.02f, 0.45f) * out / high, pieces);
    std::vector<vec3> sides;
    std::vector<float> widths;
    for (int i = 0; i <= pieces; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(pieces), b = a + kPi / 2 + twist * t;
        sides.push_back({std::cos(b), 0.25f * std::sin(9 * twist), std::sin(b)});
        widths.push_back(i == pieces ? 0 : wide * (0.75f + 0.5f * t) * (t > 0.7f ? 0.7f : 1.0f));
    }
    const float u = shade(rng, dry);
    MeshData m = ribbon(path, sides, widths, u, u);
    for (Vertex& v : m.vertices) v.uv.y = 0.01f + 0.47f * v.uv.y;
    append(to, m);
}

std::vector<vec3> stalk(MeshData& to, Rng& rng, vec3 root, float high, float wide, int color)
{
    const float a = rng.in(0, 2 * kPi);
    const std::vector<vec3> path = bow(root, a, high, high * rng.in(0.03f, 0.28f), 0.03f, 3);
    const float b = rng.in(0, 2 * kPi);
    MeshData m = ribbon(path, std::vector<vec3>(4, vec3(std::cos(b), 0, std::sin(b))), {wide, wide, wide * 0.8f, wide * 0.6f}, 0, 0);
    for (Vertex& v : m.vertices) v.uv = swatch(color, 0.2f + 0.7f * v.uv.y);
    append(to, m);
    return path;
}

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

// The heads by which one knows grasses apart.
void head(MeshData& to, Rng& rng, const std::vector<vec3>& path, int kind, bool close_up)
{
    const vec3 top = path.back(), along = glm::normalize(path[path.size() - 1] - path[path.size() - 2]);
    const int color = kind == 0 ? (rng.unit() < 0.6f ? HeadPurple : HeadStraw) : kind == 1 ? HeadGreen : rng.unit() < 0.5f ? HeadPurple : HeadGreen;
    if (kind == 2) {                    // foxtail: a tight spike
        const float length = rng.in(0.045f, 0.080f), r = 0.0028f;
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
        for (int i = 0; i < 14; ++i) {                              // and bristles all over it
            const float t = (static_cast<float>(i) + 0.5f) / 14, a = 2.4f * static_cast<float>(i);
            const vec3 out = vec3(at * glm::vec4(0.5f, std::cos(a), std::sin(a), 0)), from = vec3(at * glm::vec4(length * t, 0, 0, 1));
            scale(to, from, out * 0.0065f, glm::normalize(glm::cross(out, along)), 0.0022f, swatch(color, 0.9f));
        }
        return;
    }
    const int spikelets = kind == 0 ? 15 : 9;       // oat-grass: loose, all round; cocksfoot: a few thick clumps
    const float length = kind == 0 ? rng.in(0.12f, 0.20f) : rng.in(0.06f, 0.10f);
    for (int i = 0; i < spikelets; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(spikelets), a = 2.4f * static_cast<float>(i) + rng.in(-0.4f, 0.4f), reach = (kind == 0 ? 0.030f : 0.012f) * (1.1f - t);
        const vec3 node = top + along * (length * (t - 0.85f)), from = node + reach * vec3(std::cos(a), 0.4f, std::sin(a));
        if (kind == 0 && close_up) triangle(to, node, node + along * 0.0011f, from, swatch(Stalk, 0.6f), swatch(Stalk, 0.6f), swatch(color, 0.5f));      // the hair it hangs on
        const vec3 way = glm::normalize(along + 0.7f * vec3(std::cos(a), rng.in(-0.6f, 0.3f), std::sin(a))) * (kind == 0 ? 0.011f : 0.014f);
        scale(to, from, way, glm::normalize(glm::cross(way, vec3(std::sin(a), 0.4f, std::cos(a)))), kind == 0 ? 0.0036f : 0.0085f, swatch(color, rng.in(0.2f, 1)));
    }
}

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
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.38f, 0.68f), 0.0024f, Stalk);
    const mat4 at = upright(path, rng, 0.45f);
    petals(to, rng, at, 15, 0.006f, 0.0165f, 0.0062f, 0.08f, White);
    button(to, at * glm::translate(mat4(1), {0, 0.0005f, 0}), 0.0072f, 0.004f, DeepYellow);
}
void buttercup(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.42f, 0.78f), 0.0018f, Stalk);
    for (int i = 0; i < 3; ++i) {
        std::vector<vec3> way = i == 0 ? path : stalk(to, rng, path[2], rng.in(0.10f, 0.22f), 0.0012f, Stalk);
        petals(to, rng, upright(way, rng, 0.4f), 5, 0.001f, 0.0115f, 0.0115f, 0.75f, Yellow);
    }
}
void ball(MeshData& to, Rng& rng, vec3 at, float radius, int scales, float long_, int color)
{
    for (int i = 0; i < scales; ++i) {
        vec3 out = anywhere_on_ball(rng);
        out.y = std::abs(out.y) * 1.2f - 0.25f;
        scale(to, at + out * radius * 0.45f, glm::normalize(out + vec3(0, 0.3f, 0)) * long_, glm::normalize(glm::cross(out, vec3(0.3f, 1, 0.2f))), long_ * 0.36f, swatch(color, rng.in(0.1f, 1)));
    }
}
void clover(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.09f, 0.30f), 0.0020f, Stalk);
    ball(to, rng, path.back(), 0.012f, 26, 0.0125f, Pink);
}
void knapweed(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.40f, 0.75f), 0.0024f, Stalk);
    ball(to, rng, path.back(), 0.007f, 8, 0.012f, FlowerGreen);
    petals(to, rng, upright(path, rng, 0.3f), 14, 0.003f, 0.019f, 0.0045f, 0.45f, Violet);
}
void sage(MeshData& to, Rng& rng, vec3 root)
{
    const std::vector<vec3> path = stalk(to, rng, root, rng.in(0.36f, 0.62f), 0.0028f, Stalk);
    for (int i = 0; i < 26; ++i) {
        const float t = static_cast<float>(i) / 26, a = 2.1f * static_cast<float>(i);
        const vec3 at = glm::mix(path[2], path[3] + vec3(0, 0.05f, 0), t), out(std::cos(a), 0.45f, std::sin(a));
        scale(to, at, out * (0.017f * (1.15f - 0.7f * t)), glm::normalize(glm::cross(out, vec3(0, 1, 0))), 0.0075f, swatch(i % 4 == 3 ? FlowerGreen : Blue, rng.in(0.2f, 1)));
    }
}

}   // namespace

// book-begin: sward
void sward(std::vector<Part>& parts, Sward kind, float size, uint64_t seed, float density, int pieces)
{
    Rng rng(seed * 977 + 13);
    MeshData m;
    const bool low = kind == Sward::Short;
    // Roots stand in cells, one in each: chance alone leaves bare spots and crowds.
    const auto strewn = [&](float per_metre, const auto& plant) {
        const int n = std::max(static_cast<int>(std::lround(size * std::sqrt(per_metre * density))), 1);
        for (int i = 0; i < n * n; ++i) {
            const float x = (static_cast<float>(i % n) + rng.unit()) / static_cast<float>(n) - 0.5f, z = (static_cast<float>(i / n) + rng.unit()) / static_cast<float>(n) - 0.5f;
            plant(vec3(x * size, 0, z * size));
        }
    };
    const float wider = 1 / std::sqrt(std::min(density, 1.0f));     // fewer blades are wider ones
    strewn(low ? 300.0f : 95.0f, [&](vec3 at) {
        const float tall = rng.in(0.7f, 1.2f);
        for (int blades = static_cast<int>(rng.in(7, 14)); blades-- > 0;) {
            const vec3 root = at + 0.028f * vec3(rng.in(-1, 1), 0, rng.in(-1, 1));
            const float high = tall * (low ? rng.in(0.04f, 0.15f) : rng.in(0.20f, 0.56f));
            blade(m, rng, root, high, wider * (low ? rng.in(0.0025f, 0.0040f) : rng.in(0.0032f, 0.0065f)), low ? 0.10f : 0.13f, pieces);
        }
    });
    strewn(low ? 45.0f : 34.0f, [&](vec3 at) {                      // broad leaves near the ground: plantain, sorrel, clover
        for (int leaves = 5; leaves-- > 0;) blade(m, rng, at, low ? rng.in(0.03f, 0.08f) : rng.in(0.10f, 0.26f), rng.in(0.012f, 0.026f), 0.02f, 3);
    });
    if (low) {
        strewn(4, [&](vec3 at) { clover(m, rng, at); });
    } else {
        int which = 0;
        strewn(kind == Sward::Flowers ? 70.0f : 115.0f, [&](vec3 at) {
            const int grass = which++ % 5 < 3 ? 0 : which % 2 ? 1 : 2;
            const float high = grass == 0 ? rng.in(0.62f, 1.02f) : rng.in(0.48f, 0.86f);
            head(m, rng, stalk(m, rng, at, high, wider * 0.0021f, rng.unit() < 0.25f ? DryStalk : Stalk), grass, pieces > 2);
        });
        const float many = kind == Sward::Flowers ? 1.0f : 0.12f;
        strewn(26 * many, [&](vec3 at) { daisy(m, rng, at); });
        strewn(14 * many, [&](vec3 at) { buttercup(m, rng, at); });
        strewn(10 * many, [&](vec3 at) { clover(m, rng, at); });
        strewn(5 * many, [&](vec3 at) { knapweed(m, rng, at); });
        strewn(7 * many, [&](vec3 at) { sage(m, rng, at); });
    }
    parts.push_back({"meadow", std::move(m)});
}
// book-end: sward

}   // namespace land
