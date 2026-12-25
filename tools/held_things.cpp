#include "held_things.h"

#include <algorithm>
#include <cmath>

using glm::vec3, glm::ivec3;

float Felt::distance(vec3 at) const
{
    const ivec3 cell = ivec3(glm::floor((at - corner) / kCell));
    if (glm::any(glm::lessThan(cell, ivec3(0))) || glm::any(glm::greaterThanEqual(cell, size))) return kFelt;
    const uint32_t point = closest[static_cast<size_t>((cell.z * size.y + cell.y) * size.x + cell.x)];
    return point == UINT32_MAX ? kFelt : std::min(kFelt, glm::distance(at, points[point]));
}

Felt feel(const ModelData& model, const NodeData& thing)
{
    Felt felt;
    const MeshRange& mesh = model.meshes[thing.mesh];
    vec3 low(1e9f), high(-1e9f);
    for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
        const Primitive& p = model.primitives[mesh.first_primitive + i];
        for (uint32_t t = 0; t < p.index_count; t += 3) {
            const auto corner = [&](uint32_t k) { return model.vertices[p.first_vertex + model.indices[p.first_index + t + k]].position; };
            const vec3 a = corner(0), u = corner(1) - a, v = corner(2) - a;
            // Every five millimetres.
            const int n = std::max(static_cast<int>(std::ceil(std::max({glm::length(u), glm::length(v), glm::distance(u, v)}) / 0.005f)), 1);
            for (int i1 = 0; i1 <= n; ++i1) for (int i2 = 0; i2 <= n - i1; ++i2) {
                const vec3 at = a + u * (static_cast<float>(i1) / static_cast<float>(n)) + v * (static_cast<float>(i2) / static_cast<float>(n));
                felt.points.push_back(at), low = glm::min(low, at), high = glm::max(high, at);
            }
        }
    }
    // Of points that share a millimetre one is enough.
    const auto order = [](vec3 a, vec3 b) { const ivec3 x(a * 500.0f), y(b * 500.0f); return x.x != y.x ? x.x < y.x : x.y != y.y ? x.y < y.y : x.z < y.z; };
    std::ranges::sort(felt.points, order);
    felt.points.erase(std::unique(felt.points.begin(), felt.points.end(), [&](vec3 a, vec3 b) { return !order(a, b) && !order(b, a); }), felt.points.end());
    felt.corner = low - Felt::kFelt;
    felt.size = ivec3(glm::ceil((high - low + 2 * Felt::kFelt) / Felt::kCell));
    const auto cells = static_cast<size_t>(felt.size.x) * static_cast<size_t>(felt.size.y) * static_cast<size_t>(felt.size.z);
    felt.closest.assign(cells, UINT32_MAX);
    std::vector<float> how_far(cells, 1e9f);
    const int reach = static_cast<int>(std::ceil(Felt::kFelt / Felt::kCell));
    for (uint32_t n = 0; n < felt.points.size(); ++n) {
        const ivec3 middle = ivec3(glm::floor((felt.points[n] - felt.corner) / Felt::kCell)), from = glm::max(middle - reach, ivec3(0)), to = glm::min(middle + reach, felt.size - 1);
        for (int z = from.z; z <= to.z; ++z) for (int y = from.y; y <= to.y; ++y) for (int x = from.x; x <= to.x; ++x) {
            const auto cell = static_cast<size_t>((z * felt.size.y + y) * felt.size.x + x);
            const vec3 way = felt.corner + (vec3(x, y, z) + 0.5f) * Felt::kCell - felt.points[n];
            if (const float d = glm::dot(way, way); d < how_far[cell]) how_far[cell] = d, felt.closest[cell] = n;
        }
    }
    return felt;
}

OwnBody own_body(const ModelData& model, uint32_t skin_number, std::span<const uint32_t> arm)
{
    OwnBody body;
    const SkinData& skin = model.skins[skin_number];
    for (const SkinnedPart& part : model.skinned) {
        if (part.skin != skin_number) continue;
        const Primitive& p = model.primitives[part.primitive];
        OwnBody::Part out{.name = model.materials[p.material].name};
        std::vector<uint32_t> number(p.vertex_count, UINT32_MAX);
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            const SkinWeights& w = model.weights[part.first_rest + v];
            bool holds = false;
            for (size_t k = 0; k < 4; ++k) holds = holds || (w.weights[k] > 65535 / 10 && std::ranges::find(arm, skin.joints[w.joints[k]]) != arm.end());
            if (!holds) number[v] = static_cast<uint32_t>(out.corners.size()), out.corners.push_back(part.first_rest + v);
        }
        for (uint32_t t = 0; t < p.index_count; t += 3) {
            const uint32_t a = model.indices[p.first_index + t], b = model.indices[p.first_index + t + 1], c = model.indices[p.first_index + t + 2];
            if (number[a] == UINT32_MAX || number[b] == UINT32_MAX || number[c] == UINT32_MAX) continue;
            const auto at = [&](uint32_t v) { return model.rest[part.first_rest + v].position; };
            // Every centimetre.
            const int n = static_cast<int>(std::ceil(std::max({glm::distance(at(a), at(b)), glm::distance(at(b), at(c)), glm::distance(at(c), at(a))}) / 0.010f));
            for (int i = 0; i <= n; ++i) for (int k = 0; k <= n - i; ++k) {
                if ((i == 0 && k == 0) || i == n || k == n) continue;      // the corners themselves
                out.between.push_back({static_cast<uint16_t>(number[a]), static_cast<uint16_t>(number[b]), static_cast<uint16_t>(number[c]), static_cast<uint16_t>(1000 * i / n), static_cast<uint16_t>(1000 * k / n)});
            }
        }
        if (!out.corners.empty()) body.parts.push_back(std::move(out));
    }
    return body;
}

void closest_to(const ModelData& model, const OwnBody& body, std::span<const JointMatrix> joints, const Felt& felt, const glm::mat4& thing, std::vector<Closest>& out)
{
    const glm::mat4 seen = glm::inverse(thing);
    // The thing is measured in its own coordinates; whoever holds it may be taller than they were made.
    const float size = glm::length(vec3(thing[0]));
    out.assign(body.parts.size(), {});
    std::vector<vec3> corners;
    for (size_t i = 0; i < body.parts.size(); ++i) {
        const OwnBody::Part& part = body.parts[i];
        corners.clear();
        const auto ask = [&](vec3 at) { if (const float d = felt.distance(at) * size; d < out[i].metres) out[i] = {d, at}; };
        for (const uint32_t v : part.corners) corners.push_back(seen * glm::vec4(skin_vertex(model.rest[v], model.weights[v], joints, 1).position, 1)), ask(corners.back());
        for (const auto& [a, b, c, u, v] : part.between) ask(corners[a] + (corners[b] - corners[a]) * (0.001f * u) + (corners[c] - corners[a]) * (0.001f * v));
    }
}
