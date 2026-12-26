// The parts of houses, and what stands around them. A part is made when it is first asked for and stored once. Sizes are those that carpenters and plumbers use, in metres.
#include "home.h"
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>

namespace land {

namespace {

constexpr float kWood = 1.2f, kStone = 1.5f;        // metres that their pictures are wide
Rng& any()                                          // for what is different each time
{
    static Rng rng(8600);
    return rng;
}
mat4 at(float x, float y, float z) { return glm::translate(mat4(1), {x, y, z}); }

void face(MeshData& m, vec3 a, vec3 b, vec3 c, vec3 d, vec2 ua, vec2 ub, vec2 uc, vec2 ud) { land::face(m, {a, b, c, d}, {ua, ub, uc, ud}); }

MeshData mirrored(MeshData m)               // left becomes right
{
    for (Vertex& v : m.vertices) v.position.x = -v.position.x, v.normal.x = -v.normal.x;
    for (size_t i = 0; i < m.indices.size(); i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    return m;
}

// Glass of a hundred years ago was not flat, and no pane sits quite straight: each mirrors another piece of the sky.
MeshData pane(vec2 low, vec2 high, float z, const std::function<vec2(vec2)>& uv, uint64_t seed)
{
    Rng rng(seed);
    const vec2 tilt(rng.in(-0.006f, 0.006f), rng.in(-0.006f, 0.006f));
    constexpr int kAcross = 4, kUp = 6;
    MeshData m;
    for (int j = 0; j <= kUp; ++j) {
        for (int i = 0; i <= kAcross; ++i) {
            const vec2 p = glm::mix(low, high, vec2(i, j) / vec2(kAcross, kUp));
            m.vertices.push_back({{p, z}, glm::normalize(vec3(tilt + vec2(rng.in(-0.0035f, 0.0035f), rng.in(-0.0035f, 0.0035f)), 1)), uv(p)});
        }
    }
    constexpr uint32_t kRow = kAcross + 1;
    for (uint32_t j = 0; j < kUp; ++j) for (uint32_t i = 0; i < kAcross; ++i) m.indices.insert(m.indices.end(), {j * kRow + i, j * kRow + i + 1, (j + 1) * kRow + i + 1, j * kRow + i, (j + 1) * kRow + i + 1, (j + 1) * kRow + i});
    return m;
}

// Four boards around a hole, from its edge outwards; `front` and `back` along z.
void ring(Kit& kit, const char* material, vec2 low, vec2 high, float wide, float back, float front, float bevel, bool wood)
{
    kit.add(material, bar({low.x - wide, high.y, back}, {high.x + wide, high.y + wide, front}, bevel, wood));
    kit.add(material, bar({low.x - wide, low.y - wide, back}, {high.x + wide, low.y, front}, bevel, wood));
    kit.add(material, bar({low.x - wide, low.y, back}, {low.x, high.y, front}, bevel, wood));
    kit.add(material, bar({high.x, low.y, back}, {high.x + wide, high.y, front}, bevel, wood));
}

// The sides of a hole in a wall, from its front to `deep` inside.
MeshData reveal(float w, float h, float deep, float front, float uv)
{
    MeshData m;
    const float x = w / 2;
    const auto side = [&](vec3 a, vec3 b) {         // from a to b along the edge; the hole is to the left
        const vec3 in(0, 0, -deep - front);
        a.z = b.z = front;
        const float l = glm::distance(a, b) / uv, d = (deep + front) / uv;
        face(m, b, a, a + in, b + in, {l, 0}, {0, 0}, {0, d}, {l, d});
    };
    side({-x, 0, 0}, {-x, h, 0}), side({-x, h, 0}, {x, h, 0}), side({x, h, 0}, {x, 0, 0}), side({x, 0, 0}, {-x, 0, 0});
    return m;
}

}   // namespace

// ---- Shapes ----------------------------------------------------------------------------------------------------

void Kit::add(const char* material, const MeshData& m, const mat4& by) { parts.push_back({material, by == mat4(1) ? m : moved(m, by)}); }

int once(const std::string& name, const std::function<void(Kit&)>& make)
{
    static std::map<std::string, int> made;
    if (const auto found = made.find(name); found != made.end()) return found->second;
    Kit kit;
    make(kit);
    return made[name] = file().mesh(name, kit.parts);
}

MeshData bar(vec3 low, vec3 high, float bevel, bool wood)
{
    const vec3 size = high - low, middle = (low + high) * 0.5f;
    const vec2 offset(any().unit(), any().unit());
    const float uv = wood ? kWood : kStone;
    if (bevel > 0) return moved(finish(rounded_box(size, bevel, {uv, wood ? Grain::AlongV : Grain::None, offset})), glm::translate(mat4(1), middle));
    MeshData m;
    const int longest = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
    for (int side = 0; side < 6; ++side) {
        const int n = side / 2;
        int a = (n + 1) % 3, b = (n + 2) % 3;
        if (side % 2) std::swap(a, b);
        vec3 p[4];
        vec2 t[4];
        for (int k = 0; k < 4; ++k) {
            p[k][n] = side % 2 ? low[n] : high[n];
            p[k][a] = k == 1 || k == 2 ? high[a] : low[a];
            p[k][b] = k >= 2 ? high[b] : low[b];
            const int along = !wood ? (n == 1 ? 2 : 1) : n == longest ? a : longest, across = 3 - n - along;
            t[k] = vec2(p[k][across], -p[k][along]) / uv + offset + vec2(0.37f, 0.61f) * static_cast<float>(side);
        }
        face(m, p[0], p[1], p[2], p[3], t[0], t[1], t[2], t[3]);
    }
    return m;
}

MeshData beam(vec3 from, vec3 to, float wide, float high, float bevel)
{
    const vec3 way = to - from, up = std::abs(way.y) > 0.99f * glm::length(way) ? vec3(0, 0, 1) : vec3(0, 1, 0);
    const float half = glm::length(way) / 2;
    return moved(bar({-half, -high / 2, -wide / 2}, {half, high / 2, wide / 2}, bevel), frame((from + to) * 0.5f, way, up));
}

MeshData pipe(const std::vector<vec3>& path, float radius, int sides) { return finish(tube(path, [radius](float) { return radius; }, sides, false)); }

MeshData cloth(float wide, float high, float blown, uint64_t seed)
{
    const auto number = static_cast<uint32_t>(seed);
    const int nu = std::max(static_cast<int>(wide / 0.05f), 6), nv = std::max(static_cast<int>(high / 0.06f), 6);
    return finish(sheet(nu, nv, [=](float u, float v) {
        const float down = (1 - v) * high, x = u - 0.5f, sags = 0.035f * wide * (1 - 4 * x * x), loose = 1 - std::exp(-2.2f * down);
        const float folds = std::sin(u * wide * 17 + 3 * noise2({u * 3, down}, 0, 0, number)) * (0.012f + 0.030f * loose) + 0.05f * loose * noise2({u * wide * 2.2f, down * 1.6f}, 0, 0, number + 1);
        return vec3(x * wide * (1 - 0.03f * loose) + 0.02f * down * noise2({down * 2, 4}, 0, 0, number + 2), -down * (1 - 0.25f * blown * blown) - sags * std::exp(-3 * down), folds + blown * down * (0.35f + 0.65f * down / high));
    }, [=](float u, float v) { return vec2(u * wide, (1 - v) * high); }), 80);
}

MeshData recolored(MeshData m, int color, float from, float to)
{
    float top = 1e-3f;
    for (const Vertex& v : m.vertices) top = std::max(top, v.position.y);
    for (Vertex& v : m.vertices) v.uv = swatch(color, glm::mix(from, to, saturate(v.position.y / top)));
    return m;
}

// ---- Windows and doors -----------------------------------------------------------------------------------------

vec2 window_size(Window kind)
{
    static constexpr vec2 sizes[] = {{1.02f, 1.36f}, {0.62f, 0.74f}, {0.84f, 1.08f}, {0.86f, 0.58f}};
    return sizes[static_cast<size_t>(kind)];
}

// Two wings that open inwards, bars across them, a sill of zinc.
int window(Window kind, int behind, bool stone)
{
    static constexpr const char* names[] = {"tall", "small", "attic", "stable"};
    const vec2 size = window_size(kind);
    const float x = size.x / 2, h = size.y;
    const std::string name = std::format("{} window {}", names[static_cast<size_t>(kind)], stone ? "in stone" : "in plaster");
    const int bare = once(name, [&](Kit& kit) {
        const char* frame_of = stone ? "sandstone" : "wall trim";
        const float proud = stone ? 0.022f : 0.012f, wide = stone ? 0.155f : 0.125f;
        ring(kit, frame_of, {-x, 0}, {x, h}, wide, -0.05f, proud, stone ? 0.006f : 0, false);
        kit.add(frame_of, reveal(size.x, h, 0.17f, 0, 1.5f));
        ring(kit, "paint white", {-x + 0.045f, 0.055f}, {x - 0.045f, h - 0.045f}, 0.055f, -0.17f, -0.100f, 0, true);
        const bool two = kind != Window::Small && kind != Window::Stable;
        const float in_low = 0.050f, in_high = h - 0.040f, z0 = -0.150f, z1 = -0.086f;
        for (const float s : {-1.0f, 1.0f}) {
            if (!two && s > 0) break;
            const float a = two ? (s < 0 ? -x + 0.040f : 0.004f) : -x + 0.040f, b = two ? (s < 0 ? -0.004f : x - 0.040f) : x - 0.040f;
            kit.add("paint white", bar({a, in_low, z0}, {a + 0.050f, in_high, z1}));
            kit.add("paint white", bar({b - 0.050f, in_low, z0}, {b, in_high, z1}));
            kit.add("paint white", bar({a + 0.050f, in_low, z0}, {b - 0.050f, in_low + 0.070f, z1}));
            kit.add("paint white", bar({a + 0.050f, in_high - 0.050f, z0}, {b - 0.050f, in_high, z1}));
            const int bars = kind == Window::Tall ? 2 : kind == Window::Stable ? 0 : 1;
            for (int i = 1; i <= bars; ++i) {
                const float y = glm::mix(in_low + 0.07f, in_high - 0.05f, static_cast<float>(i) / static_cast<float>(bars + 1));
                kit.add("paint white", bar({a + 0.050f, y - 0.011f, z0 + 0.02f}, {b - 0.050f, y + 0.011f, z1 - 0.004f}));
            }
        }
        if (two) kit.add("paint white", bar({-0.022f, in_low, z1 - 0.01f}, {0.022f, in_high, z1 + 0.012f}));
        MeshData sill = bar({-x - 0.06f, -0.012f, -0.10f}, {x + 0.06f, 0.012f, 0.075f}, 0.004f, false);
        for (Vertex& v : sill.vertices) v.position.y += 0.012f - 0.16f * (v.position.z + 0.10f);           // water shall run off
        kit.add("zinc", sill);
    });
    const int glass = once(std::format("{} glass {}", names[static_cast<size_t>(kind)], behind), [&](Kit& kit) {
        const vec2 cell(static_cast<float>(behind % 4), static_cast<float>(behind / 4));
        const auto uv = [&](vec2 p) { return (cell + 0.015f + 0.97f * vec2(p.x / size.x + 0.5f, 1 - p.y / h)) / vec2(4, 2); };
        const auto seed = static_cast<uint64_t>(behind * 10 + static_cast<int>(kind));
        kit.add("panes", pane({-x + 0.05f, 0.06f}, {0, h - 0.05f}, -0.118f, uv, seed));
        kit.add("panes", pane({0, 0.06f}, {x - 0.05f, h - 0.05f}, -0.118f, uv, seed + 5));
    });
    static std::map<std::pair<int, int>, int> whole;
    const auto [found, isnew] = whole.try_emplace({bare, glass});
    if (isnew) {
        found->second = file().combined("window", {bare, glass});
        file().leaves_streaks(found->second, {{{0, -0.03f, 0}, x + 0.05f, 1.3f}});
    }
    return found->second;
}

static const char* paint_of(Paint color) { return color == Paint::Green ? "paint green" : color == Paint::Brown ? "paint brown" : "paint blue"; }
// The same in another colour, also once.
static int in_colour(int mesh, const char* from, const char* to)
{
    static std::map<std::pair<int, std::string>, int> made;
    if (std::string(from) == to) return mesh;
    const auto [found, isnew] = made.try_emplace({mesh, to});
    if (isnew) found->second = file().repainted(to, mesh, from, to);
    return found->second;
}

int shutters(Window kind, Paint color)
{
    const int green = once(std::format("shutters {}", static_cast<int>(kind)), [&](Kit& kit) {
        const vec2 size = window_size(kind);
        const float wide = size.x / 2 - 0.005f, h = size.y + 0.02f, edge = 0.060f;
        MeshData m;
        for (const float x : {0.0f, wide - edge}) append(m, bar({x, -0.01f, 0.030f}, {x + edge, h, 0.062f}));
        for (const float y : {-0.01f, 0.46f * h, h - edge}) append(m, bar({edge, y, 0.030f}, {wide - edge, y + 0.065f, 0.062f}));
        for (float y = 0.095f; y < h - edge - 0.03f; y += 0.047f) {
            if (std::abs(y - 0.46f * h - 0.03f) < 0.055f) continue;
            append(m, moved(bar({edge - 0.004f, -0.027f, -0.004f}, {wide - edge + 0.004f, 0.027f, 0.004f}), at(0, y, 0.046f) * glm::rotate(mat4(1), glm::radians(-38.0f), vec3(1, 0, 0))));
        }
        MeshData iron;
        for (const float y : {0.16f, h - 0.20f}) append(iron, bar({-0.05f, y, 0.062f}, {0.20f, y + 0.032f, 0.067f}, 0, false));
        const float x = size.x / 2 + 0.050f;                // open, they lie flat on the wall
        kit.add("paint green", m, at(x, 0, 0)), kit.add("paint green", mirrored(m), at(-x, 0, 0));
        kit.add("iron", iron, at(x, 0, 0)), kit.add("iron", mirrored(iron), at(-x, 0, 0));
    });
    return in_colour(green, "paint green", paint_of(color));
}

// A frame of sandstone, a leaf of oak with six fields, and a light above it.
int front_door(Paint color)
{
    const int oak = once("front door", [](Kit& kit) {
        const float x = kDoor.x / 2, h = kDoor.y, leaf = 2.06f, back = -0.215f;
        // Blocks as they were cut, not one long piece.
        Rng rng(8601);
        for (const float s : {-1.0f, 1.0f}) {
            float y = -0.02f;
            for (const float high : {0.52f, 0.70f, 0.61f, 0.71f}) {
                const float wide = rng.in(0.165f, 0.18f);
                kit.add("sandstone", bar({s < 0 ? -x - wide : x, y, -0.06f}, {s < 0 ? -x : x + wide, y + high - 0.004f, 0.028f}, 0.008f, false));
                y += high;
            }
        }
        kit.add("sandstone", bar({-x - 0.21f, h, -0.06f}, {x + 0.21f, h + 0.20f, 0.030f}, 0.010f, false));
        kit.add("sandstone", bar({-x - 0.10f, h + 0.20f, -0.06f}, {x + 0.10f, h + 0.245f, 0.085f}, 0.012f, false));
        kit.add("sandstone", reveal(kDoor.x, h, 0.26f, 0, kStone));
        kit.add("sandstone", bar({-x, -0.05f, -0.26f}, {x, 0.022f, 0.045f}, 0.010f, false));

        ring(kit, "oak", {-x + 0.035f, 0.02f}, {x - 0.035f, h - 0.035f}, 0.035f, back - 0.03f, back + 0.055f, 0, true);
        kit.add("oak", bar({-x + 0.03f, leaf, back - 0.02f}, {x - 0.03f, leaf + 0.075f, back + 0.065f}, 0.008f));
        const float w = x - 0.040f;
        kit.add("oak", bar({-w, 0.030f, back - 0.02f}, {w, leaf - 0.004f, back + 0.005f}));
        const float edge = 0.115f, front = back + 0.024f, rows[] = {0.030f, 0.250f, 0.880f, 1.050f, 1.930f, leaf - 0.004f};
        for (const float s : {-w, w - edge, -edge / 2}) kit.add("oak", bar({s, 0.030f, back}, {s + edge, leaf - 0.004f, front}, 0.005f));
        for (int r = 0; r < 6; r += 2) for (const float s : {-w + edge, edge / 2}) kit.add("oak", bar({s, rows[r], back}, {s + w - 1.5f * edge, rows[r + 1], front - 0.001f}, 0.004f));
        for (const float s : {-w + edge, edge / 2}) {
            const float a = s + 0.022f, b = s + w - 1.5f * edge - 0.022f;
            kit.add("oak", bar({a, rows[1] + 0.022f, back}, {b, rows[2] - 0.022f, back + 0.020f}, 0.013f));
            // The upper fields are glass, with bars crossed in front of it.
            kit.add("panes", pane({a - 0.02f, rows[3]}, {b + 0.02f, rows[4]}, back + 0.007f, [&](vec2 p) { return (vec2(2.2f, 0.25f) + 0.5f * vec2((p.x - a) / (b - a), (rows[4] - p.y) / (rows[4] - rows[3]))) / vec2(4, 2); }, 77));
            kit.add("oak", bar({(a + b) / 2 - 0.010f, rows[3], back + 0.006f}, {(a + b) / 2 + 0.010f, rows[4], back + 0.020f}));
            for (int i = 1; i < 4; ++i) kit.add("oak", bar({a - 0.02f, glm::mix(rows[3], rows[4], 0.25f * static_cast<float>(i)) - 0.010f, back + 0.006f}, {b + 0.02f, glm::mix(rows[3], rows[4], 0.25f * static_cast<float>(i)) + 0.010f, back + 0.019f}));
        }
        kit.add("panes", pane({-w, leaf + 0.075f}, {w, h - 0.035f}, back + 0.01f, [&](vec2 p) { return vec2(0.27f + 0.2f * (p.x / w * 0.5f + 0.5f), 0.30f - 0.05f * (p.y - leaf)); }, 78));
        for (const float s : {-0.33f, 0.0f, 0.33f}) kit.add("oak", bar({s * 1.5f * w - 0.011f, leaf + 0.07f, back + 0.005f}, {s * 1.5f * w + 0.011f, h - 0.03f, back + 0.03f}));
        kit.add("oak", beam({-w, 0.075f, back + 0.045f}, {w, 0.075f, back + 0.045f}, 0.045f, 0.060f, 0.010f));      // it throws the rain off
        kit.add("iron", bar({w - 0.085f, 0.93f, front}, {w - 0.040f, 1.17f, front + 0.005f}, 0.002f, false));
        kit.add("iron", pipe({{w - 0.062f, 1.09f, front}, {w - 0.062f, 1.09f, front + 0.045f}, {w - 0.075f, 1.09f, front + 0.058f}, {w - 0.180f, 1.087f, front + 0.055f}}, 0.0085f));
        kit.add("mat", bar({-0.33f, 0.0f, 0.12f}, {0.33f, 0.018f, 0.50f}, 0.006f, false));
    });
    return color == Paint::None ? oak : in_colour(oak, "oak", paint_of(color));
}

// Worn where everybody steps.
int door_steps(int count)
{
    return once(std::format("door steps {}", count), [&](Kit& kit) {
        constexpr float kWide = 1.72f, kLanding = 1.16f, kTread = 0.30f;
        for (int i = 0; i < count; ++i) {
            const float top = -kStep * static_cast<float>(i), out = kLanding + kTread * static_cast<float>(i), back = i == 0 ? 0.0f : out - kTread - 0.12f;
            MeshData m = rounded_box({kWide, kStep - 0.004f, out - back}, 0.014f, {kStone, Grain::None, {any().unit(), any().unit()}}, {10, 1, i == 0 ? 6 : 3});
            displace(m, [&](vec3 p) {
                const float x = p.x / (kWide / 2), walked = std::exp(-6 * x * x), edge = ramp(0.35f, 0.0f, (out - back) / 2 - p.z);
                return p.y > 0 ? vec3(0.004f * noise2(vec2(p.x, p.z) * 9.0f, 0, 0, 861), -0.012f * walked * (0.4f + 0.6f * edge) + 0.0025f * noise2(vec2(p.x, p.z) * 7.0f, 0, 0, 860), 0) : vec3(0);
            });
            kit.add("sandstone", moved(finish(m, 50), at(0, top - kStep / 2, (out + back) / 2)));
        }
        const float below = -kStep * static_cast<float>(count);
        kit.add("sandstone", bar({-kWide / 2 + 0.03f, below - 0.9f, 0}, {kWide / 2 - 0.03f, below + 0.01f, kLanding + kTread * static_cast<float>(count - 1) - 0.03f}, 0, false));
        // A handrail of iron on the left.
        const float x = -kWide / 2 + 0.07f, last = kLanding + kTread * static_cast<float>(count - 1) - 0.12f, foot = -kStep * static_cast<float>(count - 1);
        kit.add("iron", pipe({{x, -0.02f, kLanding - 0.10f}, {x, 0.93f, kLanding - 0.10f}}, 0.011f, 6));
        kit.add("iron", pipe({{x, foot - 0.02f, last}, {x, foot + 0.93f, last}}, 0.011f, 6));
        kit.add("iron", pipe({{x, -0.02f, 0.10f}, {x, 0.93f, 0.10f}}, 0.011f, 6));
        kit.add("iron", pipe({{x, 0.93f, 0.02f}, {x, 0.93f, kLanding - 0.16f}, {x, 0.925f, kLanding - 0.06f}, {x, foot + 0.95f, last - 0.02f}, {x, foot + 0.91f, last + 0.06f}, {x, foot + 0.84f, last + 0.07f}, {x, foot + 0.83f, last + 0.03f}}, 0.017f, 8));
        kit.add("iron", pipe({{x, 0.45f, 0.10f}, {x, 0.45f, kLanding - 0.10f}, {x, foot + 0.45f, last}}, 0.008f, 6));
    });
}

int porch()
{
    return once("porch", [](Kit& kit) {
        constexpr float kHalf = 1.02f, kOut = 0.98f, kTop = 3.42f, kFalls = 0.52f;
        const vec3 down = glm::normalize(vec3(0, -kFalls, 1));
        const float length = kOut * std::sqrt(1 + kFalls * kFalls);
        for (const float s : {-1.0f, 1.0f}) {
            const float x = s * (kHalf - 0.16f);
            kit.add("wood brown", bar({x - 0.045f, kTop - 1.15f, 0}, {x + 0.045f, kTop - 0.07f, 0.09f}, 0.006f));
            kit.add("wood brown", beam({x, kTop - 0.075f, 0.02f}, vec3(x, kTop - 0.075f, 0.02f) + down * (length - 0.04f), 0.085f, 0.095f, 0.006f));
            MeshData strut;                     // carved in a curve
            const std::vector<vec3> bend = curve({{x, kTop - 1.05f, 0.09f}, {x, kTop - 0.86f, 0.24f}, {x, kTop - 0.66f, 0.50f}, {x, kTop - 0.52f, 0.74f}}, 3);
            for (size_t i = 0; i + 1 < bend.size(); ++i) append(strut, beam(bend[i], bend[i + 1] + 0.01f * (bend[i + 1] - bend[i]), 0.07f, 0.085f));
            kit.add("wood brown", strut);
        }
        for (int i = 0; i < 7; ++i) {           // boards under the tiles
            const float t0 = length * static_cast<float>(i) / 7, t1 = length * static_cast<float>(i + 1) / 7 - 0.004f;
            kit.add("wood brown", beam(vec3(-kHalf, kTop, 0) + down * ((t0 + t1) / 2), vec3(kHalf, kTop, 0) + down * ((t0 + t1) / 2), t1 - t0, 0.022f), mat4(1));
        }
        // Four rows of tiles, one lying on the other.
        MeshData tiles;
        const vec3 up = glm::normalize(glm::cross(down, vec3(1, 0, 0)));
        for (int r = 0; r < 6; ++r) {
            const float a = length * static_cast<float>(r) / 6, b = length * static_cast<float>(r + 1) / 6 + 0.035f, v = 0.25f + static_cast<float>(r) / 16;
            const vec3 l(-kHalf - 0.03f, kTop + 0.012f, 0), w(2 * kHalf + 0.06f, 0, 0), p = l + down * a + up * 0.012f, q = l + down * b + up * 0.036f, u = l + down * b + up * 0.012f;
            face(tiles, q, q + w, p + w, p, {0, v + 1.0f / 16}, {w.x / 2.7f, v + 1.0f / 16}, {w.x / 2.7f, v}, {0, v});
            face(tiles, u, u + w, q + w, q, {0, v + 0.06f}, {w.x / 2.7f, v + 0.06f}, {w.x / 2.7f, v + 0.055f}, {0, v + 0.055f});
        }
        kit.add("roof red", tiles);
        for (const float s : {-1.0f, 1.0f}) kit.add("wood brown", beam(vec3(s * (kHalf + 0.03f), kTop + 0.01f, 0), vec3(s * (kHalf + 0.03f), kTop + 0.01f, 0) + down * (length + 0.03f), 0.022f, 0.13f));
        kit.add("zinc", bar({-kHalf - 0.03f, kTop + 0.03f, 0}, {kHalf + 0.03f, kTop + 0.105f, 0.010f}, 0, false));       // where it meets the wall
        kit.add("zinc", beam({-kHalf - 0.03f, kTop + 0.036f, 0.045f}, {kHalf + 0.03f, kTop + 0.036f, 0.045f}, 0.10f, 0.006f), mat4(1));
    });
}

// A vine that is older than the windows. Its trunk winds up between the lower ones, as thick as an arm at its foot; from there it has been led to both sides and up again, year after year.
int vine()
{
    return once("vine", [](Kit& kit) {
        Rng rng(8960);
        MeshData leaves;
        const auto on = [](float along, float up, float out = 0.06f) { return vec3(along, up, out); };
        const std::vector<vec3> trunk = curve({on(0.22f, -0.5f, 0.13f), on(0.20f, 0.05f, 0.14f), on(0.05f, 0.55f, 0.11f), on(0.17f, 1.05f, 0.12f), on(-0.08f, 1.55f, 0.09f), on(0.04f, 2.05f, 0.08f), on(-0.10f, 2.45f, 0.08f), on(-0.28f, 2.85f, 0.07f)}, 5);
        MeshData wood = finish(tube(trunk, [&](float t) { return glm::mix(0.078f, 0.030f, std::pow(t, 0.55f)) * (1 + 0.16f * noise2({9 * t, 2.5f}, 0, 0, 869) + 0.10f * noise2({31 * t, 1.5f}, 0, 0, 869)); }, 9, false));
        std::vector<std::vector<vec3>> shoots = {{on(-0.28f, 2.85f), on(-0.9f, 3.06f), on(-1.9f, 3.00f), on(-2.9f, 3.16f), on(-3.75f, 3.05f)}, {on(-0.12f, 2.50f), on(0.35f, 2.95f), on(1.2f, 3.13f), on(2.3f, 3.02f), on(3.4f, 3.14f), on(3.8f, 3.05f)},
                                                 {on(-0.9f, 3.06f), on(-1.4f, 3.34f), on(-2.4f, 3.38f), on(-3.3f, 3.45f)}, {on(1.2f, 3.13f), on(1.8f, 3.42f), on(2.8f, 3.36f)}, {on(-0.28f, 2.85f), on(-0.12f, 3.5f), on(-0.25f, 4.2f), on(-0.02f, 4.9f), on(-0.18f, 5.45f)},
                                                 {on(0.35f, 2.95f), on(0.42f, 3.6f), on(0.25f, 4.1f), on(0.40f, 4.7f)}, {on(-3.3f, 3.08f), on(-3.42f, 3.7f), on(-3.30f, 4.5f), on(-3.45f, 5.2f)}, {on(3.4f, 3.14f), on(3.38f, 3.8f), on(3.52f, 4.6f)}};
        for (std::vector<vec3>& line : shoots) {
            line = curve(line, 4);
            append(wood, finish(tube(line, [](float t) { return glm::mix(0.021f, 0.006f, t); }, 5, false)));
            for (size_t k = 0; k + 1 < line.size(); ++k) {
                const bool level = std::abs(line[k + 1].x - line[k].x) > std::abs(line[k + 1].y - line[k].y);
                for (int n = static_cast<int>(glm::distance(line[k], line[k + 1]) * 62); n-- > 0;) {
                    const float spread = level ? 0.27f : 0.20f;
                    const vec3 p = glm::mix(line[k], line[k + 1], rng.unit()) + vec3(rng.in(-1, 1) * spread, rng.in(-1.1f, 0.6f) * spread, rng.in(0.02f, 0.17f));
                    MeshData leaf;
                    const float size = rng.in(0.07f, 0.125f);
                    broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.95f * size, 0.1f, 0.35f, 0.38f, 2);
                    const float light = saturate(0.25f + 2.6f * p.z + rng.in(-0.1f, 0.15f));
                    for (Vertex& v : leaf.vertices) v.uv = swatch(kLeafGreen, light);
                    append(leaves, moved(leaf, glm::translate(mat4(1), p) * glm::rotate(mat4(1), 0.75f + 0.6f * rng.unit(), vec3(1, 0, 0))));
                }
            }
        }
        kit.add("bark", wood), kit.add("crops", leaves);
    });
}

// ---- Along the roof ----------------------------------------------------------------------------------------------

namespace { constexpr float kGutter = 0.066f; }             // its radius

// Its origin is where the lower side of the roof leaves the wall; it goes out along +Z.
int eaves_piece(float steep)
{
    return once(std::format("eaves piece {:.2f}", steep), [&](Kit& kit) {
        const vec3 down = glm::normalize(vec3(0, -steep, 1));
        const float length = 0.50f * std::sqrt(1 + steep * steep);
        for (const float x : {-kEaves / 3, 0.0f, kEaves / 3}) {
            const vec3 at_x(x, 0, 0);
            kit.add("wood brown", beam(at_x + vec3(0, -0.085f, 0) - down * 0.1f, at_x + vec3(0, -0.085f, 0) + down * (length - 0.05f), 0.09f, 0.14f, 0.005f));
            const vec3 rim(x, -0.50f * steep - 0.01f, 0.50f + kGutter + 0.035f);
            std::vector<vec3> hook = {at_x + vec3(0, 0.02f, 0) + down * (length - 0.22f), at_x + vec3(0, 0.02f, 0) + down * (length - 0.03f)};
            for (int i = 0; i <= 6; ++i) {
                const float a = kPi * (1 + static_cast<float>(i) / 6);
                hook.push_back(rim + (kGutter + 0.006f) * vec3(0, std::sin(a), std::cos(a)));
            }
            kit.add("zinc", pipe(hook, 0.006f, 4));
        }
    });
}

int gutter()
{
    return once("gutter", [](Kit& kit) {
        MeshData m;
        constexpr int kAround = 9;
        for (int i = 0; i < kAround; ++i) {
            const auto point = [&](int k, float r) { const float a = kPi * (1 + static_cast<float>(k) / kAround); return vec3(0, r * std::sin(a), r * std::cos(a)); };
            const vec3 w(1, 0, 0), a = point(i, kGutter), b = point(i + 1, kGutter), c = point(i, kGutter - 0.004f), d = point(i + 1, kGutter - 0.004f);
            face(m, b, b + w, a + w, a, {}, {}, {}, {});
            face(m, c, c + w, d + w, d, {}, {}, {}, {});
        }
        set_normals(m, 60);
        kit.add("zinc", m);
        kit.add("zinc", pipe({{0, 0.004f, kGutter}, {1, 0.004f, kGutter}}, 0.0095f, 6));
    });
}

int gutter_end()
{
    return once("gutter end", [](Kit& kit) {
        MeshData m;
        for (int i = 0; i < 8; ++i) {
            const auto point = [&](int k) { const float a = kPi * (1 + static_cast<float>(k) / 8); return kGutter * vec3(0, std::sin(a), std::cos(a)); };
            for (const bool back : {false, true}) {
                const vec3 a = point(i), b = point(i + 1);
                triangle(m, {}, back ? b : a, back ? a : b, {}, {}, {});
            }
        }
        flat_normals(m);
        kit.add("zinc", m);
    });
}

// Below the gutter, whose middle is the origin; the wall is at z = -0.60.
int downpipe_top()
{
    return once("downpipe top", [](Kit& kit) {
        kit.add("zinc", finish(::turned({{0.045f, -0.16f, true}, {0.045f, -0.10f}, {0.062f, -0.045f, true}}, 10, 2, 1, 1)));
        kit.add("zinc", pipe(curve({{0, -0.12f, 0}, {0, -0.20f, -0.01f}, {0, -0.30f, -0.10f}, {0, -0.52f, -0.42f}, {0, -0.62f, -0.51f}, {0, -0.75f, -0.52f}}, 3), 0.043f, 10));
        kit.add("zinc", pipe({{0, -0.73f, -0.52f}, {0, -0.79f, -0.52f}}, 0.049f, 10));
        kit.add("iron", bar({-0.055f, -0.90f, -0.60f}, {0.055f, -0.875f, -0.47f}, 0, false));
    });
}
int downpipe() { return once("downpipe", [](Kit& kit) { kit.add("zinc", pipe({{0, 0, 0}, {0, 0.5f, 0}, {0, 1, 0}}, 0.043f, 10)); }); }
int downpipe_foot()         // its origin on the ground
{
    return once("downpipe foot", [](Kit& kit) {
        kit.add("iron", pipe({{0, -0.3f, 0}, {0, 0.98f, 0}}, 0.050f, 10));
        kit.add("iron", pipe({{0, 0.95f, 0}, {0, 1.02f, 0}}, 0.058f, 10));
        kit.add("iron", bar({-0.065f, 0.82f, -0.08f}, {0.065f, 0.85f, 0.055f}, 0, false));
    });
}

// Six of them, each laid by hand: 2.07 m along X.
int ridge_piece(const char* roof)
{
    return once(std::format("ridge piece {}", roof), [&](Kit& kit) {
        Rng rng(8604);
        MeshData m;
        constexpr int kAround = 7;
        constexpr float kLong = 0.39f;
        for (int i = 0; i < kAround; ++i) {
            const auto point = [&](int k, float x, float r) { const float a = kPi * (0.06f + 0.88f * static_cast<float>(k) / kAround); return vec3(x, r * std::sin(a) - 0.045f, r * std::cos(a)); };
            const vec2 u(0.05f + 0.1f * static_cast<float>(i) / kAround, 0.2f);
            const vec3 a = point(i, 0, 0.108f), b = point(i + 1, 0, 0.108f), c = point(i + 1, kLong, 0.128f), d = point(i, kLong, 0.128f);
            face(m, a, d, c, b, u, u + vec2(0, 0.03f), u + vec2(0.01f, 0.03f), u + vec2(0.01f, 0));
            const vec3 e = point(i, kLong, 0.108f), f = point(i + 1, kLong, 0.108f);
            face(m, e, f, c, d, u, u, u, u);
        }
        for (int i = 0; i < 6; ++i) {
            MeshData one = moved(m, at(kRidge / 6 * static_cast<float>(i), rng.in(-0.004f, 0.004f), 0) * glm::rotate(mat4(1), rng.in(-0.02f, 0.02f), vec3(0, 1, 0)) * glm::rotate(mat4(1), -0.03f + rng.in(-0.01f, 0.01f), vec3(0, 0, 1)));
            const vec2 other(rng.unit(), rng.unit());           // out of another part of the picture, so of another colour
            for (Vertex& v : one.vertices) v.uv += other;
            kit.add(roof, one);
        }
    });
}

// Bricks, a collar of zinc where it leaves the roof, a slab on four feet above.
int chimney()
{
    return once("chimney", [](Kit& kit) {
        Rng rng(8605);
        constexpr float kX = 0.31f, kZ = 0.25f, kRow = 0.078f, kLow = -1.0f;
        constexpr int kRows = 24;
        MeshData bricks;
        for (int r = 0; r < kRows; ++r) {
            const float y = kLow + kRow * static_cast<float>(r), out = r >= kRows - 3 ? 0.025f * static_cast<float>(r - kRows + 4) : 0.0f, x = kX + out, z = kZ + out;
            const auto row = [&](float from, float to, bool front) {
                for (float a = from + (r % 2 ? -0.125f : 0.0f); a < to - 0.01f; a += 0.25f) {
                    const float b = std::min(a + 0.24f, to), c = std::max(a, from), e = rng.in(-0.003f, 0.003f);
                    if (b - c < 0.02f) continue;
                    for (const float s : {-1.0f, 1.0f}) append(bricks, front ? bar({c, y, s > 0 ? z - 0.06f : -z + e}, {b, y + 0.067f, s > 0 ? z + e : -z + 0.06f}, 0, false) : bar({s > 0 ? x - 0.06f : -x + e, y, c}, {s > 0 ? x + e : -x + 0.06f, y + 0.067f, b}, 0, false));
                }
            };
            row(-x, x, true), row(-z + 0.06f, z - 0.06f, false);
        }
        kit.add("clay", bricks);
        const float top = kLow + kRow * kRows;
        kit.add("mortar", bar({-kX + 0.007f, kLow, -kZ + 0.007f}, {kX - 0.007f, top - 0.24f, kZ - 0.007f}, 0, false));
        kit.add("mortar", bar({-kX - 0.02f, top - 0.24f, -kZ - 0.02f}, {kX + 0.02f, top + 0.012f, kZ + 0.02f}, 0, false));
        for (const float s : {-1.0f, 1.0f}) for (const float t : {-1.0f, 1.0f}) kit.add("clay", bar({s * 0.24f - 0.05f, top, t * 0.18f - 0.05f}, {s * 0.24f + 0.05f, top + 0.16f, t * 0.18f + 0.05f}, 0, false));
        kit.add("sandstone", bar({-kX - 0.06f, top + 0.16f, -kZ - 0.06f}, {kX + 0.06f, top + 0.225f, kZ + 0.06f}, 0.008f, false));
        MeshData black = bar({-kX + 0.10f, top + 0.004f, -kZ + 0.08f}, {kX - 0.10f, top + 0.016f, kZ - 0.08f}, 0, false);
        kit.add("iron", black);
    });
}

// Its origin on the roof, X along the eaves, Y away from the roof, Z down it.
int snow_guard(float steep)
{
    return once(std::format("snow guard {:.2f}", steep), [&](Kit& kit) {
        MeshData m;
        for (const float y : {0.03f, 0.11f, 0.19f}) append(m, pipe({{0, y, 0}, {2, y, 0}}, 0.006f, 4));
        for (float x = 0.05f; x < 2; x += 0.10f) append(m, bar({x - 0.003f, 0.02f, -0.002f}, {x + 0.003f, 0.20f, 0.004f}, 0, false));
        for (const float x : {0.4f, 1.6f}) append(m, beam({x, 0.0f, -0.30f}, {x, 0.19f, 0.0f}, 0.025f, 0.006f)), append(m, beam({x, 0.01f, -0.35f}, {x, 0.01f, 0.02f}, 0.03f, 0.006f));
        kit.add("iron", m);
    });
}

int dish()
{
    return once("dish", [](Kit& kit) {
        MeshData m;
        for (const float side : {1.0f, -1.0f}) {
            MeshData half = sheet(20, 4, [&](float u, float v) { const float a = side * 2 * kPi * u, r = 0.40f * v; return vec3(r * std::cos(a), 1.08f * r * std::sin(a), 0.55f * r * r - 0.004f * side); }, [](float u, float v) { return vec2(u, v); });
            append(m, finish(half));
        }
        const mat4 looks = at(0, 0.02f, 0.18f) * glm::rotate(mat4(1), glm::radians(-32.0f), vec3(1, 0, 0));
        kit.add("enamel", m, looks);
        kit.add("iron", moved(pipe({{0, -0.42f, 0.06f}, {0, -0.20f, 0.34f}, {0, 0.0f, 0.46f}}, 0.009f, 5), looks)), kit.add("enamel", moved(bar({-0.03f, -0.03f, 0.40f}, {0.03f, 0.04f, 0.52f}, 0.01f, false), looks));
        kit.add("iron", pipe({{0, -0.45f, -0.05f}, {0, 0.05f, -0.05f}}, 0.022f, 6)), kit.add("iron", pipe({{0, -0.35f, -0.20f}, {0, -0.35f, -0.05f}}, 0.018f, 6)), kit.add("iron", pipe({{0, 0, -0.05f}, {0, 0.02f, 0.17f}}, 0.016f, 6));
    });
}

// ---- Fences ------------------------------------------------------------------------------------------------------

namespace {

// A lath with a point, its foot at the origin.
MeshData picket(Rng& rng, float high)
{
    const float w = rng.in(0.022f, 0.027f), d = 0.010f, shoulder = high - rng.in(0.045f, 0.060f);
    const vec2 off(rng.unit(), rng.unit());
    const vec2 outline[] = {{-w, 0}, {w, 0}, {w, shoulder}, {0, high}, {-w, shoulder}};
    MeshData m;
    const auto uv = [&](vec2 p) { return off + vec2(p.x, -p.y) / kWood; };
    for (const float s : {1.0f, -1.0f}) {
        const auto first = static_cast<uint32_t>(m.vertices.size());
        for (const vec2 p : outline) m.vertices.push_back({{p, s * d}, {0, 0, s}, uv(p) + (s < 0 ? 0.3f : 0.0f)});
        for (uint32_t k = 1; k < 4; ++k) m.indices.insert(m.indices.end(), {first, first + (s > 0 ? k : k + 1), first + (s > 0 ? k + 1 : k)});
    }
    for (int i = 1; i < 5; ++i) {
        const vec2 a = outline[i], b = outline[(i + 1) % 5];
        face(m, {a, d}, {a, -d}, {b, -d}, {b, d}, uv(a), uv(a) + vec2(0.016f, 0), uv(b) + vec2(0.016f, 0), uv(b));
    }
    return moved(m, glm::rotate(mat4(1), rng.in(-0.012f, 0.012f), vec3(0, 0, 1)));
}

void pickets(Kit& kit, Rng& rng, float from, float to, float high)
{
    for (float x = from + 0.055f; x < to - 0.03f; x += 0.100f) {
        if (rng.unit() < 0.02f) continue;                           // one has gone
        kit.add(rng.unit() < 0.06f ? "wood new" : "wood grey", picket(rng, high * rng.in(0.985f, 1.015f)), at(x + rng.in(-0.005f, 0.005f), 0.06f + rng.in(-0.008f, 0.008f), 0.032f));
    }
}

}   // namespace

int picket_panel(int which)
{
    return once(std::format("picket panel {}", which % 4), [&](Kit& kit) {
        Rng rng(8610 + static_cast<uint64_t>(which % 4));
        for (const float y : {0.28f, 0.86f}) kit.add("wood grey", beam({-0.02f, y + rng.in(-0.01f, 0.01f), 0}, {kPanel + 0.02f, y + rng.in(-0.01f, 0.01f), 0}, 0.040f, 0.065f));
        pickets(kit, rng, 0.05f, kPanel - 0.05f, 1.02f);
    });
}

int picket_post(int which)
{
    return once(std::format("picket post {}", which % 3), [&](Kit& kit) {
        Rng rng(8620 + static_cast<uint64_t>(which % 3));
        MeshData m = rounded_box({0.115f, 1.72f, 0.115f}, 0.009f, {kWood, Grain::AlongV, {rng.unit(), rng.unit()}}, {1, 6, 1});
        displace(m, [&](vec3 p) { return vec3(0.007f * noise3(p * 3.0f, 870 + static_cast<uint32_t>(which)), p.y > 0.8f ? -0.35f * std::abs(p.x) - 0.1f * p.z : 0, 0.007f * noise3(p * 3.0f, 880 + static_cast<uint32_t>(which))); });
        kit.add("wood grey", moved(finish(m, 45), at(0, 0.29f, -0.06f)));
    });
}

int picket_gate()
{
    return once("picket gate", [](Kit& kit) {
        Rng rng(8630);
        constexpr float kWide = 1.05f;
        for (const float y : {0.26f, 0.84f}) kit.add("wood grey", beam({0, y, 0}, {kWide, y, 0}, 0.040f, 0.070f, 0.004f));
        kit.add("wood grey", beam({0.05f, 0.29f, 0.001f}, {kWide - 0.05f, 0.81f, 0.001f}, 0.036f, 0.065f));
        pickets(kit, rng, 0, kWide, 1.02f);
        for (const float y : {0.26f, 0.84f}) kit.add("iron", bar({-0.03f, y - 0.018f, -0.026f}, {0.30f, y + 0.018f, -0.021f}, 0, false));
        kit.add("iron", pipe({{kWide - 0.10f, 0.92f, 0.02f}, {kWide - 0.10f, 0.92f, 0.06f}, {kWide - 0.02f, 0.93f, 0.06f}, {kWide + 0.05f, 0.92f, 0.03f}}, 0.007f, 5));
    });
}

// ---- What stands around ---------------------------------------------------------------------------------------------

int bench()                 // 1.7 m along X, its back at z = 0
{
    return once("bench", [](Kit& kit) {
        for (const float x : {-0.62f, 0.62f}) {
            kit.add("wood brown", bar({x - 0.05f, -0.03f, 0.40f}, {x + 0.05f, 0.42f, 0.48f}, 0.006f));
            kit.add("wood brown", beam({x, -0.03f, 0.13f}, {x, 0.86f, 0.03f}, 0.09f, 0.06f, 0.006f));
            kit.add("wood brown", bar({x - 0.04f, 0.35f, 0.08f}, {x + 0.04f, 0.42f, 0.46f}, 0.005f));
        }
        for (int i = 0; i < 3; ++i) { const float z = 0.13f + 0.135f * static_cast<float>(i); kit.add("wood brown", bar({-0.85f, 0.42f, z}, {0.85f, 0.452f, z + 0.123f}, 0.006f)); }
        for (const float y : {0.60f, 0.76f}) kit.add("wood brown", moved(bar({-0.85f, -0.05f, -0.013f}, {0.85f, 0.05f, 0.013f}, 0.005f), at(0, y, 0.105f - 0.11f * (y - 0.4f)) * glm::rotate(mat4(1), -0.11f, vec3(1, 0, 0))));
    });
}

// Ends of split logs fit into each other like the cells of a honeycomb that nobody has measured: the places nearest to each of many points. Every log is as long as one's arm.
int firewood(int which)
{
    return once(std::format("firewood {}", which), [&](Kit& kit) {
        Rng rng(8640 + static_cast<uint64_t>(which));
        constexpr float kWide = 2.4f, kHigh = 1.5f, kCell = 0.112f;
        constexpr int kX = static_cast<int>(kWide / kCell), kY = static_cast<int>(kHigh / kCell);
        std::vector<vec2> points;
        for (int j = 0; j < kY; ++j) for (int i = 0; i < kX; ++i) points.push_back((vec2(i, j) + vec2(rng.in(0.08f, 0.92f), rng.in(0.08f, 0.92f))) * kCell);
        MeshData ends, sides;
        for (int j = 0; j < kY; ++j) {
            for (int i = 0; i < kX; ++i) {
                if (j == kY - 1 && rng.unit() < 0.4f) continue;
                const vec2 c = points[static_cast<size_t>(j * kX + i)];
                std::vector<vec2> cell = {{0, 0}, {kWide, 0}, {kWide, kHigh}, {0, kHigh}};
                for (int v = std::max(j - 2, 0); v <= std::min(j + 2, kY - 1); ++v) {
                    for (int u = std::max(i - 2, 0); u <= std::min(i + 2, kX - 1); ++u) {
                        if (u == i && v == j) continue;
                        const vec2 other = points[static_cast<size_t>(v * kX + u)], n = glm::normalize(other - c);
                        const float limit = glm::dot(n, (c + other) * 0.5f) - 0.0035f;
                        std::vector<vec2> kept;
                        for (size_t k = 0; k < cell.size(); ++k) {
                            const vec2 a = cell[k], b = cell[(k + 1) % cell.size()];
                            const float da = glm::dot(n, a) - limit, db = glm::dot(n, b) - limit;
                            if (da <= 0) kept.push_back(a);
                            if (da * db < 0) kept.push_back(glm::mix(a, b, da / (da - db)));
                        }
                        cell = std::move(kept);
                    }
                }
                if (cell.size() < 3) continue;
                const float front = 0.33f + rng.in(-0.025f, 0.02f);
                const vec2 tile(static_cast<float>(rng.next() % 3), static_cast<float>(rng.next() % 3));
                const float turned_by = rng.in(0, 2 * kPi), off = rng.unit();
                const auto first = static_cast<uint32_t>(ends.vertices.size());
                for (const vec2 p : cell) {
                    const vec2 q = (p - c) / (2.6f * kCell), t(q.x * std::cos(turned_by) - q.y * std::sin(turned_by), q.x * std::sin(turned_by) + q.y * std::cos(turned_by));
                    ends.vertices.push_back({{p.x - kWide / 2, p.y, front}, {0, 0, 1}, (tile + 0.5f + glm::clamp(t, vec2(-0.47f), vec2(0.47f))) / 3.0f});
                }
                for (uint32_t k = 1; k + 1 < cell.size(); ++k) ends.indices.insert(ends.indices.end(), {first, first + k, first + k + 1});
                for (size_t k = 0; k < cell.size(); ++k) {
                    const vec2 a = cell[k], b = cell[(k + 1) % cell.size()];
                    if (glm::distance(a, b) < 0.004f) continue;
                    const vec3 pa(a.x - kWide / 2, a.y, front), pb(b.x - kWide / 2, b.y, front), in(0, 0, -front);
                    const float u = off + 0.13f * static_cast<float>(k), w = glm::distance(a, b);
                    face(sides, pa, pa + in, pb + in, pb, {u, 0}, {u, front}, {u + w, front}, {u + w, 0});
                }
            }
        }
        kit.add("log ends", ends), kit.add(which % 2 ? "birch bark" : "bark", sides);
    });
}

int barrel()
{
    return once("barrel", [](Kit& kit) {
        kit.add("plastic blue", finish(::turned({{0, 0, true}, {0.255f, 0, true}, {0.285f, 0.06f}, {0.288f, 0.28f, true}, {0.300f, 0.30f}, {0.288f, 0.32f, true}, {0.290f, 0.56f, true}, {0.302f, 0.58f}, {0.290f, 0.60f, true}, {0.287f, 0.82f}, {0.270f, 0.88f, true}, {0.262f, 0.88f, true}, {0.262f, 0.75f, true}}, 24, 2, 1, 1), 40));
        kit.add("water", finish(::turned({{0.264f, 0.80f, true}, {0, 0.80f, true}}, 24, 1, 1, 1)));
    });
}

int washing_post()
{
    return once("washing post", [](Kit& kit) {
        kit.add("iron", pipe({{0, -0.3f, 0}, {0, 1.92f, 0}}, 0.024f, 8));
        kit.add("iron", pipe({{0, 1.90f, -0.62f}, {0, 1.90f, 0.62f}}, 0.017f, 8));
        for (const float z : {-0.58f, -0.2f, 0.2f, 0.58f}) kit.add("iron", pipe({{0, 1.91f, z}, {0, 1.955f, z}}, 0.006f, 4));
    });
}

float washing_wide(int which) { return which == 0 ? 1.55f : which == 5 ? 1.45f : which == 3 || which == 8 ? 0.80f : 0.54f; }
int washing(int which)
{
    return once(std::format("washing {}", which), [&](Kit& kit) {
        const auto seed = static_cast<uint64_t>(900 + 7 * which);
        const auto shirt = [&](const char* material, float size) {
            // Hung by its hem: the sleeves hang down beside it.
            MeshData body = cloth(0.52f * size, 0.72f * size, 0.05f, seed);
            kit.add(material, body);
            for (const float s : {-1.0f, 1.0f}) kit.add(material, moved(cloth(0.17f * size, 0.50f * size, 0.08f, seed + 3), at(s * 0.30f * size, -0.44f * size, 0.06f) * glm::rotate(mat4(1), s * 0.30f, vec3(0, 0, 1))));
        };
        switch (which) {
            case 0: kit.add("cloth white", cloth(1.55f, 1.35f, 0.04f, seed)); break;           // a sheet
            case 1: kit.add("cloth blue", cloth(0.55f, 1.05f, 0.05f, seed)); break;            // a towel
            case 2: shirt("cloth white", 1); break;
            case 3: kit.add("cloth red", cloth(0.80f, 0.80f, 0.05f, seed)); break;             // a pillow case
            case 4: shirt("cloth blue", 1.05f); break;
            case 5: kit.add("cloth cream", cloth(1.45f, 1.20f, 0.04f, seed)); break;
            case 6: kit.add("cloth cream", cloth(0.55f, 0.95f, 0.05f, seed)); break;
            case 7: shirt("cloth cream", 0.85f); break;
            case 8: kit.add("cloth white", cloth(0.80f, 0.80f, 0.05f, seed)); break;
            default: kit.add("cloth white", cloth(0.55f, 1.05f, 0.05f, seed)); break;
        }
        const float w = washing_wide(which);
        for (const float x : {-0.47f, 0.0f, 0.47f}) if (w > 1 || x != 0) kit.add("wood new", bar({x * w - 0.006f, -0.045f, -0.012f}, {x * w + 0.006f, 0.030f, 0.012f}));
        // Its axis points down, along itself: so the wind takes its lower end along (base/sway.h). Whoever places it turns it over again.
        for (Part& p : kit.parts) p.mesh = moved(p.mesh, glm::rotate(mat4(1), kPi, vec3(1, 0, 0)));
    });
}

// With one axle, boards around it, and its bar on the ground on a wooden block. X is its way.
int trailer()
{
    return once("trailer", [](Kit& kit) {
        constexpr float kHalf = 1.35f, kSide = 0.80f, kFloor = 0.62f;
        for (int i = 0; i < 8; ++i) { const float z = -kSide + 0.2f * static_cast<float>(i); kit.add("wood grey", bar({-kHalf, kFloor, z}, {kHalf, kFloor + 0.03f, z + 0.194f})); }
        for (const float s : {-1.0f, 1.0f}) {
            for (int i = 0; i < 2; ++i) kit.add("wood green", bar({-kHalf, kFloor + 0.035f + 0.17f * static_cast<float>(i), s * kSide - 0.012f}, {kHalf, kFloor + 0.198f + 0.17f * static_cast<float>(i), s * kSide + 0.012f}, 0.004f));
            for (int i = 0; i < 2; ++i) kit.add("wood green", bar({s * kHalf - 0.012f, kFloor + 0.035f + 0.17f * static_cast<float>(i), -kSide}, {s * kHalf + 0.012f, kFloor + 0.198f + 0.17f * static_cast<float>(i), kSide}, 0.004f));
            for (const float x : {-kHalf + 0.05f, -0.4f, 0.4f, kHalf - 0.05f}) kit.add("iron", bar({x - 0.02f, kFloor - 0.05f, s * (kSide + 0.012f) - 0.006f}, {x + 0.02f, kFloor + 0.38f, s * (kSide + 0.012f) + 0.006f}, 0, false));
            kit.add("iron", bar({-kHalf, kFloor - 0.085f, s * 0.45f - 0.03f}, {kHalf, kFloor, s * 0.45f + 0.03f}, 0, false));
            const mat4 wheel = at(-0.10f, 0.335f, s * 0.92f) * glm::rotate(mat4(1), s * kPi / 2, vec3(1, 0, 0));
            kit.add("rubber", finish(::turned({{0.20f, -0.085f, true}, {0.29f, -0.098f}, {0.330f, -0.075f, true}, {0.337f, 0}, {0.330f, 0.075f, true}, {0.29f, 0.098f}, {0.20f, 0.085f, true}}, 28, 2, 1, 1), 40), wheel);
            kit.add("iron", finish(::turned({{0.205f, -0.085f, true}, {0.205f, 0.075f, true}, {0.185f, 0.080f, true}, {0.165f, 0.02f, true}, {0.10f, 0.035f, true}, {0.055f, 0.035f, true}, {0.05f, 0.075f, true}, {0, 0.08f}}, 20, 1, 1, 1), 30), wheel);
        }
        kit.add("iron", pipe({{-0.10f, 0.335f, -0.85f}, {-0.10f, 0.335f, 0.85f}}, 0.035f, 8));
        for (const float s : {-1.0f, 1.0f}) kit.add("iron", beam({kHalf - 0.1f, kFloor - 0.05f, s * 0.45f}, {kHalf + 1.15f, 0.30f, 0}, 0.05f, 0.06f));
        kit.add("iron", pipe({{kHalf + 1.10f, 0.30f, 0}, {kHalf + 1.33f, 0.29f, 0}}, 0.028f, 8));
        kit.add("wood grey", bar({kHalf + 0.95f, -0.02f, -0.13f}, {kHalf + 1.15f, 0.26f, 0.13f}, 0.01f));
    });
}

int cans()
{
    return once("cans", [](Kit& kit) {
        kit.add("zinc", finish(::turned({{0, 0, true}, {0.115f, 0, true}, {0.115f, 0.24f, true}, {0.095f, 0.285f}, {0.060f, 0.30f, true}, {0.055f, 0.295f, true}, {0, 0.27f}}, 18, 2, 1, 1), 35));
        kit.add("zinc", finish(tube({{0.10f, 0.05f, 0}, {0.22f, 0.16f, 0}, {0.36f, 0.33f, 0}}, [](float t) { return glm::mix(0.021f, 0.013f, t); }, 8, false)));
        kit.add("zinc", finish(::turned({{0.012f, 0, true}, {0.048f, 0.05f, true}, {0, 0.062f}}, 12, 1, 1, 1)), at(0.355f, 0.325f, 0) * glm::rotate(mat4(1), -0.85f, vec3(0, 0, 1)));
        kit.add("zinc", pipe(curve({{0.06f, 0.29f, 0}, {0.03f, 0.40f, 0}, {-0.09f, 0.41f, 0}, {-0.17f, 0.30f, 0}, {-0.115f, 0.13f, 0}}, 4), 0.009f, 6));
        kit.add("zinc", finish(::turned({{0, 0.012f, true}, {0.095f, 0.0f, true}, {0.135f, 0.26f, true}, {0.140f, 0.262f, true}, {0.130f, 0.255f, true}, {0.092f, 0.015f, true}, {0, 0.02f}}, 20, 1, 1, 1), 35), at(-0.38f, 0, 0.14f));
        kit.add("iron", pipe(curve({{-0.515f, 0.25f, 0.14f}, {-0.50f, 0.27f, 0.25f}, {-0.38f, 0.27f, 0.30f}, {-0.26f, 0.27f, 0.25f}, {-0.245f, 0.25f, 0.14f}}, 4), 0.004f, 4));
    });
}

int compost()
{
    return once("compost", [](Kit& kit) {
        Rng rng(8645);
        constexpr float kHalf = 0.60f;
        for (const float x : {-kHalf, kHalf}) for (const float z : {-kHalf, kHalf}) kit.add("wood grey", bar({x - 0.035f, -0.3f, z - 0.035f}, {x + 0.035f, 0.95f, z + 0.035f}));
        for (int i = 0; i < 6; ++i) {
            const float y = 0.05f + 0.15f * static_cast<float>(i);
            for (const float s : {-1.0f, 1.0f}) {
                kit.add("wood grey", bar({-kHalf - 0.06f, y + rng.in(-0.01f, 0.01f), s * (kHalf + 0.045f) - 0.011f}, {kHalf + 0.06f, y + 0.095f, s * (kHalf + 0.045f) + 0.011f}));
                kit.add("wood grey", bar({s * (kHalf + 0.045f) - 0.011f, y + rng.in(-0.01f, 0.01f), -kHalf - 0.03f}, {s * (kHalf + 0.045f) + 0.011f, y + 0.095f, kHalf + 0.03f}));
            }
        }
        kit.add("pot soil", finish(sheet(14, 14, [](float u, float v) { const vec2 p = 1.18f * vec2(u - 0.5f, 0.5f - v); return vec3(p.x, 0.62f + 0.16f * std::exp(-5 * glm::dot(p, p)) + 0.05f * noise2(p * 5.0f, 0, 0, 868) + 0.03f * noise2(p * 13.0f, 0, 0, 869), p.y); }, [](float u, float v) { return vec2(u, v); }), 80));
        kit.add("meadow", strewn(8646, 160, 120, 0.55f), at(0, 0.74f, 0));
    });
}

int wire_pole(bool lamp)
{
    return once(lamp ? "wire pole with a lamp" : "wire pole", [&](Kit& kit) {
        kit.add("wood grey", finish(tube({{0, -1, 0}, {0.01f, 3, 0}, {0, 6, 0.01f}, {0, 8.3f, 0}}, [](float t) { return glm::mix(0.125f, 0.082f, t); }, 12, false, 1.2f)));
        kit.add("zinc", finish(::turned({{0.088f, 0, true}, {0, 0.05f}}, 12, 1, 1, 1)), at(0, 8.29f, 0));
        for (const vec3 w : kWires) {
            const float s = w.z > 0 ? 1.0f : -1.0f;
            kit.add("iron", pipe({{0, w.y - 0.13f, s * 0.06f}, {0, w.y - 0.13f, s * 0.17f}, {0, w.y - 0.10f, w.z}, {0, w.y + 0.02f, w.z}}, 0.010f, 5));
            kit.add("enamel", finish(::turned({{0, -0.055f, true}, {0.040f, -0.055f, true}, {0.043f, -0.02f}, {0.028f, 0.0f}, {0.034f, 0.025f}, {0.018f, 0.045f, true}, {0, 0.05f}}, 12, 2, 1, 1)), at(0, w.y, w.z));
        }
        for (float y = 1.9f; y < 2.6f; y += 0.6f) kit.add("iron", bar({-0.115f, y, 0.02f}, {0.115f, y + 0.02f, 0.125f}, 0, false));
        if (!lamp) return;
        kit.add("iron", pipe(curve({{0, 5.3f, 0.09f}, {0, 5.75f, 0.45f}, {0, 5.95f, 0.95f}, {0, 5.95f, 1.30f}}, 4), 0.021f, 7)), kit.add("iron", pipe({{0, 5.75f, 0.09f}, {0, 5.82f, 0.55f}}, 0.012f, 5));
        kit.add("enamel green", finish(::turned({{0.23f, -0.10f, true}, {0.17f, 0.0f}, {0.06f, 0.05f, true}, {0.045f, 0.14f, true}, {0, 0.15f}}, 20, 2, 1, 1), 40), at(0, 5.90f, 1.32f));
        kit.add("enamel", finish(::turned({{0, -0.20f}, {0.08f, -0.18f}, {0.115f, -0.12f}, {0.10f, -0.07f, true}}, 16, 2, 1, 1)), at(0, 5.90f, 1.32f));
    });
}

MeshData wire(vec3 a, vec3 b, float sags)
{
    std::vector<vec3> path;
    for (int i = 0; i <= 14; ++i) { const float t = static_cast<float>(i) / 14; path.push_back(glm::mix(a, b, t) - vec3(0, 4 * sags * t * (1 - t), 0)); }
    return pipe(path, 0.0055f, 4);
}

namespace {

// Pelargoniums: round leaves on fleshy stems, and red balls above them.
void geranium(Kit& kit, Rng& rng, vec3 root, float size, int flower)
{
    MeshData leaves, stems, blooms;
    for (int i = 0; i < 26; ++i) {
        const float a = rng.in(0, 2 * kPi), r = size * rng.in(0.02f, 0.16f), high = size * rng.in(0.06f, 0.24f);
        const vec3 end = root + vec3(r * std::cos(a), high, r * std::sin(a));
        MeshData leaf;
        broad_leaf(leaf, rng, end, a, size * rng.in(0.055f, 0.085f), size * 0.075f, 0.15f, 0.35f, 0.5f, 2);
        for (Vertex& v : leaf.vertices) v.uv = swatch(kLeafGreen, 0.25f + 0.55f * high / (0.24f * size) + rng.in(-0.05f, 0.05f));
        append(leaves, leaf);
    }
    for (int i = 0; i < 5; ++i) {
        const float a = rng.in(0, 2 * kPi), r = size * rng.in(0.02f, 0.13f), high = size * rng.in(0.24f, 0.36f);
        const std::vector<vec3> path = stalk(stems, rng, root + vec3(0.4f * r * std::cos(a), 0.5f * high, 0.4f * r * std::sin(a)), 0.5f * high, 0.003f * size, Stalk, Look::Close);
        MeshData bloom;
        ball(bloom, rng, path.back(), 0.030f * size, 30, 0.020f * size, White);
        for (Vertex& v : bloom.vertices) v.uv = swatch(flower, rng.in(0.3f, 1.0f));
        append(blooms, bloom);
    }
    kit.add("crops", leaves), kit.add("meadow", stems), kit.add("crops", blooms);
}

}   // namespace

int flower_box()
{
    return once("flower box", [](Kit& kit) {
        Rng rng(8650);
        kit.add("wood brown", bar({-0.48f, 0.01f, 0.03f}, {0.48f, 0.17f, 0.20f}, 0.006f));
        kit.add("pot soil", bar({-0.46f, 0.15f, 0.045f}, {0.46f, 0.174f, 0.185f}, 0, false));
        for (int i = 0; i < 5; ++i) geranium(kit, rng, {-0.38f + 0.19f * static_cast<float>(i), 0.16f, 0.12f}, 1.0f, i % 3 == 1 ? kRose : kGeranium);
    });
}

int flower_pot(int which)
{
    return once(std::format("flower pot {}", which), [&](Kit& kit) {
        Rng rng(8655 + static_cast<uint64_t>(which));
        const float s = which % 2 ? 1.25f : 1.0f;
        kit.add("clay", finish(::turned({{0, 0, true}, {0.075f * s, 0, true}, {0.105f * s, 0.15f * s, true}, {0.122f * s, 0.152f * s, true}, {0.125f * s, 0.195f * s, true}, {0.110f * s, 0.195f * s, true}, {0.104f * s, 0.165f * s, true}}, 18, 1, 1, 0.6f), 35));
        kit.add("pot soil", finish(::turned({{0.106f * s, 0.172f * s, true}, {0, 0.180f * s}}, 12, 1, 1, 1)));
        geranium(kit, rng, {0, 0.17f * s, 0}, 1.1f * s, which % 3 ? kGeranium : kRose);
    });
}

int lamp_at_door()
{
    return once("lamp at the door", [](Kit& kit) {
        kit.add("iron", bar({-0.045f, -0.09f, 0}, {0.045f, 0.09f, 0.015f}, 0.004f, false));
        kit.add("iron", pipe(curve({{0, -0.03f, 0.01f}, {0, 0.02f, 0.12f}, {0, 0.13f, 0.17f}, {0, 0.15f, 0.21f}, {0, 0.10f, 0.22f}}, 3), 0.008f, 6));
        kit.add("iron", finish(::turned({{0.115f, -0.005f, true}, {0.075f, 0.055f}, {0.025f, 0.085f, true}, {0, 0.090f}}, 16, 2, 1, 1), 40), at(0, 0.02f, 0.22f));
        kit.add("enamel", finish(::turned({{0, -0.105f}, {0.045f, -0.085f}, {0.060f, -0.030f}, {0.045f, 0.020f, true}}, 14, 2, 1, 1)), at(0, 0.02f, 0.22f));
    });
}

int letter_box()
{
    return once("letter box", [](Kit& kit) {
        kit.add("enamel green", bar({-0.18f, 0, 0}, {0.18f, 0.30f, 0.11f}, 0.008f, false));
        kit.add("enamel green", moved(bar({-0.19f, -0.006f, 0}, {0.19f, 0.006f, 0.15f}, 0.004f, false), at(0, 0.315f, 0) * glm::rotate(mat4(1), 0.22f, vec3(1, 0, 0))));
        kit.add("iron", bar({-0.13f, 0.225f, 0.108f}, {0.13f, 0.250f, 0.112f}, 0, false));
        kit.add("zinc", bar({-0.17f, -0.10f, 0.01f}, {0.17f, -0.085f, 0.10f}, 0, false)), kit.add("zinc", bar({-0.17f, -0.10f, 0.095f}, {0.17f, -0.04f, 0.10f}, 0, false));       // for the newspaper
        kit.add("wall trim", bar({-0.15f, -0.085f, 0.03f}, {0.12f, -0.050f, 0.075f}, 0.012f, false));
    });
}

// ---- What grows in beds --------------------------------------------------------------------------------------------------

namespace {

// Leaves around a heart, the outer ones flat and the inner ones upright.
void rosette(MeshData& m, Rng& rng, int leaves, float size, float wide, int color, float heart)
{
    const float turned_by = rng.in(0, 7);
    for (int i = 0; i < leaves; ++i) {
        const float young = static_cast<float>(i) / static_cast<float>(leaves), a = turned_by + 2.4f * static_cast<float>(i);
        MeshData leaf;
        broad_leaf(leaf, rng, vec3(0.008f * std::cos(a), 0.01f + 0.03f * young, 0.008f * std::sin(a)), a, size * (1 - heart * young) * rng.in(0.88f, 1.12f), size * wide * (1 - 0.35f * young), 0.25f + 1.1f * young, 0.25f + 0.45f * young, 0.62f, 4);
        const float light = 0.30f + 0.50f * young + rng.in(-0.06f, 0.06f);
        for (Vertex& v : leaf.vertices) v.uv = swatch(color, saturate(light + 2.0f * glm::length(vec2(v.position.x, v.position.z))));
        append(m, leaf);
    }
}

// A bush of leaves on stems that lean outwards; returns where the stems end.
std::vector<vec3> bushy(Kit& kit, Rng& rng, int stems, float high, float reach, int each, vec2 leaf, int color)
{
    std::vector<vec3> ends;
    MeshData leaves, wood;
    for (int i = 0; i < stems; ++i) {
        const float a = rng.in(0, 2 * kPi), out = reach * std::sqrt(rng.unit());
        const std::vector<vec3> path = bow({0.25f * out * std::cos(a), 0, 0.25f * out * std::sin(a)}, a, high * rng.in(0.75f, 1.05f), 0.75f * out, 0.05f, 3);
        MeshData stem = ribbon(path, std::vector<vec3>(path.size(), vec3(std::sin(a), 0, -std::cos(a))), std::vector<float>(path.size(), 0.005f), 0, 0);
        for (Vertex& v : stem.vertices) v.uv = swatch(Stalk, 0.4f);
        append(wood, stem);
        for (int k = 0; k < each; ++k) {
            const float t = 0.15f + 0.85f * (static_cast<float>(k) + rng.unit()) / static_cast<float>(each), s = t * static_cast<float>(path.size() - 1);
            const auto piece = std::min(static_cast<size_t>(s), path.size() - 2);
            const vec3 node = glm::mix(path[piece], path[piece + 1], s - static_cast<float>(piece));
            MeshData one;
            const float size = leaf.x * rng.in(0.7f, 1.15f) * (1.15f - 0.45f * t);
            broad_leaf(one, rng, node, a + 2.4f * static_cast<float>(k) + rng.in(-0.4f, 0.4f), size, size * leaf.y, 0.45f, 0.75f, 0.42f, 2);
            const float light = saturate(0.15f + 0.65f * node.y / high + rng.in(-0.08f, 0.10f));
            for (Vertex& v : one.vertices) v.uv = swatch(color, light);
            append(leaves, one);
        }
        ends.push_back(path.back());
    }
    kit.add("crops", leaves), kit.add("meadow", wood);
    return ends;
}

}   // namespace

static void grown_plant(Kit& kit, Bed kind, uint64_t which);
constexpr uint64_t kPlants[] = {3, 3, 3, 3, 2, 3, 2, 2, 2, 2, 3};         // so many of each differ
static const char* name_of(Bed kind)
{
    static constexpr const char* names[] = {"lettuce", "cabbage", "onions", "carrots", "potatoes", "beans", "peony", "larkspur", "marigolds", "daisies", "nettles"};
    return names[static_cast<size_t>(kind)];
}

int plant_in_bed(Bed kind, uint64_t any_number)
{
    const uint64_t which = any_number % kPlants[static_cast<size_t>(kind)];
    return once(std::format("{} {}", name_of(kind), which), [&](Kit& kit) { grown_plant(kit, kind, which); });
}

// All that grows on two metres of a bed (bed_piece), in rows along X.
int planted_piece(Bed kind)
{
    return once(std::format("a bed of {}", name_of(kind)), [&](Kit& kit) {
        Rng rng(8720 + static_cast<uint64_t>(kind));
        struct Rows { int rows; float apart, size; };
        static constexpr Rows rows[] = {{4, 0.27f, 1}, {3, 0.43f, 1}, {5, 0.13f, 1}, {5, 0.11f, 1}, {2, 0.36f, 1}, {2, 0.55f, 1}, {2, 0.60f, 0.9f}, {2, 0.50f, 1}, {3, 0.35f, 1}, {3, 0.33f, 1}, {3, 0.30f, 1}};
        const Rows& r = rows[static_cast<size_t>(kind)];
        std::vector<Kit> plants(kPlants[static_cast<size_t>(kind)]);
        for (uint64_t i = 0; i < plants.size(); ++i) grown_plant(plants[i], kind, i);
        const int n = static_cast<int>(std::lround(2 / r.apart));
        for (int row = 0; row < r.rows; ++row) {
            for (int i = 0; i < n; ++i) {
                if (kind != Bed::Beans && rng.unit() < 0.05f) continue;
                const float z = kBedWide * 0.92f * ((static_cast<float>(row) + 0.5f) / static_cast<float>(r.rows) - 0.5f), x = 2 * (static_cast<float>(i) + 0.5f) / static_cast<float>(n) + rng.in(-0.04f, 0.04f) * 10 * std::min(r.apart, 0.1f);
                const float size = kind == Bed::Beans ? 1.0f : r.size * rng.in(0.75f, 1.12f), leans = kind == Bed::Beans ? (row ? -0.115f : 0.115f) + rng.in(-0.02f, 0.02f) : 0.0f;         // poles lean on each other
                const mat4 there = at(x, 0, z + rng.in(-0.025f, 0.025f)) * glm::rotate(mat4(1), leans, vec3(1, 0, 0)) * glm::rotate(mat4(1), kind == Bed::Beans ? rng.in(-0.5f, 0.5f) : rng.in(0, 6.28f), vec3(0, 1, 0)) * glm::scale(mat4(1), {size, size * rng.in(0.9f, 1.1f), size});
                for (const Part& p : plants[rng.next() % plants.size()].parts) kit.add(p.material.c_str(), p.mesh, there);
            }
        }
        if (kind == Bed::Beans) kit.add("wood grey", pipe({{-0.02f, 2.27f, 0}, {1, 2.285f, 0.01f}, {2.02f, 2.27f, 0}}, 0.014f, 6));
    });
}

int flower_piece(int which, bool tall)
{
    return once(std::format("{} flowers {}", tall ? "tall" : "low", which % 2), [&](Kit& kit) {
        Rng rng(8730 + static_cast<uint64_t>(which % 2) + (tall ? 2 : 0));
        const auto plant = [&](Bed kind, vec2 p) {
            Kit one;
            grown_plant(one, kind, rng.next() % kPlants[static_cast<size_t>(kind)]);
            const float size = rng.in(0.85f, 1.08f);
            for (const Part& part : one.parts) kit.add(part.material.c_str(), part.mesh, at(p.x, 0, p.y) * glm::rotate(mat4(1), rng.in(0, 6.28f), vec3(0, 1, 0)) * glm::scale(mat4(1), vec3(size)));
        };
        static constexpr Bed kinds[2][4] = {{Bed::Peony, Bed::Larkspur, Bed::Daisies, Bed::Peony}, {Bed::Daisies, Bed::Peony, Bed::Larkspur, Bed::Larkspur}};
        for (int i = 0; i < 4; ++i) {
            const float x = 0.25f + 0.5f * static_cast<float>(i) + rng.in(-0.07f, 0.07f);
            if (tall) plant(kinds[which % 2][i], {x, rng.in(-0.18f, -0.02f)});
            if (!tall || i % 2 == which % 2) plant(tall || (i + which) % 3 ? Bed::Marigolds : Bed::Daisies, {x + rng.in(0, 0.15f), tall ? 0.26f : rng.in(-0.1f, 0.15f)});
        }
    });
}

static void grown_plant(Kit& kit, Bed kind, uint64_t which)
{
        Rng rng(8700 + 20 * static_cast<uint64_t>(kind) + which);
        MeshData m;
        switch (kind) {
            case Bed::Lettuce: rosette(m, rng, 17, rng.in(0.11f, 0.15f), 0.85f, which == 2 ? kRedLeaf : kLettuce, 0.45f), kit.add("crops", m); break;
            case Bed::Cabbage: rosette(m, rng, 14, rng.in(0.21f, 0.27f), 0.80f, kCabbage, 0.55f), kit.add("crops", m); break;
            case Bed::Onions:
                for (int i = 0; i < 6; ++i) {
                    const float a = rng.in(0, 2 * kPi);
                    append(m, recolored(ribbon(bow({}, a, rng.in(0.22f, 0.40f), rng.in(0.02f, 0.10f), 0.03f, 3), std::vector<vec3>(4, vec3(std::cos(a + 1), 0, std::sin(a + 1))), {0.009f, 0.010f, 0.007f, 0.001f}, 0, 0), kCabbage, 0.3f, 0.9f));
                }
                kit.add("crops", m);
                break;
            case Bed::Carrots:
                for (int i = 0; i < 26; ++i) {
                    const float a = rng.in(0, 2 * kPi), high = rng.in(0.10f, 0.24f);
                    append(m, recolored(ribbon(bow({}, a, high, rng.in(0.02f, 0.13f), 0.05f, 3), std::vector<vec3>(4, vec3(-std::sin(a), 0, std::cos(a))), {0.0015f, 0.003f, 0.008f, 0.001f}, 0, 0), kLeafGreen, 0.35f, 1.0f));
                }
                kit.add("crops", m);
                break;
            case Bed::Potatoes: bushy(kit, rng, 9, 0.42f, 0.30f, 11, {0.105f, 0.62f}, kLeafGreen); break;
            case Bed::Beans: {
                // A pole and what has climbed up on it, always in the same sense.
                constexpr float kPole = 2.35f;
                const vec3 top(rng.in(-0.05f, 0.05f), kPole, rng.in(-0.05f, 0.05f));
                kit.add("wood grey", finish(tube({{0, -0.3f, 0}, top * 0.5f + vec3(0.012f, 0, 0), top}, [](float t) { return glm::mix(0.019f, 0.012f, t); }, 6, false)));
                const float climbed = rng.in(0.85f, 1.65f);
                for (int vine = 0; vine < 3; ++vine) {
                    const float phase = rng.in(0, 7), high = climbed * rng.in(0.7f, 1.0f);
                    std::vector<vec3> path;
                    for (float y = 0; y < high; y += 0.05f) path.push_back(top * (y / kPole) + 0.021f * vec3(std::cos(phase + 11 * y), 0, std::sin(phase + 11 * y)));
                    for (size_t i = 2; i < path.size(); ++i) {
                        for (int three = 0; three < 3; ++three) {
                            const float a = phase + 2.4f * static_cast<float>(i) + 1.1f * static_cast<float>(three - 1), size = rng.in(0.055f, 0.095f) * (1.1f - 0.5f * path[i].y / high);
                            const vec3 node = path[i] + rng.in(0.03f, 0.09f) * vec3(std::cos(phase + 2.4f * static_cast<float>(i)), 0.4f, std::sin(phase + 2.4f * static_cast<float>(i)));
                            MeshData leaf;
                            broad_leaf(leaf, rng, node, a, size, 0.78f * size, 0.10f, 0.75f, 0.35f, 2);
                            const float light = rng.in(0.35f, 0.95f);
                            for (Vertex& v : leaf.vertices) v.uv = swatch(kLeafGreen, light);
                            append(m, leaf);
                        }
                    }
                }
                kit.add("crops", m);
                break;
            }
            case Bed::Peony:
                for (const vec3 end : bushy(kit, rng, 15, 0.62f, 0.42f, 9, {0.125f, 0.42f}, kDarkLeaf)) {
                    if (rng.unit() < 0.45f) continue;
                    ball(m, rng, end + vec3(0, 0.02f, 0), 0.035f, 46, 0.034f, White);
                }
                for (Vertex& v : m.vertices) v.uv = swatch(kRose, saturate(0.5f + 6 * (v.position.y - 0.6f)));
                kit.add("crops", m);
                break;
            case Bed::Larkspur:
                bushy(kit, rng, 10, 0.55f, 0.26f, 6, {0.11f, 0.75f}, kLeafGreen);
                for (int i = 0; i < 6; ++i) {
                    const std::vector<vec3> path = stalk(m, rng, {rng.in(-0.13f, 0.13f), 0, rng.in(-0.13f, 0.13f)}, rng.in(1.15f, 1.5f), 0.006f, Stalk, Look::Close);
                    const vec3 tip = path.back(), low = glm::mix(path.front(), tip, 0.55f);
                    for (int f = 0; f < 42; ++f) {
                        const float t = static_cast<float>(f) / 42, a = 2.4f * static_cast<float>(f);
                        ball(m, rng, glm::mix(low, tip, t) + 0.022f * (1.15f - t) * vec3(std::cos(a), 0, std::sin(a)), 0.006f, 5, 0.017f * (1.15f - 0.7f * t), Blue);
                    }
                }
                kit.add("meadow", m);
                break;
            case Bed::Marigolds:
                bushy(kit, rng, 9, 0.22f, 0.15f, 6, {0.055f, 0.35f}, kLeafGreen);
                for (int i = 0; i < 8; ++i) { const float a = rng.in(0, 7), r = 0.14f * std::sqrt(rng.unit()); ball(m, rng, {r * std::cos(a), rng.in(0.21f, 0.28f), r * std::sin(a)}, 0.014f, 22, 0.014f, DeepYellow); }
                kit.add("meadow", m);
                break;
            case Bed::Daisies:
                bushy(kit, rng, 14, 0.42f, 0.20f, 5, {0.06f, 0.30f}, kLeafGreen);
                for (int i = 0; i < 16; ++i) {
                    const std::vector<vec3> path = stalk(m, rng, {rng.in(-0.12f, 0.12f), 0, rng.in(-0.12f, 0.12f)}, rng.in(0.45f, 0.75f), 0.0028f, Stalk, Look::Close);
                    ball(m, rng, path.back(), 0.007f, 10, 0.006f, Yellow);
                    for (int p = 0; p < 13; ++p) {
                        const float a = 2 * kPi * static_cast<float>(p) / 13;
                        MeshData petal;
                        broad_leaf(petal, rng, path.back(), a, 0.027f, 0.009f, 0.1f, 0.15f, 0.6f, 1);
                        for (Vertex& v : petal.vertices) v.uv = swatch(White, 0.9f);
                        append(m, petal);
                    }
                }
                kit.add("meadow", m);
                break;
            default: bushy(kit, rng, 12, rng.in(0.55f, 0.85f), 0.24f, 11, {0.095f, 0.50f}, kDarkLeaf); break;
        }
}

// Loosened soil with a rounded rim: 2 m along X, which begin at the origin.
int bed_piece(int which)
{
    return once(std::format("bed piece {}", which % 3), [&](Kit& kit) {
        const auto number = static_cast<float>(which % 3);
        const float deep = kBedWide + 0.10f;
        kit.add("field soil", finish(sheet(20, 13, [=](float u, float v) {
            const vec2 p(2.06f * u - 0.03f, (0.5f - v) * deep);
            const float in = std::min({p.x + 0.03f, 2.03f - p.x, deep / 2 - std::abs(p.y)}), ends = std::min(ramp(0.0f, 0.15f, in), ramp(0.0f, 0.15f, deep / 2 - std::abs(p.y)));
            return vec3(p.x, -0.02f + ends * (0.125f + 0.030f * noise2(p / 0.23f, 0, 0, 845 + static_cast<uint32_t>(which % 3)) + 0.020f * noise2(p / 0.09f, 0, 0, 846)), p.y);
        }, [=](float u, float v) { return vec2(2.06f * u, -v * deep) / 3.0f + number * vec2(0.31f, 0.43f); }), 80));
    });
}

// Hornbeam that is cut twice a year: twigs inside, and leaves where the light is. They end as if cut with a knife, but for a few shoots of this month.
int hedge_piece(int which)
{
    const bool ends = which == kHedgeEnd;       // the last quarter of a metre, whose +X side one sees as well
    return once(ends ? "hedge end" : std::format("clipped hedge {}", which % 3), [&](Kit& kit) {
        Rng rng(8680 + static_cast<uint64_t>(ends ? 5 : which % 3));
        const vec3 kHalf(ends ? 0.11f : 0.78f, 0.675f, 0.34f);
        MeshData leaves, dark;
        for (int i = 0; i < (ends ? 620 : 2300); ++i) {
            // On one of the two sides or on top, and rounded where they meet.
            const float u = rng.unit(), side = rng.unit() < 0.5f ? -1.0f : 1.0f;
            const bool top = u < 0.26f, shoot = rng.unit() < 0.03f;
            vec3 at = top ? vec3(rng.in(-1, 1), 1, rng.in(-1, 1)) : vec3(rng.in(-1, 1), rng.in(-0.96f, 1), side);
            const bool last = ends && !top && rng.unit() < 0.62f;
            if (last) at = {1, at.y, rng.in(-1, 1)};
            const vec3 out = last ? glm::normalize(vec3(1, 0.25f, 0.4f * at.z)) : glm::normalize(top ? vec3(0, 1, 0.5f * at.z) : vec3(0, 0.25f + 0.5f * std::max(at.y - 0.6f, 0.0f), side));
            const float bulge = 0.035f * noise3(at * vec3(1.7f, 1.7f, 1), 868 + static_cast<uint32_t>(which));
            at = at * kHalf + vec3(0, kHalf.y, 0) + out * (bulge - 0.09f * rng.unit() * rng.unit() + (shoot ? 0.07f : 0.0f));
            if (at.y > 1.25f && std::abs(at.z) > 0.28f) at.y -= 0.04f;
            MeshData leaf;
            const float size = rng.in(0.045f, 0.070f);
            broad_leaf(leaf, rng, {}, rng.in(0, 2 * kPi), size, 0.62f * size, 0.1f, 0.3f, 0.45f, 2);
            const float light = saturate(0.25f + 0.45f * at.y + rng.in(-0.15f, 0.18f) + (shoot ? 0.3f : 0.0f));
            for (Vertex& v : leaf.vertices) v.uv = swatch(light > 0.55f ? kLeafGreen : kDarkLeaf, light);
            append(leaves, moved(leaf, frame(at, glm::normalize(glm::cross(out, vec3(0.2f, 0.3f, 1))) , out + 0.5f * anywhere_on_ball(rng))));
        }
        append(dark, bar({-kHalf.x, -0.05f, -kHalf.z + 0.11f}, {kHalf.x - (ends ? 0.08f : 0.0f), 2 * kHalf.y - 0.12f, kHalf.z - 0.11f}, 0, false));
        for (Vertex& v : dark.vertices) v.uv = deep_shade(kDarkLeaf);
        kit.add("crops", leaves), kit.add("crops", dark);
    });
}

int washing_wires()
{
    return once("washing wires", [](Kit& kit) {
        for (const float line : {-0.58f, -0.2f, 0.2f, 0.58f}) {
            std::vector<vec3> path;
            for (int i = 0; i <= 8; ++i) { const float t = static_cast<float>(i) / 8; path.push_back({7.6f * t, 1.94f - 0.34f * t * (1 - t), line}); }
            kit.add("wood new", pipe(path, 0.0022f, 3));
        }
    });
}

// ---- Several in one ---------------------------------------------------------------------------------------------------------
//
// Every object costs memory and time in each frame, however small it is. What always stands together is one.

// What nobody can mow at the foot of a wall or below a fence, 1.5 m of it along X.
int grass_row(int which, bool nettles)
{
    return once(std::format("{} row {}", nettles ? "nettle" : "grass", which % (nettles ? 2 : 4)), [&](Kit& kit) {
        Rng rng(8740 + static_cast<uint64_t>(which % 4) + (nettles ? 10 : 0));
        MeshData m;
        for (float x = -0.72f; x < 0.75f; x += rng.in(0.12f, 0.27f)) {
            const float u = rng.unit(), size = rng.in(0.45f, 0.95f);
            const mat4 there = at(x, -0.005f, rng.in(-0.08f, 0.08f)) * glm::rotate(mat4(1), rng.in(0, 6.28f), vec3(0, 1, 0)) * glm::scale(mat4(1), vec3(size));
            append(m, moved(clump(u < 0.25f ? Clump::Tall : u < 0.62f ? Clump::Rye : u < 0.86f ? Clump::Turf : Clump::Dandelion, rng.next() % 5), there));
        }
        kit.add("meadow", m);
        if (nettles) for (float x = -0.7f; x < 0.72f; x += rng.in(0.17f, 0.32f)) {
            const float size = rng.in(0.7f, 1.1f);
            const mat4 there = at(x, -0.02f, rng.in(-0.06f, 0.14f)) * glm::rotate(mat4(1), rng.in(0, 6.28f), vec3(0, 1, 0)) * glm::scale(mat4(1), vec3(size));
            Kit one;
            bushy(one, rng, 12, rng.in(0.55f, 0.85f), 0.24f, 11, {0.095f, 0.50f}, kDarkLeaf);
            for (const Part& p : one.parts) kit.add(p.material.c_str(), p.mesh, there);
        }
    });
}

}   // namespace land
