#include "mesh_builder.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

uint32_t Rng::next()   // PCG32
{
    const uint64_t old = state;
    state = old * 6364136223846793005ull + 1442695040888963407ull;
    const uint32_t x = static_cast<uint32_t>(((old >> 18) ^ old) >> 27), r = static_cast<uint32_t>(old >> 59);
    return (x >> r) | (x << ((32 - r) & 31));
}
float Rng::unit() { return static_cast<float>(next() >> 8) / 16777216.0f; }

namespace {

constexpr float kPi = 3.14159265f;

uint32_t mix(uint32_t h)
{
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return h ^ (h >> 16);
}
uint32_t hash(int x, int y, int z, uint32_t seed)
{
    return mix(static_cast<uint32_t>(x) + mix(static_cast<uint32_t>(y) + mix(static_cast<uint32_t>(z) + mix(seed + 77u))));
}
float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }

// A slope in a random direction at each lattice point.
float slope(uint32_t h, glm::vec3 d)
{
    static const glm::vec3 directions[12] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1}, {-1, 0, 1},
                                             {1, 0, -1}, {-1, 0, -1}, {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}};
    return glm::dot(directions[h % 12], d);
}

void quad(MeshData& m, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    m.indices.insert(m.indices.end(), {a, b, c, a, c, d});
}
uint32_t vertex(MeshData& m, glm::vec3 p, glm::vec2 uv)
{
    m.vertices.push_back({p, glm::vec3(0), uv});
    return static_cast<uint32_t>(m.vertices.size() - 1);
}

}   // namespace

float noise3(glm::vec3 p, uint32_t seed)
{
    const glm::vec3 cell = glm::floor(p), f = p - cell;
    const int x = static_cast<int>(cell.x), y = static_cast<int>(cell.y), z = static_cast<int>(cell.z);
    const float u = fade(f.x), v = fade(f.y), w = fade(f.z);
    float sum = 0;
    for (int k = 0; k < 2; ++k) {
        for (int j = 0; j < 2; ++j) {
            for (int i = 0; i < 2; ++i) {
                sum += slope(hash(x + i, y + j, z + k, seed), f - glm::vec3(i, j, k)) * (i ? u : 1 - u) * (j ? v : 1 - v) *
                       (k ? w : 1 - w);
            }
        }
    }
    return sum;
}

float noise2(glm::vec2 p, int period_x, int period_y, uint32_t seed)
{
    const glm::vec2 cell = glm::floor(p), f = p - cell;
    const auto wrap = [](int i, int n) { return n > 0 ? (i % n + n) % n : i; };
    const float u = fade(f.x), v = fade(f.y);
    // The directions are worked out once: pictures ask for thousands of millions of them.
    static const std::vector<glm::vec2> directions = [] {
        std::vector<glm::vec2> all;
        for (int i = 0; i < 4096; ++i) {
            const float angle = static_cast<float>(i) * (6.2831853f / 4096.0f);
            all.push_back({std::cos(angle), std::sin(angle)});
        }
        return all;
    }();
    float sum = 0;
    for (int j = 0; j < 2; ++j) {
        for (int i = 0; i < 2; ++i) {
            const uint32_t h = hash(wrap(static_cast<int>(cell.x) + i, period_x), wrap(static_cast<int>(cell.y) + j, period_y), 0, seed);
            sum += glm::dot(directions[h % 4096], f - glm::vec2(i, j)) * (i ? u : 1 - u) * (j ? v : 1 - v);
        }
    }
    return sum * 1.4f;
}

float fbm2(glm::vec2 p, int period_x, int period_y, int octaves, uint32_t seed)
{
    float sum = 0, weight = 0.5f;
    for (int i = 0; i < octaves; ++i) {
        sum += weight * noise2(p, period_x, period_y, seed + static_cast<uint32_t>(i) * 101u);
        p *= 2.0f;
        period_x *= 2, period_y *= 2;
        weight *= 0.5f;
    }
    return sum;
}

void append(MeshData& to, const MeshData& mesh)
{
    const uint32_t first = static_cast<uint32_t>(to.vertices.size());
    to.vertices.insert(to.vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
    for (uint32_t i : mesh.indices) to.indices.push_back(first + i);
}

MeshData moved(MeshData mesh, const glm::mat4& by)
{
    const glm::mat3 turn = glm::transpose(glm::inverse(glm::mat3(by)));
    for (Vertex& v : mesh.vertices) {
        v.position = glm::vec3(by * glm::vec4(v.position, 1.0f));
        if (glm::dot(v.normal, v.normal) > 0) v.normal = glm::normalize(turn * v.normal);
    }
    return mesh;
}

void displace(MeshData& mesh, const std::function<glm::vec3(glm::vec3)>& offset)
{
    for (Vertex& v : mesh.vertices) v.position += offset(v.position);
}

void set_normals(MeshData& mesh, float crease)
{
    // Vertices at the same place, whichever texture coordinate they have.
    const auto key = [](glm::vec3 p) {
        const glm::ivec3 q = glm::ivec3(glm::round(p * 20000.0f));
        return (static_cast<uint64_t>(static_cast<uint32_t>(q.x) & 0x1fffff) << 42) |
               (static_cast<uint64_t>(static_cast<uint32_t>(q.y) & 0x1fffff) << 21) | (static_cast<uint32_t>(q.z) & 0x1fffff);
    };
    std::vector<glm::vec3> areas;
    std::unordered_map<uint64_t, std::vector<uint32_t>> around;   // triangles touching a place
    std::vector<glm::vec3> own(mesh.vertices.size(), glm::vec3(0));
    for (size_t t = 0; t < mesh.indices.size() / 3; ++t) {
        const auto at = [&](size_t k) { return mesh.vertices[mesh.indices[t * 3 + k]].position; };
        areas.push_back(glm::cross(at(1) - at(0), at(2) - at(0)));
        if (glm::length(areas[t]) < 1e-12f) continue;
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t v = mesh.indices[t * 3 + k];
            own[v] += areas[t];
            std::vector<uint32_t>& list = around[key(mesh.vertices[v].position)];
            if (list.empty() || list.back() != t) list.push_back(static_cast<uint32_t>(t));
        }
    }
    const float limit = std::cos(glm::radians(crease));
    for (size_t v = 0; v < mesh.vertices.size(); ++v) {
        if (glm::length(own[v]) < 1e-12f) {
            mesh.vertices[v].normal = {0, 1, 0};
            continue;
        }
        const glm::vec3 reference = glm::normalize(own[v]);
        glm::vec3 sum(0);
        for (uint32_t t : around[key(mesh.vertices[v].position)]) {
            if (glm::dot(glm::normalize(areas[t]), reference) >= limit) sum += areas[t];
        }
        mesh.vertices[v].normal = glm::normalize(glm::length(sum) > 1e-12f ? sum : reference);
    }
}

MeshData finish(MeshData mesh, float crease)
{
    // Drop triangles without area: the poles of turned bodies.
    std::vector<uint32_t> kept;
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const glm::vec3 a = mesh.vertices[mesh.indices[i]].position, b = mesh.vertices[mesh.indices[i + 1]].position,
                        c = mesh.vertices[mesh.indices[i + 2]].position;
        if (glm::length(glm::cross(b - a, c - a)) < 1e-10f) continue;
        kept.insert(kept.end(), {mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]});
    }
    mesh.indices = std::move(kept);
    set_normals(mesh, crease);

    // Leave out vertices nothing refers to.
    std::vector<uint32_t> to(mesh.vertices.size(), ~0u);
    std::vector<Vertex> used;
    for (uint32_t& i : mesh.indices) {
        if (to[i] == ~0u) {
            to[i] = static_cast<uint32_t>(used.size());
            used.push_back(mesh.vertices[i]);
        }
        i = to[i];
    }
    mesh.vertices = std::move(used);
    return mesh;
}

MeshData rounded_box(glm::vec3 size, float bevel, const BoxUv& uv, glm::ivec3 cuts)
{
    MeshData m;
    const glm::vec3 h = size * 0.5f, inner = h - bevel;
    std::vector<float> lines[3];
    for (int a = 0; a < 3; ++a) {
        lines[a].push_back(-h[a]);
        for (int i = 0; i <= cuts[a]; ++i) lines[a].push_back(-inner[a] + 2 * inner[a] * static_cast<float>(i) / static_cast<float>(cuts[a]));
        lines[a].push_back(h[a]);
    }
    const int longest = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
    for (int face = 0; face < 6; ++face) {
        const int n = face / 2;
        int a = (n + 1) % 3, b = (n + 2) % 3;         // a x b points along +n
        const bool negative = face % 2 == 1;
        if (negative) std::swap(a, b);
        const uint32_t first = static_cast<uint32_t>(m.vertices.size());
        for (float y : lines[b]) {
            for (float x : lines[a]) {
                glm::vec3 q;
                q[n] = negative ? -h[n] : h[n], q[a] = x, q[b] = y;
                const glm::vec3 core = glm::clamp(q, -inner, inner);
                const glm::vec3 p = core + glm::normalize(q - core) * bevel;
                glm::vec2 t;
                if (uv.grain == Grain::None) {
                    t = n == 1 ? glm::vec2(q.x, q.z) : glm::vec2(n == 0 ? q.z : q.x, -q.y);
                } else {
                    const int along = n == longest ? a : longest, across = n == longest ? b : 3 - n - longest;
                    t = uv.grain == Grain::AlongU ? glm::vec2(q[along], q[across]) : glm::vec2(q[across], q[along]);
                }
                vertex(m, p, t / uv.size + uv.offset + glm::vec2(0.37f, 0.61f) * static_cast<float>(face));
            }
        }
        const uint32_t na = static_cast<uint32_t>(lines[a].size()), nb = static_cast<uint32_t>(lines[b].size());
        for (uint32_t j = 0; j + 1 < nb; ++j) {
            for (uint32_t i = 0; i + 1 < na; ++i) {
                const uint32_t v = first + j * na + i;
                quad(m, v, v + 1, v + na + 1, v + na);
            }
        }
    }
    return m;
}

MeshData tile(float width, float depth, float height, float bevel, const BoxUv& uv)
{
    MeshData m;
    const float w = width * 0.5f, d = depth * 0.5f;
    const auto ring = [&](float inset, float y) {
        const uint32_t first = static_cast<uint32_t>(m.vertices.size());
        for (const glm::vec2 c : {glm::vec2(-1, 1), glm::vec2(1, 1), glm::vec2(1, -1), glm::vec2(-1, -1)}) {
            const glm::vec3 p(c.x * (w - inset), y, c.y * (d - inset));
            vertex(m, p, (glm::vec2(p.x, p.z) + glm::vec2(c.x, c.y) * -y) / uv.size + uv.offset);
        }
        return first;
    };
    const uint32_t top = ring(bevel, 0), rim = ring(0, -bevel), foot = ring(0, -height);
    quad(m, top, top + 1, top + 2, top + 3);
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t k = (i + 1) % 4;
        quad(m, rim + i, rim + k, top + k, top + i);
        quad(m, foot + i, foot + k, rim + k, rim + i);
    }
    return m;
}

namespace {

glm::vec3 spline(glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, float t)   // Catmull-Rom, from b to c
{
    return 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * (t * t) +
                   (3.0f * b - a - 3.0f * c + d) * (t * t * t));
}

}   // namespace

std::vector<glm::vec3> curve(const std::vector<glm::vec3>& points, int steps, bool closed)
{
    std::vector<glm::vec3> out;
    const int n = static_cast<int>(points.size());
    const auto at = [&](int i) { return closed ? points[(i % n + n) % n] : points[std::clamp(i, 0, n - 1)]; };
    for (int i = 0; i < (closed ? n : n - 1); ++i) {
        for (int s = 0; s < steps; ++s) {
            out.push_back(spline(at(i - 1), at(i), at(i + 1), at(i + 2), static_cast<float>(s) / static_cast<float>(steps)));
        }
    }
    if (!closed) out.push_back(points.back());
    return out;
}

float g_round_within = 0;
int enough_sides(float radius, int asked)
{
    if (!(g_round_within > 0) || radius < 0.06f) return asked;
    return std::max(asked, 2 * static_cast<int>(std::ceil(0.5f * 3.14159265f / std::acos(1 - g_round_within / radius))));
}

MeshData turned(const std::vector<OutlinePoint>& outline, int segments, int steps, float u_repeats, float v_size)
{
    segments = enough_sides(std::max_element(outline.begin(), outline.end(), [](const OutlinePoint& a, const OutlinePoint& b) { return a.radius < b.radius; })->radius, segments);
    // Smooth pieces between corners; a corner is stored twice so that the
    // normals on both sides may differ.
    std::vector<glm::vec2> line;
    for (size_t first = 0; first + 1 < outline.size();) {
        size_t last = first + 1;
        while (last + 1 < outline.size() && !outline[last].corner) ++last;
        std::vector<glm::vec3> piece;
        for (size_t i = first; i <= last; ++i) piece.push_back({outline[i].radius, outline[i].height, 0});
        for (const glm::vec3& p : piece.size() > 2 ? curve(piece, steps) : piece) line.push_back({std::max(p.x, 0.0f), p.y});
        first = last;
    }
    MeshData m;
    float along = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        if (i > 0) along += glm::distance(line[i], line[i - 1]);
        for (int s = 0; s <= segments; ++s) {
            const float u = static_cast<float>(s) / static_cast<float>(segments);
            const float angle = (s == segments ? 0.0f : u) * 6.2831853f;
            vertex(m, {line[i].x * std::sin(angle), line[i].y, line[i].x * std::cos(angle)}, {u * u_repeats, -along / v_size});
        }
    }
    const uint32_t row = static_cast<uint32_t>(segments) + 1;
    for (uint32_t i = 0; i + 1 < line.size(); ++i) {
        if (glm::distance(line[i], line[i + 1]) < 1e-6f) continue;
        for (uint32_t s = 0; s + 1 < row; ++s) quad(m, i * row + s, i * row + s + 1, (i + 1) * row + s + 1, (i + 1) * row + s);
    }
    return m;
}

MeshData tube(const std::vector<glm::vec3>& path, const std::function<float(float)>& radius, int sides, bool closed, float uv_size)
{
    MeshData m;
    const int n = static_cast<int>(path.size()), rows = closed ? n + 1 : n;
    const auto direction = [&](int i) {
        const glm::vec3 before = path[closed ? (i - 1 + n) % n : std::max(i - 1, 0)], after = path[closed ? (i + 1) % n : std::min(i + 1, n - 1)];
        return glm::normalize(after - before);
    };
    // The cross-section is carried along with as little twist as possible.
    const glm::vec3 start = direction(0);
    glm::vec3 side = glm::normalize(glm::cross(start, std::abs(start.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0)));
    std::vector<glm::vec3> frame;
    for (int i = 0; i < rows; ++i) {
        const glm::vec3 d = direction(i % n);
        side = glm::normalize(side - d * glm::dot(side, d));
        frame.push_back(side);
    }
    // On a ring, spread what is left of the twist over its length.
    float twist = 0;
    if (closed) {
        const glm::vec3 other = glm::cross(start, frame[0]);
        twist = std::atan2(glm::dot(frame.back(), other), glm::dot(frame.back(), frame[0]));
    }
    float along = 0;
    for (int i = 0; i < rows; ++i) {
        const int at = i % n;
        const float t = static_cast<float>(i) / static_cast<float>(rows - 1), r = radius(closed && i == n ? 0.0f : t);
        if (i > 0) along += glm::distance(path[at], path[(i - 1) % n]);
        const glm::vec3 d = direction(at), across = glm::cross(d, frame[i]);
        for (int s = 0; s <= sides; ++s) {
            const float u = static_cast<float>(s) / static_cast<float>(sides), angle = (s == sides ? 0 : u) * 6.2831853f - twist * t;
            const uint32_t v = vertex(m, path[at] + (frame[i] * std::cos(angle) + across * std::sin(angle)) * r,
                                      glm::vec2(u * std::max(std::round(6.2831853f * r / uv_size), 1.0f), along / uv_size));
            if (closed && i == n) m.vertices[v].position = m.vertices[static_cast<size_t>(s)].position;
        }
    }
    const uint32_t row = static_cast<uint32_t>(sides) + 1;
    for (uint32_t i = 0; i + 1 < static_cast<uint32_t>(rows); ++i) {
        for (uint32_t s = 0; s + 1 < row; ++s) quad(m, i * row + s, i * row + s + 1, (i + 1) * row + s + 1, (i + 1) * row + s);
    }
    if (!closed) {
        for (int end = 0; end < 2; ++end) {
            const uint32_t first = static_cast<uint32_t>(m.vertices.size()), base = end ? row * static_cast<uint32_t>(rows - 1) : 0;
            vertex(m, end ? path.back() : path.front(), {0, 0});
            for (uint32_t s = 0; s < row; ++s) m.vertices.push_back(m.vertices[base + s]);
            for (uint32_t s = 0; s + 1 < row; ++s) {
                if (end) m.indices.insert(m.indices.end(), {first, first + 1 + s, first + 2 + s});
                else m.indices.insert(m.indices.end(), {first, first + 2 + s, first + 1 + s});
            }
        }
    }
    return m;
}

MeshData sheet(int nu, int nv, const std::function<glm::vec3(float, float)>& f, const std::function<glm::vec2(float, float)>& uv)
{
    MeshData m;
    for (int j = 0; j <= nv; ++j) {
        for (int i = 0; i <= nu; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(nu), v = static_cast<float>(j) / static_cast<float>(nv);
            vertex(m, f(u, v), uv(u, v));
        }
    }
    const uint32_t row = static_cast<uint32_t>(nu) + 1;
    for (uint32_t j = 0; j < static_cast<uint32_t>(nv); ++j) {
        for (uint32_t i = 0; i + 1 < row; ++i) quad(m, j * row + i, j * row + i + 1, (j + 1) * row + i + 1, (j + 1) * row + i);
    }
    return m;
}

namespace {

// The three strips that lead from the front face over a bevelled edge to the
// back, along a boundary from a to b with the wall on its left.
void edge_strips(MeshData& m, glm::vec2 a, glm::vec2 b, glm::vec2 a_in, glm::vec2 b_in, float half, float bevel, float along_a,
                 float along_b, float uv_size)
{
    const float z[4] = {half, half - bevel, -half + bevel, -half};
    const glm::vec2 pa[4] = {a_in, a, a, a_in}, pb[4] = {b_in, b, b, b_in};
    for (int k = 0; k < 3; ++k) {
        const float u0 = (half - z[k]) / uv_size, u1 = (half - z[k + 1]) / uv_size;
        const uint32_t v = vertex(m, glm::vec3(pa[k + 1], z[k + 1]), {u1, along_a / uv_size});
        vertex(m, glm::vec3(pb[k + 1], z[k + 1]), {u1, along_b / uv_size});
        vertex(m, glm::vec3(pb[k], z[k]), {u0, along_b / uv_size});
        vertex(m, glm::vec3(pa[k], z[k]), {u0, along_a / uv_size});
        quad(m, v, v + 1, v + 2, v + 3);
    }
}

}   // namespace

MeshData wall_panel(const std::vector<float>& xs, const std::vector<float>& ys, const std::function<bool(int, int)>& solid,
                    float thickness, float bevel, float uv_size)
{
    MeshData m;
    const int nx = static_cast<int>(xs.size()) - 1, ny = static_cast<int>(ys.size()) - 1;
    const auto is_solid = [&](int i, int j) { return i >= 0 && j >= 0 && i < nx && j < ny && solid(i, j); };
    // Corners of holes move into the wall by the width of the bevel.
    const auto inset = [&](int i, int j) {
        glm::vec2 towards(0);
        for (int dj = 0; dj < 2; ++dj) {
            for (int di = 0; di < 2; ++di) {
                if (is_solid(i - 1 + di, j - 1 + dj)) towards += glm::vec2(di * 2 - 1, dj * 2 - 1);
            }
        }
        return glm::vec2(xs[i], ys[j]) + glm::sign(towards) * bevel;
    };
    const float half = thickness * 0.5f;
    for (int side = 0; side < 2; ++side) {
        std::vector<uint32_t> ids;
        for (int j = 0; j <= ny; ++j) {
            for (int i = 0; i <= nx; ++i) {
                const glm::vec2 p = inset(i, j);
                ids.push_back(vertex(m, glm::vec3(p, side ? -half : half), glm::vec2(p.x, -p.y) / uv_size));
            }
        }
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i) {
                if (!is_solid(i, j)) continue;
                const uint32_t a = ids[j * (nx + 1) + i], b = ids[j * (nx + 1) + i + 1], c = ids[(j + 1) * (nx + 1) + i + 1],
                               d = ids[(j + 1) * (nx + 1) + i];
                if (side) quad(m, b, a, d, c);
                else quad(m, a, b, c, d);
            }
        }
    }
    const auto edge = [&](int i0, int j0, int i1, int j1) {
        const glm::vec2 a(xs[i0], ys[j0]), b(xs[i1], ys[j1]);
        edge_strips(m, a, b, inset(i0, j0), inset(i1, j1), half, bevel, a.x + a.y, b.x + b.y, uv_size);
    };
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            if (!is_solid(i, j)) continue;
            if (!is_solid(i, j - 1)) edge(i, j, i + 1, j);
            if (!is_solid(i + 1, j)) edge(i + 1, j, i + 1, j + 1);
            if (!is_solid(i, j + 1)) edge(i + 1, j + 1, i, j + 1);
            if (!is_solid(i - 1, j)) edge(i, j + 1, i, j);
        }
    }
    return m;
}

MeshData arch_bay(const std::vector<glm::vec2>& arch, float spring, float half_width, float top, int rings, float thickness,
                  float bevel, float uv_size)
{
    // The wall is a fan of strips from the opening's edge to the border of
    // the piece: straight across beside the jambs, away from the arch's
    // centre above them. Neighbouring pieces meet along x = +-half_width.
    const int n = static_cast<int>(arch.size());
    std::vector<glm::vec2> border(n), edge(n), inner(n);
    for (int i = 0; i < n; ++i) {
        const glm::vec2 p = arch[i];
        if (p.y <= spring + 1e-5f) {
            border[i] = {p.x < 0 ? -half_width : half_width, p.y};
        } else {
            const glm::vec2 d = p - glm::vec2(0, spring);
            const float to_side = std::abs(d.x) > 1e-6f ? half_width / std::abs(d.x) : 1e9f, to_top = (top - spring) / d.y;
            border[i] = glm::vec2(0, spring) + d * std::min(to_side, to_top);
        }
        const glm::vec2 along = glm::normalize(arch[std::min(i + 1, n - 1)] - arch[std::max(i - 1, 0)]);
        edge[i] = p;
        inner[i] = p + glm::vec2(-along.y, along.x) * bevel;   // the wall is on the left going up and over
    }
    MeshData m;
    const float half = thickness * 0.5f;
    for (int side = 0; side < 2; ++side) {
        const uint32_t first = static_cast<uint32_t>(m.vertices.size());
        for (int k = 0; k <= rings; ++k) {
            for (int i = 0; i < n; ++i) {
                const glm::vec2 p = glm::mix(inner[i], border[i], static_cast<float>(k) / static_cast<float>(rings));
                vertex(m, glm::vec3(p, side ? -half : half), glm::vec2(p.x, -p.y) / uv_size);
            }
        }
        for (int k = 0; k < rings; ++k) {
            for (int i = 0; i + 1 < n; ++i) {
                const uint32_t v = first + static_cast<uint32_t>(k * n + i), up = v + static_cast<uint32_t>(n);
                if (side) quad(m, v + 1, v, up, up + 1);
                else quad(m, v, v + 1, up + 1, up);
            }
        }
    }
    float along = 0;
    for (int i = 0; i + 1 < n; ++i) {
        const float next = along + glm::distance(edge[i], edge[i + 1]);
        edge_strips(m, edge[i], edge[i + 1], inner[i], inner[i + 1], half, bevel, along, next, uv_size);
        along = next;
    }
    return m;
}

std::vector<float> steps(float from, float to, float size, std::vector<float> also)
{
    also.push_back(from), also.push_back(to);
    std::sort(also.begin(), also.end());
    std::vector<float> out;
    for (size_t i = 0; i + 1 < also.size(); ++i) {
        const int n = std::max(static_cast<int>(std::lround((also[i + 1] - also[i]) / size)), 1);
        for (int k = 0; k < n; ++k) out.push_back(also[i] + (also[i + 1] - also[i]) * static_cast<float>(k) / static_cast<float>(n));
    }
    out.push_back(to);
    return out;
}

MeshData hung_cloth(float width, float front, float behind, float pole, uint32_t seed, float u_size, float v_size, bool whole_picture)
{
    const float over = kPi * (pole + 0.004f), total = front + over + behind;
    const auto fold = [seed](float x, float down) {
        const float slow = noise2({x * 1.3f, down * 0.35f}, 0, 0, seed), drift = 0.30f * noise2({down * 0.55f, x * 0.4f}, 0, 0, seed + 1);
        const float phase = (x + drift * std::min(down, 1.0f)) * 21.0f + slow * 4.2f;
        const float ridge = 0.5f + 0.5f * std::sin(phase);
        const float fine = 0.5f + 0.5f * std::sin(phase * 2.3f + 1.7f + slow * 3);
        const float depth = 0.014f + 0.115f * (1 - std::exp(-down * 1.4f)) * (0.55f + 0.45f * noise2({x * 2.0f, 0.3f}, 0, 0, seed + 2));
        return depth * std::pow(ridge, 1.7f) + 0.10f * depth * fine;
    };
    const int nu = std::max(static_cast<int>(width / 0.016f), 20), nv = std::max(static_cast<int>(total / 0.045f), 20);
    return finish(sheet(nu, nv, [=](float u, float v) {
        // Folds use up cloth: the width shrinks, a little unevenly.
        const float s = (1 - v) * total, side = u - 0.5f;
        const float hem = 0.018f * noise2({u * 5.0f, 3.0f}, 0, 0, seed + 3);
        float y, z, down = 0;
        if (s < front) {
            down = front - s;
            y = -down * (1 + hem / front);
            z = pole + 0.004f + fold(u * width, down) + 0.030f * std::min(down, 1.0f);
        } else if (s < front + over) {
            const float a = (s - front) / over * kPi, r = pole + 0.004f + 0.004f * std::sin(u * 40.0f);
            y = std::sin(a) * r;
            z = std::cos(a) * r;
            // Meets the folds of both sides at the pole's height.
            z += fold(u * width, 0) * ((a < kPi / 2 ? std::cos(a) : 0.0f)) + fold(u * width + 5, 0) * (a > kPi / 2 ? std::cos(a) : 0.0f);
        } else {
            down = s - front - over;
            y = -down * (1 + hem / behind);
            z = -(pole + 0.004f + fold(u * width + 5, down) + 0.020f * std::min(down, 1.0f));
        }
        const float narrow = 1 - 0.14f * (1 - std::exp(-down * 0.8f));
        const float sway = 0.030f * down * noise2({down * 0.5f, 7.0f}, 0, 0, seed + 4);
        return glm::vec3(side * width * narrow + sway, y, z);
    }, [=](float u, float v) { return whole_picture ? glm::vec2(u, 1 - v) : glm::vec2(u * width / u_size, (1 - v) * total / v_size); }), 75);
}
