#include "land.h"

#include <algorithm>
#include <cmath>

namespace land {

ModelFile& file()
{
    static ModelFile f;
    return f;
}

mat4 frame(vec3 at, vec3 forward, vec3 up, float size)
{
    const vec3 x = glm::normalize(forward);
    vec3 z = glm::cross(x, up);
    if (glm::dot(z, z) < 1e-6f) z = glm::cross(x, std::abs(x.x) < 0.8f ? vec3(1, 0, 0) : vec3(0, 0, 1));
    z = glm::normalize(z);
    return mat4(glm::vec4(x * size, 0), glm::vec4(glm::cross(z, x) * size, 0), glm::vec4(z * size, 0), glm::vec4(at, 1));
}

vec3 anywhere_on_ball(Rng& rng)
{
    const float y = rng.in(-1, 1), a = rng.in(0, 2 * kPi), r = std::sqrt(std::max(1 - y * y, 0.0f));
    return {r * std::cos(a), y, r * std::sin(a)};
}

void triangle(MeshData& m, vec3 a, vec3 b, vec3 c, vec2 ta, vec2 tb, vec2 tc)
{
    const auto first = static_cast<uint32_t>(m.vertices.size());
    const vec3 across = glm::cross(b - a, c - a), n = glm::dot(across, across) > 0 ? glm::normalize(across) : vec3(0, 1, 0);
    m.vertices.insert(m.vertices.end(), {{a, n, ta}, {b, n, tb}, {c, n, tc}});
    m.indices.insert(m.indices.end(), {first, first + 1, first + 2});
}

MeshData ribbon(const std::vector<vec3>& path, const std::vector<vec3>& sides, const std::vector<float>& widths, float u0, float u1)
{
    MeshData m;
    const size_t n = path.size();
    for (size_t i = 0; i < n; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(n - 1);
        const vec3 along = path[std::min(i + 1, n - 1)] - path[i > 0 ? i - 1 : 0], normal = glm::normalize(glm::cross(sides[i], along));
        if (i + 1 == n && widths[i] <= 0) {
            m.vertices.push_back({path[i], normal, {(u0 + u1) / 2, v}});
            break;
        }
        m.vertices.push_back({path[i] - sides[i] * (widths[i] / 2), normal, {u0, v}});
        m.vertices.push_back({path[i] + sides[i] * (widths[i] / 2), normal, {u1, v}});
    }
    for (uint32_t i = 0; i + 2 < 2 * n; i += 2) {
        if (i + 3 < m.vertices.size()) m.indices.insert(m.indices.end(), {i, i + 1, i + 3, i, i + 3, i + 2});
        else m.indices.insert(m.indices.end(), {i, i + 1, i + 2});
    }
    return m;
}

MeshData folded(const std::vector<vec3>& path, const std::vector<vec3>& sides, const std::vector<float>& widths, float deep, float u0, float u1)
{
    MeshData m;
    const size_t n = path.size();
    const bool pointed = widths.back() <= 0;
    for (size_t i = 0; i < n; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(n - 1);
        const vec3 along = path[std::min(i + 1, n - 1)] - path[i > 0 ? i - 1 : 0], down = glm::normalize(glm::cross(along, sides[i]));
        if (i + 1 == n && pointed) {
            m.vertices.push_back({path[i], {}, {(u0 + u1) / 2, v}});
            break;
        }
        m.vertices.push_back({path[i] - sides[i] * (widths[i] / 2), {}, {u0, v}});
        m.vertices.push_back({path[i] + down * (deep * widths[i]), {}, {(u0 + u1) / 2, v}});
        m.vertices.push_back({path[i] + sides[i] * (widths[i] / 2), {}, {u1, v}});
    }
    for (uint32_t i = 0; i + 1 < n; ++i) {
        const uint32_t a = 3 * i, b = a + 3;
        if (i + 2 == n && pointed) m.indices.insert(m.indices.end(), {a, a + 1, b, a + 1, a + 2, b});
        else m.indices.insert(m.indices.end(), {a, a + 1, b + 1, a, b + 1, b, a + 1, a + 2, b + 2, a + 1, b + 2, b + 1});
    }
    flat_normals(m);
    return m;
}

void flat_normals(MeshData& m)
{
    for (Vertex& v : m.vertices) v.normal = vec3(0);
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        Vertex &a = m.vertices[m.indices[i]], &b = m.vertices[m.indices[i + 1]], &c = m.vertices[m.indices[i + 2]];
        const vec3 across = glm::cross(b.position - a.position, c.position - a.position);
        a.normal += across, b.normal += across, c.normal += across;
    }
    for (Vertex& v : m.vertices) v.normal = glm::dot(v.normal, v.normal) > 0 ? glm::normalize(v.normal) : vec3(0, 1, 0);
}

}   // namespace land
