#include "alley.h"

#include <algorithm>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

ModelFile file;
Rng rng(1222);

void put(Parts& to, const char* material, MeshData mesh, const mat4& where, float crease)
{
    to.push_back({material, finish(moved(std::move(mesh), where), crease)});
}
vec2 anywhere()
{
    const float u = rng.unit();
    return {u, rng.unit()};
}
MeshData box(vec3 size, float bevel, float uv) { return rounded_box(size, bevel, {uv, Grain::None, anywhere()}); }
MeshData block(vec3 size)
{
    MeshData all;
    for (const mat4& face : {mat4(1), turn_y(90), turn_y(180), turn_y(270), turn(90, {1, 0, 0}), turn(-90, {1, 0, 0})}) {
        const vec3 s = glm::abs(glm::mat3(glm::transpose(face)) * size);
        append(all, moved(sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * s.x, (v - 0.5f) * s.y, s.z / 2); }, [](float u, float v) { return vec2(u, v); }), face));
    }
    return all;
}
MeshData plank(vec3 size, float bevel, float uv) { return rounded_box(size, bevel, {uv, Grain::AlongV, anywhere()}); }
MeshData rod(vec3 a, vec3 b, float radius, int sides)
{
    return tube({a, b}, [=](float) { return radius; }, sides, false, 0.5f);
}
// Long straight pieces beside short bends would make the curve shoot past its
// points: they get more points, closer together towards the bend.
std::vector<vec3> eased(const std::vector<vec3>& p)
{
    std::vector<vec3> out;
    const auto length = [&](size_t i) { return glm::distance(p[i], p[i + 1]); };
    for (size_t i = 0; i + 1 < p.size(); ++i) {
        out.push_back(p[i]);
        const float own = length(i);
        std::vector<float> places;
        if (i > 0) for (float d = length(i - 1); d < own * 0.45f; d *= 2.5f) places.push_back(d / own);
        const size_t first = places.size();
        if (i + 2 < p.size()) for (float d = length(i + 1); d < own * 0.45f; d *= 2.5f) places.push_back(1 - d / own);
        std::reverse(places.begin() + static_cast<std::ptrdiff_t>(first), places.end());
        for (float t : places) out.push_back(glm::mix(p[i], p[i + 1], t));
    }
    out.push_back(p.back());
    return out;
}
MeshData pipe(const std::vector<vec3>& points, float radius, int sides, int steps)
{
    return tube(steps > 1 ? curve(eased(points), steps) : points, [=](float) { return radius; }, sides, false, 0.5f);
}
// book-begin: surface-nets
// Surface nets: every cell the surface passes through gets one point, the mean
// of where it crosses the cell's edges; cells around a crossed edge are joined.
MeshData grown(const std::function<float(vec3)>& distance, vec3 low, vec3 high, float step)
{
    const glm::ivec3 n = glm::ivec3((high - low) / step) + 1;
    const auto id = [&](int x, int y, int z) { return static_cast<size_t>((z * n.y + y) * n.x + x); };
    std::vector<float> d(static_cast<size_t>(n.x) * n.y * n.z);
    for (int z = 0; z < n.z; ++z)
        for (int y = 0; y < n.y; ++y)
            for (int x = 0; x < n.x; ++x) d[id(x, y, z)] = distance(low + vec3(x, y, z) * step);
    MeshData m;
    std::vector<uint32_t> point(d.size(), ~0u);
    for (int z = 0; z + 1 < n.z; ++z) {
        for (int y = 0; y + 1 < n.y; ++y) {
            for (int x = 0; x + 1 < n.x; ++x) {
                vec3 sum(0);
                int crossed = 0;
                for (int e = 0; e < 12; ++e) {   // an edge: along one axis, at one of four corners
                    const int axis = e / 4, a = e % 4 & 1, b = e % 4 >> 1;
                    glm::ivec3 from(0), to;
                    from[(axis + 1) % 3] = a, from[(axis + 2) % 3] = b, to = from, to[axis] = 1;
                    const float da = d[id(x + from.x, y + from.y, z + from.z)], db = d[id(x + to.x, y + to.y, z + to.z)];
                    if ((da < 0) == (db < 0)) continue;
                    sum += glm::mix(vec3(from), vec3(to), da / (da - db));
                    ++crossed;
                }
                if (crossed == 0) continue;
                point[id(x, y, z)] = static_cast<uint32_t>(m.vertices.size());
                const vec3 p = low + (vec3(x, y, z) + sum / static_cast<float>(crossed)) * step;
                Vertex v{};
                v.position = p, v.uv = vec2(p.x + p.z, p.y);
                m.vertices.push_back(v);
            }
        }
    }
    for (int z = 1; z + 1 < n.z; ++z) {
        for (int y = 1; y + 1 < n.y; ++y) {
            for (int x = 1; x + 1 < n.x; ++x) {
                for (int axis = 0; axis < 3; ++axis) {
                    glm::ivec3 u(0), v(0), w(0);
                    u[axis] = 1, v[(axis + 1) % 3] = 1, w[(axis + 2) % 3] = 1;
                    const bool in = d[id(x, y, z)] < 0;
                    if (in == (d[id(x + u.x, y + u.y, z + u.z)] < 0)) continue;
                    const uint32_t a = point[id(x - v.x - w.x, y - v.y - w.y, z - v.z - w.z)], b = point[id(x - w.x, y - w.y, z - w.z)], c = point[id(x, y, z)], e = point[id(x - v.x, y - v.y, z - v.z)];
                    if (in) m.indices.insert(m.indices.end(), {a, b, c, a, c, e});
                    else m.indices.insert(m.indices.end(), {a, c, b, a, e, c});
                }
            }
        }
    }
    return m;
}
// book-end: surface-nets
float capsule(vec3 p, vec3 a, vec3 b, float ra, float rb)
{
    const vec3 ab = b - a;
    const float t = std::clamp(glm::dot(p - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
    return glm::length(p - a - ab * t) - glm::mix(ra, rb, t);
}
float egg(vec3 p, vec3 c, vec3 r)
{
    const float k = glm::length((p - c) / r);
    return (k - 1) * std::min({r.x, r.y, r.z});
}
float both(float a, float b, float soft)
{
    const float h = std::max(soft - std::abs(a - b), 0.0f) / soft;
    return std::min(a, b) - h * h * soft * 0.25f;
}
MeshData disc(float radius, int sides) { return turned({{radius, 0, true}, {0, 0}}, sides, 1, 1, 1); }
MeshData ring(float radius, float thick, int around, int sides)
{
    around = enough_sides(radius, around);
    std::vector<vec3> path;
    for (int i = 0; i < around; ++i) {
        const float a = static_cast<float>(i) * 2 * kPi / static_cast<float>(around);
        path.push_back({radius * std::cos(a), 0, radius * std::sin(a)});
    }
    return tube(path, [=](float) { return thick; }, sides, true, 0.5f);
}
MeshData picture(float width, float height, vec2 top_left, vec2 bottom_right)
{
    return sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * width, (v - 0.5f) * height, 0); },
                 [=](float u, float v) { return glm::mix(top_left, bottom_right, vec2(u, 1 - v)); });
}
mat4 on_wall(int side, float z, float y, float setback)
{
    const float s = static_cast<float>(side);
    return at(s * (kHalf + setback), y, z) * turn_y(-90.0f * s);
}

// ---- Invented letters and pictures ------------------------------------------

namespace {

using Stroke = std::vector<vec2>;
using Strokes = std::vector<Stroke>;

Stroke arc(vec2 centre, vec2 radius, float from, float to, int pieces = 7)
{
    Stroke s;
    for (int i = 0; i <= pieces; ++i) {
        const float a = glm::radians(from + (to - from) * static_cast<float>(i) / static_cast<float>(pieces));
        s.push_back(centre + radius * vec2(std::cos(a), std::sin(a)));
    }
    return s;
}
Stroke arc(vec2 centre, float radius, float from, float to, int pieces = 7) { return arc(centre, vec2(radius), from, to, pieces); }
Stroke joined(std::initializer_list<Stroke> parts)
{
    Stroke s;
    for (const Stroke& p : parts) s.insert(s.end(), p.begin(), p.end());
    return s;
}

std::vector<Strokes> make_glyphs()
{
    return {
        // 0: a hood over a hook
        {arc({0, 0.02f}, 0.40f, 15, 165), joined({{{0.0f, 0.22f}}, arc({-0.13f, -0.30f}, 0.13f, 0, -150, 6)}), {{0.20f, -0.05f}, {0.36f, -0.28f}}},
        // 1: a loop that runs into a sweep
        {joined({arc({-0.12f, 0.24f}, 0.17f, -60, 260, 12), {{0.36f, -0.40f}}}), {{-0.40f, -0.18f}, {-0.02f, -0.18f}}, {{-0.34f, -0.42f}, {0.12f, -0.42f}}},
        // 2: three bars held by an arc
        {joined({{{-0.40f, 0.38f}}, arc({0.10f, 0.0f}, 0.38f, 90, -90, 10), {{-0.30f, -0.38f}}}), {{-0.36f, 0.12f}, {0.22f, 0.12f}}, {{-0.28f, -0.12f}, {0.16f, -0.12f}}},
        // 3: lightning with a drop
        {{{-0.38f, 0.40f}, {0.34f, 0.40f}, {-0.14f, 0.02f}, {0.36f, 0.02f}, {-0.30f, -0.44f}}, arc({0.28f, -0.30f}, 0.07f, 0, 330, 7)},
        // 4: a mast with two sails
        {{{-0.30f, 0.44f}, {-0.30f, -0.44f}}, arc({-0.16f, 0.22f}, vec2(0.46f, 0.20f), 80, -80, 8), arc({-0.16f, -0.24f}, vec2(0.36f, 0.18f), 80, -80, 8)},
        // 5: a bowl under two ticks
        {arc({0, -0.02f}, 0.40f, 188, 352, 10), {{-0.16f, 0.40f}, {-0.10f, 0.12f}}, {{0.16f, 0.40f}, {0.10f, 0.12f}}, {{-0.10f, -0.20f}, {0.10f, -0.20f}}},
        // 6: a crossing with a tail
        {{{-0.42f, 0.20f}, {-0.14f, 0.28f}, {0.14f, 0.12f}, {0.42f, 0.20f}}, joined({{{0.02f, 0.44f}}, arc({0.22f, -0.22f}, 0.20f, 180, 330, 7)}), {{-0.36f, -0.10f}, {-0.16f, -0.40f}}},
        // 7: a snail
        {joined({arc({0.0f, 0.0f}, 0.12f, 200, 20, 6), arc({-0.05f, 0.0f}, 0.24f, 20, -160, 7), arc({0.04f, 0.0f}, 0.40f, 200, 40, 9)})},
        // 8: a gate with a lamp in it
        {{{-0.38f, -0.44f}, {-0.38f, 0.30f}, {-0.20f, 0.42f}, {0.38f, 0.42f}, {0.38f, -0.44f}}, arc({0.0f, 0.12f}, 0.10f, 0, 330, 8), {{0.0f, -0.10f}, {0.0f, -0.36f}}},
        // 9: two reeds in the wind
        {arc({-0.62f, -0.42f}, vec2(0.50f, 0.86f), 0, 78, 7), arc({-0.26f, -0.42f}, vec2(0.50f, 0.86f), 0, 78, 7), {{-0.40f, 0.02f}, {0.40f, -0.08f}}},
        // 10: a fork on a ring
        {{{-0.34f, 0.44f}, {0.0f, 0.08f}, {0.34f, 0.44f}}, {{0.0f, 0.08f}, {0.0f, -0.10f}}, arc({0.0f, -0.27f}, 0.17f, 90, 430, 11)},
        // 11: a ladder that lost a rung
        {{{-0.24f, 0.44f}, {-0.24f, -0.44f}}, joined({{{0.24f, 0.44f}}, arc({0.40f, -0.28f}, 0.16f, 180, 290, 5)}), {{-0.24f, 0.22f}, {0.24f, 0.22f}}, {{-0.42f, -0.12f}, {0.24f, -0.12f}}},
        // 12: a moon and three sparks
        {arc({0.12f, 0.0f}, vec2(0.46f, 0.42f), 100, 260, 10), {{0.06f, 0.24f}, {0.36f, 0.30f}}, {{0.02f, 0.0f}, {0.40f, 0.0f}}, {{0.06f, -0.24f}, {0.36f, -0.30f}}},
        // 13: a tent with a guy rope
        {{{-0.40f, -0.30f}, {-0.04f, 0.42f}, {0.26f, -0.30f}}, {{-0.22f, -0.08f}, {0.42f, -0.08f}}, joined({{{0.02f, -0.08f}}, arc({0.14f, -0.32f}, 0.12f, 180, 300, 5)})},
    };
}

}   // namespace

const Strokes& glyph(int number)
{
    static const std::vector<Strokes> all = make_glyphs();
    return all[static_cast<size_t>(number) % all.size()];
}

Strokes umbrella_picture()
{
    Strokes s = {joined({arc({0, 0.02f}, vec2(0.48f, 0.40f), 180, 0, 16)}), joined({{{0, 0.50f}, {0, -0.34f}}, arc({-0.09f, -0.36f}, 0.09f, 0, -190, 8)})};
    for (int i = 0; i < 4; ++i) s.push_back(arc({-0.36f + 0.24f * static_cast<float>(i), 0.02f}, vec2(0.115f, 0.07f), 180, 0, 5));
    s.push_back(arc({0, 0.02f}, vec2(0.23f, 0.40f), 172, 98, 6));
    s.push_back(arc({0, 0.02f}, vec2(0.23f, 0.40f), 8, 82, 6));
    return s;
}
Strokes bowl_picture()
{
    Strokes s = {{{-0.46f, 0.0f}, {0.46f, 0.0f}}, arc({0, 0}, vec2(0.40f, 0.36f), 190, 350, 13), {{-0.16f, -0.42f}, {0.16f, -0.42f}},
                 {{0.02f, 0.07f}, {0.44f, 0.36f}}, {{0.12f, 0.06f}, {0.50f, 0.27f}}};
    for (int i = 0; i < 3; ++i) {
        const float x = -0.32f + 0.15f * static_cast<float>(i);
        s.push_back({{x, 0.08f}, {x + 0.03f, 0.16f}, {x - 0.02f, 0.25f}, {x + 0.02f, 0.34f}, {x + 0.005f, 0.42f}});
    }
    return s;
}
Strokes fish_picture()
{
    return {arc({0.06f, -0.22f}, vec2(0.40f, 0.42f), 25, 155, 11), arc({0.06f, 0.22f}, vec2(0.40f, 0.42f), -25, -155, 11), {{-0.30f, 0.02f}, {-0.48f, 0.20f}, {-0.42f, 0.0f}, {-0.48f, -0.20f}, {-0.30f, -0.02f}},
            arc({0.26f, 0.05f}, 0.035f, 0, 330, 6), arc({0.02f, 0.0f}, vec2(0.14f, 0.16f), 60, -60, 5)};
}

MeshData neon(const Strokes& strokes, float size, float radius)
{
    MeshData all;
    int k = 0;
    for (const Stroke& stroke : strokes) {
        std::vector<vec3> path;   // a little apart where strokes cross
        for (const vec2& p : stroke) path.push_back(vec3(p * size, 0.0008f * static_cast<float>(k % 4)));
        ++k;
        append(all, tube(path, [=](float) { return radius; }, 5, false));
    }
    return all;
}

}   // namespace alley
