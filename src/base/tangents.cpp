#include "base/tangents.h"

#include <mikktspace.h>

#include <algorithm>
#include <cmath>
#include <utility>

glm::vec3 usable_tangent(glm::vec3 n, glm::vec3 t)
{
    // Scaled first, so that neither tiny nor huge triangles leave the range
    // of a float when squared.
    const float size = std::max({std::abs(t.x), std::abs(t.y), std::abs(t.z)});
    if (size > 0.0f && std::isfinite(size)) {
        t /= size;
        t -= n * glm::dot(n, t);   // into the surface plane
        const float length = glm::length(t);
        if (length > 1e-6f) return t / length;   // false for NaN
    }
    return glm::normalize(glm::cross(n, std::abs(n.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
}

// book-begin: average
// For each triangle the tangent follows from how position and texture
// coordinate change along two edges; vertices take the average.
void tangents_average(std::span<ModelVertex> vertices, std::span<const uint32_t> indices)
{
    std::vector<glm::vec3> along_u(vertices.size()), along_v(vertices.size());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t ids[3] = {indices[i], indices[i + 1], indices[i + 2]};
        const ModelVertex &a = vertices[ids[0]], &b = vertices[ids[1]], &c = vertices[ids[2]];
        const glm::vec3 e1 = b.position - a.position, e2 = c.position - a.position;
        const float du1 = b.u - a.u, dv1 = b.v - a.v, du2 = c.u - a.u, dv2 = c.v - a.v;
        const float area = du1 * dv2 - du2 * dv1;
        if (area == 0.0f) continue;   // the texture is not stretched over this triangle at all
        const float sign = area > 0.0f ? 1.0f : -1.0f;
        for (uint32_t id : ids) {
            along_u[id] += (e1 * dv2 - e2 * dv1) * sign;
            along_v[id] += (e2 * du1 - e1 * du2) * sign;
        }
    }
    for (size_t i = 0; i < vertices.size(); ++i) {
        const glm::vec3 n = vertices[i].normal;
        const glm::vec3 t = usable_tangent(n, along_u[i]);
        // In glTF images v runs downwards and a normal map's green points up,
        // so the bitangent is against growing v.
        const float w = glm::dot(glm::cross(n, t), along_v[i]) > 0.0f ? -1.0f : 1.0f;
        vertices[i].tangent = glm::vec4(t, w);
    }
}
// book-end: average

namespace {

struct Mesh {
    const std::vector<ModelVertex>& vertices;
    const std::vector<uint32_t>& indices;
    std::vector<uint32_t> triangles;     // those worth looking at, by number
    std::vector<glm::vec4> tangents;     // one per corner of these

    const ModelVertex& corner(int face, int vertex) const
    {
        return vertices[indices[size_t{triangles[static_cast<size_t>(face)]} * 3 + static_cast<size_t>(vertex)]];
    }
};

Mesh& mesh_of(const SMikkTSpaceContext* context)
{
    return *static_cast<Mesh*>(context->m_pUserData);
}

// MikkTSpace's time and its depth of recursion depend on how many corners
// share a position, or nearly do (closer than a float can halve). Counts
// them in cells coarser than that. Returns the sum of the squares, or
// UINT64_MAX if one place alone is too crowded for the stack.
uint64_t cost(const Mesh& mesh)
{
    constexpr uint64_t kMaxCorners = 1024;
    std::vector<uint32_t> corners(mesh.vertices.size());
    glm::vec3 size(0.0f);
    for (uint32_t triangle : mesh.triangles) {
        for (size_t k = 0; k < 3; ++k) {
            const uint32_t id = mesh.indices[size_t{triangle} * 3 + k];
            ++corners[id];
            size = glm::max(size, glm::abs(mesh.vertices[id].position));
        }
    }
    const double cell = std::max({size.x, size.y, size.z, 1e-30f}) / double(1 << 20);
    std::vector<std::pair<uint64_t, uint32_t>> places;
    for (size_t i = 0; i < corners.size(); ++i) {
        if (corners[i] == 0) continue;
        uint64_t key = 0;
        for (int axis = 0; axis < 3; ++axis) {   // each at most 2^21
            key = key << 21 | std::min<uint64_t>(static_cast<uint64_t>(mesh.vertices[i].position[axis] / cell + (1 << 20)), (1 << 21) - 1);
        }
        places.push_back({key, corners[i]});
    }
    std::sort(places.begin(), places.end());
    uint64_t total = 0;
    for (size_t i = 0; i < places.size();) {
        uint64_t here = 0;
        const uint64_t key = places[i].first;
        for (; i < places.size() && places[i].first == key; ++i) here += places[i].second;
        if (here > kMaxCorners) return UINT64_MAX;
        total += here * here;
    }
    return total;
}

// Triangles without an area are kept from MikkTSpace: they have no say, and it
// searches through all others for each of them. None at all if no triangle has
// a texture that is stretched over it.
Mesh mesh_from(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices)
{
    Mesh mesh = {.vertices = vertices, .indices = indices, .triangles = {}, .tangents = {}};
    bool textured = false;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const ModelVertex &a = vertices[indices[i]], &b = vertices[indices[i + 1]], &c = vertices[indices[i + 2]];
        if (a.position == b.position || b.position == c.position || c.position == a.position) continue;
        mesh.triangles.push_back(static_cast<uint32_t>(i / 3));
        textured = textured || (b.u - a.u) * (c.v - a.v) != (c.u - a.u) * (b.v - a.v);
    }
    if (!textured) mesh.triangles.clear();
    return mesh;
}

}   // namespace

uint64_t tangents_steps(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices)
{
    const Mesh mesh = mesh_from(vertices, indices);
    return mesh.triangles.empty() ? 0 : cost(mesh);
}

// book-begin: mikktspace
TangentResult tangents_mikktspace(std::vector<ModelVertex>& vertices, std::vector<uint32_t>& indices, uint64_t& budget)
{
    Mesh mesh = mesh_from(vertices, indices);
    if (mesh.triangles.empty()) return TangentResult::NoTextureCoordinates;
    const uint64_t steps = cost(mesh);
    if (steps > budget) return TangentResult::TooExpensive;
    budget -= steps;

    mesh.tangents.resize(mesh.triangles.size() * 3);
    SMikkTSpaceInterface callbacks = {};
    callbacks.m_getNumFaces = [](const SMikkTSpaceContext* c) { return static_cast<int>(mesh_of(c).triangles.size()); };
    callbacks.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
    callbacks.m_getPosition = [](const SMikkTSpaceContext* c, float out[], int face, int vertex) {
        const ModelVertex& v = mesh_of(c).corner(face, vertex);
        out[0] = v.position.x, out[1] = v.position.y, out[2] = v.position.z;
    };
    callbacks.m_getNormal = [](const SMikkTSpaceContext* c, float out[], int face, int vertex) {
        const ModelVertex& v = mesh_of(c).corner(face, vertex);
        out[0] = v.normal.x, out[1] = v.normal.y, out[2] = v.normal.z;
    };
    callbacks.m_getTexCoord = [](const SMikkTSpaceContext* c, float out[], int face, int vertex) {
        const ModelVertex& v = mesh_of(c).corner(face, vertex);
        out[0] = v.u, out[1] = v.v;
    };
    // Its sign is for images with v running upwards; in glTF v runs down.
    callbacks.m_setTSpaceBasic = [](const SMikkTSpaceContext* c, const float t[], float sign, int face, int vertex) {
        mesh_of(c).tangents[static_cast<size_t>(face) * 3 + static_cast<size_t>(vertex)] = {t[0], t[1], t[2], -sign};
    };
    SMikkTSpaceContext context = {.m_pInterface = &callbacks, .m_pUserData = &mesh};
    if (!genTangSpaceDefault(&context)) return TangentResult::TooExpensive;   // out of memory

    // It answers per corner. Corners that shared a vertex and got the same
    // answer go on sharing it. `next` links the versions of a vertex.
    constexpr uint32_t kNone = UINT32_MAX;
    std::vector<uint32_t> next(vertices.size(), kNone);
    std::vector<bool> has_tangent(vertices.size(), false);
    for (size_t i = 0; i < mesh.tangents.size(); ++i) {
        uint32_t& index = indices[size_t{mesh.triangles[i / 3]} * 3 + i % 3];
        const glm::vec4 tangent(usable_tangent(vertices[index].normal, mesh.tangents[i]), mesh.tangents[i].w);
        if (!has_tangent[index]) {
            has_tangent[index] = true;
            vertices[index].tangent = tangent;
            continue;
        }
        const auto same = [&](uint32_t id) {
            const glm::vec4& t = vertices[id].tangent;
            return t.w == tangent.w && glm::dot(glm::vec3(t), glm::vec3(tangent)) > 0.99999f;   // a quarter of a degree
        };
        uint32_t id = index;
        while (!same(id) && next[id] != kNone) id = next[id];
        if (!same(id)) {
            ModelVertex version = vertices[index];
            version.tangent = tangent;
            next[id] = static_cast<uint32_t>(vertices.size());
            id = next[id];
            vertices.push_back(version);
            next.push_back(kNone);
            has_tangent.push_back(true);
        }
        index = id;
    }
    // Vertices no triangle with an area uses.
    for (size_t i = 0; i < vertices.size(); ++i) {
        if (!has_tangent[i]) vertices[i].tangent = glm::vec4(usable_tangent(vertices[i].normal, glm::vec3(0.0f)), 1.0f);
    }
    return TangentResult::Done;
}
// book-end: mikktspace
