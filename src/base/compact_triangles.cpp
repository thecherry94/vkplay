#include "base/compact_triangles.h"

#include "base/light_list.h"
#include "base/log.h"
#include "base/model.h"
#include "base/share_work.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>

namespace {

constexpr float kNoDensity = -100.0f;   // no usable area: always the finest level

glm::vec3 direction_or(glm::vec3 v, glm::vec3 fallback)
{
    const float length = glm::length(v);
    return length > 0.0f && std::isfinite(length) ? v / length : fallback;
}

// The sphere on an octahedron, unfolded to the square -1 .. 1.
glm::vec2 fold(glm::vec3 d)
{
    d = direction_or(d, glm::vec3(0, 0, 1));
    d /= std::abs(d.x) + std::abs(d.y) + std::abs(d.z);
    if (d.z >= 0.0f) return {d.x, d.y};
    return {(1.0f - std::abs(d.y)) * (d.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(d.x)) * (d.y >= 0.0f ? 1.0f : -1.0f)};
}

// Whole numbers around `middle`, so that 0 is stored exactly.
uint32_t store(float x, int middle)
{
    return static_cast<uint32_t>(middle + static_cast<int>(std::lround(std::clamp(x, -1.0f, 1.0f) * static_cast<float>(middle - 1))));
}

glm::uvec4 bits(glm::vec3 v, uint32_t w)
{
    return {std::bit_cast<uint32_t>(v.x), std::bit_cast<uint32_t>(v.y), std::bit_cast<uint32_t>(v.z), w};
}

}   // namespace

uint32_t pack_normal(glm::vec3 direction)
{
    const glm::vec2 e = fold(direction);
    return store(e.x, 32768) | store(e.y, 32768) << 16;
}

uint32_t pack_tangent(glm::vec3 direction, float side)
{
    const glm::vec2 e = fold(direction);
    return store(e.x, 32768) | store(e.y, 16384) << 16 | (side < 0.0f ? 1u << 31 : 0u);
}

uint32_t pack_texture_side(uint32_t width, uint32_t height)
{
    const float side = 0.5f * std::log2(std::max(static_cast<float>(width) * static_cast<float>(height), 1.0f));
    return static_cast<uint32_t>(std::clamp(std::lround(side * 16.0f), 0l, 255l));
}

uint32_t pack_texture_sizes(const ModelData& data, const MaterialData& m)
{
    uint32_t packed = 0;
    const std::array textures = {m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_emissive};
    for (size_t i = 0; i < textures.size(); ++i) {
        if (textures[i] < 0) continue;
        const TextureData& t = data.textures[static_cast<size_t>(textures[i])];
        packed |= pack_texture_side(std::max(t.width >> t.coarse, 1u), std::max(t.height >> t.coarse, 1u)) << (8 * i);
    }
    return packed;
}

// book-begin: compact
namespace {

uint64_t placed_triangles(const ModelData& data)
{
    uint64_t in_all = 0;
    for (const Instance& instance : data.instances) in_all += instance.reserved ? 0 : data.primitives[instance.primitive].index_count / 3;
    return in_all;
}

// Which objects have triangles of their own that lie in the world.
struct Sharing {
    size_t still;                           // so many objects never move
    ShareTriangles share;
    std::vector<uint32_t> placed;           // how often each primitive stands somewhere

    Sharing(const ModelData& data, ShareTriangles wanted)
        : still(data.instances.size() - std::min<size_t>(size_t{data.moving_instances} + data.swaying_instances, data.instances.size())), share(wanted), placed(data.primitives.size())
    {
        if (share == ShareTriangles::IfFew) share = placed_triangles(data) > kMostInTheWorld ? ShareTriangles::Repeated : ShareTriangles::Never;
        for (size_t n = 0; n < still; ++n) placed[data.instances[n].primitive] += !data.instances[n].reserved;
    }
    bool in_the_world(const ModelData& data, size_t n) const
    {
        // Whatever may come has its triangles once, wherever it will stand.
        return n < still && !data.instances[n].reserved && (share == ShareTriangles::Never || (share == ShareTriangles::Repeated && placed[data.instances[n].primitive] == 1));
    }
};

}   // namespace

bool compact_triangles(const ModelData& data, CompactTriangles& out, ShareTriangles share, uint32_t mistake)
{
    out = {};
    const std::vector<uint32_t> flags = motion_flags(data);
    const auto bends = [&](size_t n) { return (flags[n] & kInstanceBends) != 0 && mistake != kBreakUnbent; };
    const Sharing sharing(data, share);
    const auto in_the_world = [&](size_t n) { return sharing.in_the_world(data, n); };
    // Where the triangles of each begin, and whether they are to be written: those that
    // are kept once are written for the first object that has them.
    constexpr uint64_t kNowhere = UINT64_MAX;
    std::vector<uint64_t> kept(data.primitives.size(), kNowhere);
    std::vector<bool> writes(data.instances.size());
    uint64_t count = 0;
    for (size_t n = 0; n < data.instances.size(); ++n) {
        out.placed = out.placed || !in_the_world(n);
        if (bends(n)) {
            out.first.push_back(kNoEntries);
            out.bent = true;
            continue;
        }
        const uint32_t primitive = data.instances[n].primitive;
        uint64_t own = kNowhere, &once = in_the_world(n) ? own : kept[primitive];
        writes[n] = once == kNowhere;
        if (writes[n]) {
            once = count;
            count += data.primitives[primitive].index_count / 3;
        }
        out.first.push_back(static_cast<uint32_t>(once));
    }
    if (count > kMaxCompactTriangles) {
        log_warn("{} triangles are too many to keep each in one piece (at most {})", count, kMaxCompactTriangles);
        out = {};
        return false;
    }
    out.triangles.resize(static_cast<size_t>(std::max<uint64_t>(count, 1)));
    // Each object knows where its own begin, so the cores can share the work.
    share_work(static_cast<uint32_t>(data.instances.size()), work_threads(), [&](uint32_t n) {
        if (!writes[n]) return;
        const Instance& instance = data.instances[n];
        const Primitive& p = data.primitives[instance.primitive];
        const uint32_t kind = in_the_world(n) ? 0u : 1u;
        const glm::mat4 world = kind != 0 ? glm::mat4(1.0f) : instance.world;
        const glm::mat3 linear(world);
        const bool mirrored = glm::determinant(linear) < 0.0f;
        // As in gpu_instance: exists for flattened objects too.
        const float sign = mirrored ? -1.0f : 1.0f;
        const glm::mat3 normal(glm::cross(linear[1], linear[2]) * sign, glm::cross(linear[2], linear[0]) * sign,
                               glm::cross(linear[0], linear[1]) * sign);
        for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
            glm::vec3 at[3];
            glm::vec2 uv[3];
            uint32_t normals[3], tangents[3];
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + i + k]];
                at[k] = world * glm::vec4(v.position, 1.0f);
                uv[k] = {v.u, v.v};
                normals[k] = pack_normal(normal * v.normal);
                // The shader finds the bitangent from the turned directions,
                // and a mirror turns a cross product around.
                tangents[k] = pack_tangent(linear * glm::vec3(v.tangent), v.tangent.w * sign);
            }
            const glm::vec3 edge1 = at[1] - at[0], edge2 = at[2] - at[0];
            const glm::vec2 a = uv[1] - uv[0], b = uv[2] - uv[0];
            const float area = glm::length(glm::cross(edge1, edge2)), uv_area = std::abs(a.x * b.y - a.y * b.x);
            const float density = area > 0.0f && uv_area > 0.0f ? 0.5f * std::log2(uv_area / area) : kNoDensity;
            out.triangles[out.first[n] + i / 3] = {
                .uv01 = {std::bit_cast<uint32_t>(uv[0].x), std::bit_cast<uint32_t>(uv[0].y), std::bit_cast<uint32_t>(uv[1].x),
                         std::bit_cast<uint32_t>(uv[1].y)},
                .uv2_density_material = bits({uv[2], std::isfinite(density) ? density : kNoDensity}, p.material),
                .corner_n0 = bits(at[0], normals[0]),
                .edge1_n1 = bits(edge1, normals[1]),
                .edge2_n2 = bits(edge2, normals[2]),
                .tangents = {tangents[0], tangents[1], tangents[2], kind},
            };
        }
    });
    return true;
}
// book-end: compact

std::string compact_triangles_problem(const ModelData& data, const CompactTriangles& compact)
{
    if (compact.first.size() != data.instances.size()) return std::format("it is made for {} objects, not for {}", compact.first.size(), data.instances.size());
    const std::vector<uint32_t> flags = motion_flags(data);
    for (size_t n = 0; n < compact.first.size(); ++n) {
        const uint32_t first = compact.first[n];
        const bool bends = (flags[n] & kInstanceBends) != 0;
        if (first == kNoEntries) {
            if (!bends) return std::format("object {} rests and has no triangles", n);
            if (!compact.bent) return std::format("object {} bends, and nobody says so", n);
            continue;
        }
        // By mistake 165 nothing seems to bend.
        if (bends && compact.bent) return std::format("object {} bends and has triangles", n);
        const uint64_t end = uint64_t{first} + data.primitives[data.instances[n].primitive].index_count / 3;
        if (end > compact.triangles.size()) return std::format("the triangles of object {} lie outside", n);
    }
    return {};
}

// book-begin: table-answer
TableAnswer compact_answer(const TableQuestion& q)
{
    if (q.share == ShareTriangles::Nowhere) return TableAnswer::NotWanted;
    if (q.share != ShareTriangles::IfFew) return TableAnswer::Yes;                    // somebody insists
    // One after the other, since a sum of them could begin again at 0.
    uint64_t left = q.card;
    for (const uint64_t needs : {q.table, q.others, kRoomForPictures, kRoomForOthers}) {
        if (needs > left) return TableAnswer::NoRoom;
        left -= needs;
    }
    return TableAnswer::Yes;
}
// book-end: table-answer

TableQuestion compact_question(const ModelData& data, ShareTriangles share, uint64_t card)
{
    TableQuestion q = {.share = share, .card = card};
    // As compact_triangles will count them.
    const std::vector<uint32_t> flags = motion_flags(data);
    const Sharing sharing(data, share);
    std::vector<bool> kept(data.primitives.size());
    uint64_t count = 0, glowing = 0;
    for (size_t n = 0; n < data.instances.size(); ++n) {
        const uint32_t primitive = data.instances[n].primitive;
        const Primitive& p = data.primitives[primitive];
        if (light_glows(data.materials[p.material])) glowing += p.index_count / 3;
        if ((flags[n] & kInstanceBends) != 0) continue;
        if (!sharing.in_the_world(data, n)) {
            if (kept[primitive]) continue;
            kept[primitive] = true;
        }
        count += p.index_count / 3;
    }
    q.table = std::max<uint64_t>(count, 1) * sizeof(CompactTriangle);
    // About what log_sizes in opening.cpp finds afterwards, rather too much than too little.
    constexpr uint64_t kVertex = 28, kIndex = 4, kStructure = 64, kObject = 850, kLamp = 460;
    q.others = data.vertices.size() * kVertex + data.indices.size() * kIndex + data.indices.size() / 3 * kStructure + data.instances.size() * kObject + glowing * kLamp;
    for (const TextureData& texture : data.textures) q.others += std::max(texture.baked.bytes.size(), texture.rgba.size());
    return q;
}

bool compact_will_be_placed(const ModelData& data, ShareTriangles share)
{
    const Sharing sharing(data, share);
    for (size_t n = 0; n < data.instances.size(); ++n) {
        if (!sharing.in_the_world(data, n)) return true;
    }
    return false;
}
