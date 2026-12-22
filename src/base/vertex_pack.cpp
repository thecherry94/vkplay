#include "base/vertex_pack.h"

#include "base/log.h"
#include "base/share_work.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>

namespace {

constexpr float kUvCodes = 65535.0f;

// book-begin: uv-range
// Steps and offset for texture coordinates from `least` to `most`. The step
// is a power of two. That wastes up to one of the 16 bits, but then 0, 1, 0.5
// and every other multiple of the step come out exactly as they went in: tiles
// that met still meet, on every GPU.
void uv_range(float least, float most, float& offset, float& step)
{
    offset = least;
    step = 0.0f;
    if (!(most > least)) return;
    double s = std::exp2(std::floor(std::log2((double(most) - least) / kUvCodes)));
    double o = std::floor(least / s) * s;
    while ((most - o) / s > kUvCodes) {
        s *= 2;
        o = std::floor(least / s) * s;
    }
    offset = static_cast<float>(o);
    step = static_cast<float>(s);
}
// book-end: uv-range

uint32_t uv_code(float value, float offset, float step)
{
    if (step == 0.0f) return 0;
    return static_cast<uint32_t>(std::clamp(std::round((double(value) - offset) / step), 0.0, double(kUvCodes)));
}

// Width and height of the largest texture on a material; 1 if it has none.
glm::vec2 texture_size(const ModelData& data, const MaterialData& m)
{
    glm::vec2 size(1.0f);
    for (int number : {m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_occlusion, m.tex_emissive}) {
        if (number < 0) continue;
        const TextureData& t = data.textures[static_cast<size_t>(number)];
        size = glm::max(size, glm::vec2(t.width, t.height));
    }
    return size;
}

uint32_t pack_pair(glm::ivec2 p)
{
    return (static_cast<uint32_t>(p.x) & 0xffffu) | static_cast<uint32_t>(p.y) << 16;
}

}   // namespace

glm::vec3 octahedral_decode(glm::vec2 p)
{
    glm::vec3 n(p, 1.0f - std::abs(p.x) - std::abs(p.y));
    if (n.z < 0.0f) {
        n = {(1.0f - std::abs(n.y)) * (n.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(n.x)) * (n.y >= 0.0f ? 1.0f : -1.0f), n.z};
    }
    return glm::normalize(n);
}

// book-begin: octahedral-nearest
glm::ivec2 octahedral_nearest(glm::vec3 n, glm::ivec2 most)
{
    glm::vec2 p = glm::vec2(n) / (std::abs(n.x) + std::abs(n.y) + std::abs(n.z));
    if (n.z < 0.0f) {
        p = {(1.0f - std::abs(p.y)) * (p.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(p.x)) * (p.y >= 0.0f ? 1.0f : -1.0f)};
    }
    // The steps are not equally long in all directions, so the nearest pair
    // of numbers is not always the nearest direction.
    const glm::ivec2 low(glm::floor(p * glm::vec2(most)));
    glm::ivec2 best = {};
    float least = 1e30f;
    for (int i = 0; i < 4; ++i) {
        const glm::ivec2 candidate = glm::clamp(low + glm::ivec2(i & 1, i >> 1), -most, most);
        const glm::vec3 off = octahedral_decode(glm::vec2(candidate) / glm::vec2(most)) - n;
        if (const float distance = glm::dot(off, off); distance < least) {
            least = distance;
            best = candidate;
        }
    }
    return best;
}
// book-end: octahedral-nearest

void pack_directions(const ModelVertex& v, uint32_t* to)
{
    to[0] = pack_pair(octahedral_nearest(v.normal, {32767, 32767}));
    // The side of the bitangent takes one bit from the tangent.
    const glm::ivec2 t = octahedral_nearest(glm::vec3(v.tangent), {32767, 16383});
    to[1] = pack_pair({t.x, t.y * 2 + (v.tangent.w < 0.0f ? 1 : 0)});
}

bool vertices_pack(const ModelData& data, PackedVertices& out)
{
    out = {};
    // Places first, then contents.
    uint64_t words = uint64_t(data.vertices.size()) * kPositionWords;
    for (const Primitive& p : data.primitives) {
        PackedPart part;
        glm::vec2 least(0.0f), most(0.0f);
        for (uint32_t i = 0; i < p.vertex_count; ++i) {
            const ModelVertex& v = data.vertices[p.first_vertex + i];
            const glm::vec2 uv(v.u, v.v);
            least = i == 0 ? uv : glm::min(least, uv);
            most = i == 0 ? uv : glm::max(most, uv);
        }
        uv_range(least.x, most.x, part.uv_offset.x, part.uv_step.x);
        uv_range(least.y, most.y, part.uv_offset.y, part.uv_step.y);
        const glm::vec2 error = part.uv_step * 0.5f * texture_size(data, data.materials[p.material]);
        part.wide_uv = std::max(error.x, error.y) > kMaxUvError;
        if (part.wide_uv) part.uv_offset = part.uv_step = glm::vec2(0.0f);
        part.first_attribute = static_cast<uint32_t>(words);
        words += uint64_t(p.vertex_count) * part.attribute_words();
        if (words > UINT32_MAX) {
            log_error("the model has more vertices than can be addressed");
            return false;
        }
        out.parts.push_back(part);
    }

    // book-begin: pack
    out.words.resize(static_cast<size_t>(words));
    for (size_t i = 0; i < data.vertices.size(); ++i) {
        std::memcpy(&out.words[i * kPositionWords], &data.vertices[i].position, kPositionBytes);
    }
    share_work(static_cast<uint32_t>(data.primitives.size()), work_threads(), [&](uint32_t k) {
        const Primitive& p = data.primitives[k];
        const PackedPart& part = out.parts[k];
        uint32_t* to = out.words.data() + part.first_attribute;
        for (uint32_t i = 0; i < p.vertex_count; ++i, to += part.attribute_words()) {
            const ModelVertex& v = data.vertices[p.first_vertex + i];
            pack_directions(v, to);
            if (part.wide_uv) {
                to[2] = std::bit_cast<uint32_t>(v.u);
                to[3] = std::bit_cast<uint32_t>(v.v);
            } else {
                to[2] = uv_code(v.u, part.uv_offset.x, part.uv_step.x) | uv_code(v.v, part.uv_offset.y, part.uv_step.y) << 16;
            }
        }
    });
    // book-end: pack
    return true;
}

ModelVertex vertex_unpack(const PackedVertices& packed, const Primitive& primitive, const PackedPart& part, uint32_t number)
{
    ModelVertex v = {};
    std::memcpy(&v.position, &packed.words[size_t(primitive.first_vertex + number) * kPositionWords], kPositionBytes);
    const uint32_t* words = &packed.words[part.first_attribute + size_t(number) * part.attribute_words()];
    const auto low = [](uint32_t w) { return static_cast<float>(static_cast<int16_t>(w & 0xffff)); };
    v.normal = octahedral_decode({low(words[0]) / 32767.0f, static_cast<float>(static_cast<int32_t>(words[0]) >> 16) / 32767.0f});
    v.tangent = glm::vec4(octahedral_decode({low(words[1]) / 32767.0f, static_cast<float>(static_cast<int32_t>(words[1]) >> 17) / 16383.0f}),
                          words[1] & 0x10000 ? -1.0f : 1.0f);
    if (part.wide_uv) {
        v.u = std::bit_cast<float>(words[2]);
        v.v = std::bit_cast<float>(words[3]);
    } else {
        v.u = part.uv_offset.x + part.uv_step.x * static_cast<float>(words[2] & 0xffff);
        v.v = part.uv_offset.y + part.uv_step.y * static_cast<float>(words[2] >> 16);
    }
    return v;
}

// book-begin: problem
// All sums in 64 bits: a damaged number must not wrap around into something
// that looks right.
std::string vertices_problem(const ModelData& data, const PackedVertices& packed)
{
    if (packed.parts.size() != data.primitives.size()) return "a part of a mesh has no vertices packed";
    const uint64_t position_end = uint64_t(data.vertices.size()) * kPositionWords;
    if (position_end > packed.words.size()) return "positions outside the buffer";
    uint64_t free = position_end;        // attributes may not overlap what comes before them
    for (size_t k = 0; k < packed.parts.size(); ++k) {
        const Primitive& p = data.primitives[k];
        const PackedPart& part = packed.parts[k];
        const auto bad = [&](const char* what) { return std::format("part {}: {}", k, what); };
        if (uint64_t(p.first_vertex) + p.vertex_count > data.vertices.size()) return bad("positions outside the buffer");
        if (part.first_attribute < free) return bad("attributes overlap others");
        free = part.first_attribute + uint64_t(p.vertex_count) * part.attribute_words();
        if (free > packed.words.size()) return bad("attributes outside the buffer");
        if (uint64_t(p.first_index) + p.index_count > data.indices.size()) return bad("indices outside the buffer");
        for (uint32_t i = 0; i < p.index_count; ++i) {
            if (data.indices[p.first_index + i] >= p.vertex_count) return bad("an index above the number of vertices");
        }
    }
    return {};
}
// book-end: problem
