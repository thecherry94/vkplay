#include "base/opacity.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <string>
#include <unordered_map>

namespace {

constexpr float kTexelsPerPiece = 8.0f;       // area; finer pieces would only follow the blur between texels
constexpr float kMargin = 1.0f / 255.0f;      // the hardware filters with few bits

// How many texels of a rectangle are certainly solid, or certainly holes,
// with four reads: sums over everything to the left and above.
struct Picture {
    uint32_t width = 1, height = 1;
    SamplerDesc::Wrap u = SamplerDesc::Wrap::Repeat, v = SamplerDesc::Wrap::Repeat;
    std::vector<uint32_t> solid, holes;       // (width + 1) x (height + 1)
};

Picture picture_of(const ModelData& data, const MaterialData& material)
{
    Picture p;
    const TextureData* texture = material.tex_base_color < 0 ? nullptr : &data.textures[static_cast<size_t>(material.tex_base_color)];
    if (texture) {
        p.width = texture->width;
        p.height = texture->height;
        p.u = texture->sampler.u;
        p.v = texture->sampler.v;
    }
    // The very texels the shader will read, with what compression did to them.
    const std::vector<uint8_t> unpacked = texture && !texture->baked.levels.empty() ? texture_decode(texture->baked, 0) : std::vector<uint8_t>{};
    const std::vector<uint8_t>& rgba = unpacked.empty() && texture ? texture->rgba : unpacked;
    const size_t stride = size_t{p.width} + 1;
    p.solid.resize(stride * (size_t{p.height} + 1));
    p.holes.resize(p.solid.size());
    for (size_t y = 0; y < p.height; ++y) {
        for (size_t x = 0; x < p.width; ++x) {
            const float alpha = texture ? static_cast<float>(rgba[4 * (y * p.width + x) + 3]) / 255.0f : 1.0f;
            const size_t to = (y + 1) * stride + x + 1;
            const auto add = [&](std::vector<uint32_t>& sum, bool counts) {
                sum[to] = sum[to - 1] + sum[to - stride] - sum[to - stride - 1] + (counts ? 1u : 0u);
            };
            add(p.solid, material.base_color.a * (alpha - kMargin) >= material.alpha_cutoff || (alpha == 1.0f && material.base_color.a >= material.alpha_cutoff));
            add(p.holes, material.base_color.a * (alpha + kMargin) < material.alpha_cutoff);
        }
    }
    return p;
}

// The columns (or rows) of the picture that from .. to lead to; two pieces
// where the picture starts again. More than needed is allowed, less is not.
struct Span {
    uint32_t first = 0, end = 0;
};
std::array<Span, 2> spans(int64_t from, int64_t to, uint32_t size, SamplerDesc::Wrap wrap)
{
    const int64_t n = size;
    if (wrap == SamplerDesc::Wrap::Clamp) {
        return {Span{static_cast<uint32_t>(std::clamp<int64_t>(from, 0, n - 1)), static_cast<uint32_t>(std::clamp<int64_t>(to, 0, n - 1) + 1)}, Span{}};
    }
    const auto tile = [n](int64_t x) { return x >= 0 ? x / n : -((-x + n - 1) / n); };
    if (to - from + 1 >= n) return {Span{0, size}, Span{}};
    const int64_t first_tile = tile(from), last_tile = tile(to);
    uint32_t a = static_cast<uint32_t>(from - first_tile * n), b = static_cast<uint32_t>(to - last_tile * n);
    if (wrap == SamplerDesc::Wrap::Mirror) {
        if (first_tile != last_tile) return {Span{0, size}, Span{}};
        if (first_tile % 2 != 0) {
            a = size - 1 - a;
            b = size - 1 - b;
            std::swap(a, b);
        }
        return {Span{a, b + 1}, Span{}};
    }
    if (first_tile == last_tile) return {Span{a, b + 1}, Span{}};
    return {Span{a, size}, Span{0, b + 1}};
}

// book-begin: classify
// The state of everything between two corners of a rectangle in texels.
uint32_t state_of(const Picture& p, glm::vec2 lo, glm::vec2 hi)
{
    if (!(lo.x > -1e6f && lo.y > -1e6f && hi.x < 1e6f && hi.y < 1e6f)) return kAskSolid;
    // Filtering blends the four texels around a point, whose centres lie at
    // halves; and coordinates are never quite exact.
    const auto first = [](float x) { return static_cast<int64_t>(std::floor(x - 0.52f - std::abs(x) * 1e-6f)); };
    const auto last = [](float x) { return static_cast<int64_t>(std::floor(x - 0.48f + std::abs(x) * 1e-6f)) + 1; };
    uint64_t texels = 0, solid = 0, holes = 0;
    const size_t stride = size_t{p.width} + 1;
    for (const Span& x : spans(first(lo.x), last(hi.x), p.width, p.u)) {
        for (const Span& y : spans(first(lo.y), last(hi.y), p.height, p.v)) {
            const auto count = [&](const std::vector<uint32_t>& sum) {
                return sum[y.end * stride + x.end] - sum[y.first * stride + x.end] - sum[y.end * stride + x.first] + sum[y.first * stride + x.first];
            };
            texels += uint64_t{x.end - x.first} * (y.end - y.first);
            solid += count(p.solid);
            holes += count(p.holes);
        }
    }
    return solid == texels ? kSolid : holes == texels ? kHole : kAskSolid;
}
// book-end: classify

uint32_t level_for(const std::array<glm::vec2, 3>& at, uint32_t max_level)
{
    const glm::vec2 a = at[1] - at[0], b = at[2] - at[0];
    const float area = 0.5f * std::abs(a.x * b.y - a.y * b.x);
    uint32_t level = 0;
    while (level < max_level && area > kTexelsPerPiece * static_cast<float>(1u << (2 * level))) ++level;
    return level;
}

// The states of all pieces, two bits each. Returns how many are known.
uint32_t fill(const Picture& picture, const std::array<glm::vec2, 3>& at, uint32_t level, std::string& bytes)
{
    const uint32_t n = 1u << level;
    bytes.assign((size_t{n} * n * 2 + 7) / 8, '\0');
    uint32_t known = 0;
    for (uint32_t i = 0; i < n; ++i) {
        for (uint32_t j = 0; i + j < n; ++j) {
            // One piece the same way up as the whole, and one upside down.
            for (uint32_t turned = 0; turned < (i + j + 1 < n ? 2u : 1u); ++turned) {
                const auto point = [&](float u, float v) { return at[0] + (at[1] - at[0]) * (u / static_cast<float>(n)) + (at[2] - at[0]) * (v / static_cast<float>(n)); };
                const float u = static_cast<float>(i), v = static_cast<float>(j);
                const std::array<glm::vec2, 3> c = turned ? std::array{point(u + 1, v), point(u, v + 1), point(u + 1, v + 1)}
                                                          : std::array{point(u, v), point(u + 1, v), point(u, v + 1)};
                const uint32_t state = state_of(picture, glm::min(c[0], glm::min(c[1], c[2])), glm::max(c[0], glm::max(c[1], c[2])));
                const float inside = turned ? 2.0f / 3.0f : 1.0f / 3.0f;
                const uint32_t number = opacity_piece((u + inside) / static_cast<float>(n), (v + inside) / static_cast<float>(n), level);
                bytes[number / 4] = static_cast<char>(static_cast<uint8_t>(bytes[number / 4]) | state << (2 * (number % 4)));
                known += state <= kSolid;
            }
        }
    }
    return known;
}

void count_usage(std::vector<VkMicromapUsageEXT>& usage, uint32_t level)
{
    for (VkMicromapUsageEXT& u : usage) {
        if (u.subdivisionLevel == level) {
            ++u.count;
            return;
        }
    }
    usage.push_back({1, level, VK_OPACITY_MICROMAP_FORMAT_4_STATE_EXT});
}

bool same_usage(const std::vector<VkMicromapUsageEXT>& a, const std::vector<VkMicromapUsageEXT>& b)
{
    return std::is_permutation(a.begin(), a.end(), b.begin(), b.end(), [](const VkMicromapUsageEXT& x, const VkMicromapUsageEXT& y) {
        return x.count == y.count && x.subdivisionLevel == y.subdivisionLevel && x.format == y.format;
    });
}

}   // namespace

// book-begin: piece-order
// Vulkan's reference code (appendix VK_EXT_opacity_micromap): a curve that
// visits the small triangles so that neighbours in it are neighbours in the
// triangle.
uint32_t opacity_piece(float u, float v, uint32_t level)
{
    const uint32_t n = 1u << level;
    const float fu = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(n), fv = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(n);
    uint32_t iu = static_cast<uint32_t>(fu), iv = static_cast<uint32_t>(fv);
    const float uf = fu - static_cast<float>(iu), vf = fv - static_cast<float>(iv);
    iu = std::min(iu, n - 1);
    iv = std::min(iv, n - 1);
    const uint32_t iuv = iu + iv;
    if (iuv >= n) iu -= iuv - n + 1;
    uint32_t iw = ~(iu + iv);
    if (uf + vf >= 1.0f && iuv < n - 1) --iw;

    const uint32_t b0 = ~(iu ^ iw) & (n - 1), t = (iu ^ iv) & b0;
    uint32_t f = t;
    for (const uint32_t shift : {1u, 2u, 4u, 8u}) f ^= f >> shift;
    const uint32_t b1 = ((f ^ iu) & ~b0) | t;
    uint32_t number = 0;
    for (uint32_t bit = 0; bit < level; ++bit) number |= (b0 >> bit & 1) << (2 * bit) | (b1 >> bit & 1) << (2 * bit + 1);
    return number;
}
// book-end: piece-order

uint32_t opacity_state(const OpacityMaps& maps, uint32_t index_of_triangle, float u, float v)
{
    const int32_t index = maps.indices[index_of_triangle];
    if (index < 0) return static_cast<uint32_t>(-1 - index);   // -1 hole, -2 solid, -3 and -4 ask
    const VkMicromapTriangleEXT& map = maps.maps[static_cast<size_t>(index)];
    const uint32_t number = opacity_piece(u, v, map.subdivisionLevel);
    return maps.data[map.dataOffset + number / 4] >> (2 * (number % 4)) & 3u;
}

OpacityMaps opacity_maps(const ModelData& data, uint32_t max_level)
{
    max_level = std::min(max_level, kMaxOpacityLevel);
    OpacityMaps out;
    out.parts.resize(data.primitives.size());
    std::map<uint32_t, Picture> pictures;                    // by material
    std::unordered_map<std::string, int32_t> kept;           // equal maps are stored once
    for (size_t n = 0; n < data.primitives.size(); ++n) {
        const Primitive& p = data.primitives[n];
        const MaterialData& material = data.materials[p.material];
        if (!material.alpha_mask) continue;
        if (!pictures.contains(p.material)) pictures[p.material] = picture_of(data, material);
        const Picture& picture = pictures[p.material];
        OpacityPart& part = out.parts[n];
        part.first = static_cast<uint32_t>(out.indices.size());
        part.count = p.index_count / 3;
        for (uint32_t i = 0; i < part.count; ++i) {
            std::array<glm::vec2, 3> at;                     // in texels
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]];
                at[k] = glm::vec2(v.u, v.v) * glm::vec2(picture.width, picture.height);
            }
            const uint32_t level = level_for(at, max_level), pieces = 1u << (2 * level);
            std::string bytes;
            const uint32_t known = fill(picture, at, level, bytes);
            out.known += static_cast<double>(known) / pieces;
            ++out.triangles;

            // All alike: no map, just the word for it.
            const uint32_t state = static_cast<uint8_t>(bytes[0]) & 3u;
            bool alike = true;
            for (uint32_t k = 1; k < pieces && alike; ++k) alike = (static_cast<uint8_t>(bytes[k / 4]) >> (2 * (k % 4)) & 3u) == state;
            if (alike) {
                out.indices.push_back(-1 - static_cast<int32_t>(state));
                continue;
            }
            const auto [entry, added] = kept.try_emplace(static_cast<char>(level) + bytes, static_cast<int32_t>(out.maps.size()));
            if (added) {
                out.maps.push_back({static_cast<uint32_t>(out.data.size()), static_cast<uint16_t>(level),
                                    static_cast<uint16_t>(VK_OPACITY_MICROMAP_FORMAT_4_STATE_EXT)});
                out.data.insert(out.data.end(), bytes.begin(), bytes.end());
                count_usage(out.usage, level);
            }
            count_usage(part.usage, level);
            out.indices.push_back(entry->second);
        }
    }
    if (out.triangles > 0) out.known /= static_cast<double>(out.triangles);
    return out;
}

// book-begin: opacity-problems
std::string opacity_problem(const ModelData& data, const OpacityMaps& maps, uint32_t max_level)
{
    if (maps.parts.size() != data.primitives.size()) return "opacity maps of another model";
    std::vector<VkMicromapUsageEXT> usage;
    for (const VkMicromapTriangleEXT& map : maps.maps) {
        if (map.format != VK_OPACITY_MICROMAP_FORMAT_4_STATE_EXT) return "an opacity map in a wrong format";
        if (map.subdivisionLevel > std::min(max_level, kMaxOpacityLevel)) return "an opacity map finer than the GPU can read";
        const uint64_t bytes = ((uint64_t{1} << (2 * map.subdivisionLevel)) * 2 + 7) / 8;
        if (map.dataOffset + bytes > maps.data.size()) return "an opacity map outside the data";
        count_usage(usage, map.subdivisionLevel);
    }
    if (!same_usage(usage, maps.usage)) return "opacity maps are counted wrongly";
    for (size_t n = 0; n < maps.parts.size(); ++n) {
        const OpacityPart& part = maps.parts[n];
        const Primitive& p = data.primitives[n];
        if (part.count != (data.materials[p.material].alpha_mask ? p.index_count / 3 : 0)) return std::format("part {}: not one opacity index per triangle", n);
        if (uint64_t{part.first} + part.count > maps.indices.size()) return std::format("part {}: opacity indices outside the list", n);
        usage.clear();
        for (uint32_t i = part.first; i < part.first + part.count; ++i) {
            const int32_t index = maps.indices[i];
            if (index < VK_OPACITY_MICROMAP_SPECIAL_INDEX_FULLY_UNKNOWN_OPAQUE_EXT || index >= static_cast<int64_t>(maps.maps.size())) {
                return std::format("part {}: an opacity index that leads nowhere", n);
            }
            if (index >= 0) count_usage(usage, maps.maps[static_cast<size_t>(index)].subdivisionLevel);
        }
        if (!same_usage(usage, part.usage)) return std::format("part {}: opacity maps are counted wrongly", n);
    }
    return {};
}
// book-end: opacity-problems

void accel_attach_opacity(const AccelPlan& plan, const OpacityMaps& maps, VkDeviceAddress indices, VkMicromapEXT micromap,
                          std::vector<AccelBlas>& blas)
{
    for (size_t m = 0; m < plan.meshes.size(); ++m) {
        const std::vector<AccelPart>& parts = plan.meshes[m].parts;
        blas[m].opacity.assign(parts.size(), {});            // never grows afterwards: Vulkan is given pointers to it
        for (size_t g = 0; g < parts.size(); ++g) {
            const OpacityPart& part = maps.parts[parts[g].primitive];
            if (parts[g].opaque || part.count == 0 || plan.meshes[m].bends) continue;
            blas[m].opacity[g] = {
                .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_TRIANGLES_OPACITY_MICROMAP_EXT,
                .indexType = VK_INDEX_TYPE_UINT32,
                .indexBuffer = {.deviceAddress = indices + part.first * sizeof(int32_t)},
                .indexStride = sizeof(int32_t),
                .usageCountsCount = static_cast<uint32_t>(part.usage.size()),
                .pUsageCounts = part.usage.data(),
                .micromap = micromap,
            };
            blas[m].geometries[g].geometry.triangles.pNext = &blas[m].opacity[g];
        }
    }
}

std::string accel_opacity_problem(const AccelPlan& plan, const OpacityMaps& maps, AccelMemory indices, VkMicromapEXT micromap,
                                  const std::vector<AccelBlas>& blas)
{
    if (blas.size() != plan.meshes.size()) return "structures are missing";
    if (indices.address == 0 || indices.address % sizeof(int32_t) != 0) return "the opacity indices' address is empty or misaligned";
    for (size_t m = 0; m < blas.size(); ++m) {
        for (size_t g = 0; g < blas[m].geometries.size(); ++g) {
            const AccelPart& part = plan.meshes[m].parts[g];
            const void* next = blas[m].geometries[g].geometry.triangles.pNext;
            const auto bad = [&](const char* what) { return std::format("mesh {} part {}: {}", m, g, what); };
            if (part.opaque || part.pane || part.clear || plan.meshes[m].bends) {
                if (next) return bad("opacity maps on a solid part, on a pane, or on one that bends");
                continue;
            }
            if (next != &blas[m].opacity[g]) return bad("the opacity maps are not attached");
            const VkAccelerationStructureTrianglesOpacityMicromapEXT& o = blas[m].opacity[g];
            const OpacityPart& expected = maps.parts[part.primitive];
            if (o.micromap != micromap || micromap == VK_NULL_HANDLE) return bad("a wrong micromap");
            if (o.indexType != VK_INDEX_TYPE_UINT32 || o.indexStride != sizeof(int32_t) || o.baseTriangle != 0) return bad("wrong opacity indices");
            if (o.indexBuffer.deviceAddress != indices.address + expected.first * sizeof(int32_t)) return bad("opacity indices of another part");
            if (blas[m].ranges[g].primitiveCount != expected.count) return bad("not one opacity index per triangle");
            if (o.indexBuffer.deviceAddress + uint64_t{expected.count} * sizeof(int32_t) > indices.address + indices.size) return bad("opacity indices outside the buffer");
            if (o.pUsageCounts != expected.usage.data() || o.usageCountsCount != expected.usage.size()) return bad("opacity maps are counted wrongly");
        }
    }
    return {};
}
