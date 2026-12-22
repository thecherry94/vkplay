#include "base/light_list.h"

#include "base/log.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace {

constexpr glm::dvec3 kLuminance = {0.2126, 0.7152, 0.0722};

double from_srgb(double v)
{
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
}

// ---- What a texture shows, roughly --------------------------------------------

// A texture averaged down to at most 64 x 64 cells, linear.
struct Thumbnail {
    uint32_t width = 1, height = 1;
    std::vector<glm::dvec3> cells = {glm::dvec3(1)};
    SamplerDesc sampler;
};
constexpr uint32_t kThumbnail = 64;

Thumbnail thumbnail(const TextureData& t)
{
    std::array<double, 256> linear;
    for (size_t i = 0; i < linear.size(); ++i) linear[i] = t.srgb ? from_srgb(static_cast<double>(i) / 255) : static_cast<double>(i) / 255;

    // From the picture itself, or from the first of its mip levels that is small enough.
    std::vector<uint8_t> decoded;
    const std::vector<uint8_t>* rgba = &t.rgba;
    uint32_t width = t.width, height = t.height;
    if (rgba->empty()) {
        if (t.baked.levels.empty()) return {};
        size_t level = 0;
        while (level + 1 < t.baked.levels.size() && std::max(t.baked.levels[level].width, t.baked.levels[level].height) > kThumbnail) ++level;
        decoded = texture_decode(t.baked, level);
        rgba = &decoded;
        width = t.baked.levels[level].width;
        height = t.baked.levels[level].height;
    }
    if (width == 0 || height == 0 || rgba->size() < size_t{width} * height * 4) return {};

    Thumbnail out = {std::min(width, kThumbnail), std::min(height, kThumbnail), {}, t.sampler};
    out.cells.assign(size_t{out.width} * out.height, glm::dvec3(0));
    std::vector<double> texels(out.cells.size());
    for (uint32_t y = 0; y < height; ++y) {
        const size_t row = size_t{y * out.height / height} * out.width;
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t* p = rgba->data() + (size_t{y} * width + x) * 4;
            const size_t cell = row + x * out.width / width;
            out.cells[cell] += glm::dvec3(linear[p[0]], linear[p[1]], linear[p[2]]);
            texels[cell] += 1;
        }
    }
    for (size_t i = 0; i < out.cells.size(); ++i) out.cells[i] /= texels[i];
    return out;
}

uint32_t wrapped(double at, uint32_t size, SamplerDesc::Wrap wrap)
{
    if (wrap == SamplerDesc::Wrap::Clamp) at = std::clamp(at, 0.0, 1.0);
    else if (wrap == SamplerDesc::Wrap::Mirror) at = 1 - std::abs(at - 2 * std::floor(at / 2) - 1);
    else at -= std::floor(at);
    return std::min(static_cast<uint32_t>(at * size), size - 1);
}

// The mean over a triangle: at the middles of 64 equal pieces of it.
glm::dvec3 mean_over(const Thumbnail& t, const std::array<glm::dvec2, 3>& uv)
{
    constexpr int kParts = 8;
    glm::dvec3 sum(0);
    for (int i = 0; i < kParts; ++i) {
        for (int k = 0; k < kParts; ++k) {
            // Pieces beyond the diagonal are the upside-down ones, folded back.
            double b = (i + 1.0 / 3) / kParts, c = (k + 1.0 / 3) / kParts;
            if (i + k >= kParts) {
                b = 1 - b;
                c = 1 - c;
            }
            const glm::dvec2 at = uv[0] + b * (uv[1] - uv[0]) + c * (uv[2] - uv[0]);
            if (!std::isfinite(at.x) || !std::isfinite(at.y)) return glm::dvec3(0);
            sum += t.cells[size_t{wrapped(at.y, t.height, t.sampler.v)} * t.width + wrapped(at.x, t.width, t.sampler.u)];
        }
    }
    return sum / double(kParts * kParts);
}

// ---- The table ------------------------------------------------------------------

// Vose's alias method, as in environment.cpp, but with whole numbers: a float
// cannot count beyond 16 million.
std::vector<LightSlot> alias_table(const std::vector<double>& weights, double sum)
{
    const size_t n = weights.size();
    std::vector<LightSlot> table(n);
    std::vector<double> share(n);          // 1: exactly one slot's worth
    std::vector<uint32_t> small, large;
    for (uint32_t i = 0; i < n; ++i) {
        table[i] = {1.0f, i};
        share[i] = weights[i] / sum * static_cast<double>(n);
        (share[i] < 1 ? small : large).push_back(i);
    }
    while (!small.empty() && !large.empty()) {
        const uint32_t s = small.back(), l = large.back();
        small.pop_back();
        table[s] = {static_cast<float>(share[s]), l};
        share[l] -= 1 - share[s];
        if (share[l] < 1) {
            large.pop_back();
            small.push_back(l);
        }
    }
    // Rounding can leave a lamp without any power behind, with a slot of its own.
    const uint32_t strongest = static_cast<uint32_t>(std::max_element(weights.begin(), weights.end()) - weights.begin());
    for (const uint32_t s : small) {
        if (!(weights[s] > 0)) table[s] = {0.0f, strongest};
    }
    return table;
}

bool plain(glm::dvec3 v)
{
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool glows(const MaterialData& m)
{
    const glm::dvec3 e(m.emissive);
    return plain(e) && e.r >= 0 && e.g >= 0 && e.b >= 0 && glm::dot(e, kLuminance) > 0;
}

}   // namespace

bool light_list_leaves_out(const ModelData& data)
{
    const size_t moving = std::min<size_t>(data.moving_instances, data.instances.size());
    return std::any_of(data.instances.end() - static_cast<std::ptrdiff_t>(moving), data.instances.end(),
                       [&](const Instance& i) { return glows(data.materials[data.primitives[i.primitive].material]); });
}

// book-begin: build
LightListData light_list_build(const ModelData& data, bool also_moving)
{
    LightListData list;
    uint64_t count = 0;
    // Those that can move are the last ones.
    const size_t choosable = data.instances.size() - (also_moving ? 0 : std::min<size_t>(data.moving_instances, data.instances.size()));
    for (size_t number = 0; number < choosable; ++number) {
        const Primitive& p = data.primitives[data.instances[number].primitive];
        if (glows(data.materials[p.material])) count += p.index_count / 3;
    }
    if (count == 0) return list;
    if (count > kMaxLights) {
        log_warn("{} glowing triangles are too many to choose from (at most {}): paths find them by chance only", count, kMaxLights);
        return list;
    }

    std::vector<Thumbnail> pictures(data.textures.size());
    std::vector<bool> made(data.textures.size());
    std::vector<double> power;
    double sum = 0;
    list.lights.reserve(static_cast<size_t>(count));
    for (uint32_t number = 0; number < data.instances.size(); ++number) {
        const Instance& instance = data.instances[number];
        const Primitive& p = data.primitives[instance.primitive];
        const MaterialData& m = data.materials[p.material];
        list.first.push_back(number < choosable && glows(m) && p.index_count >= 3 ? static_cast<uint32_t>(list.lights.size()) : kNoLight);
        if (list.first.back() == kNoLight) continue;

        const size_t texture = static_cast<size_t>(std::max(m.tex_emissive, 0));
        if (m.tex_emissive >= 0 && !made[texture]) {
            pictures[texture] = thumbnail(data.textures[texture]);
            made[texture] = true;
        }
        const uint32_t flags = (m.tex_emissive >= 0 || m.alpha_mask ? kLightVaries : 0) | (m.double_sided ? 0 : kLightOneSided) |
                               (glm::determinant(glm::mat3(instance.world)) < 0.0f ? kLightMirrored : 0);
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            glm::vec3 at[3];
            std::array<glm::dvec2, 3> uv;
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]];
                at[k] = instance.world * glm::vec4(v.position, 1.0f);
                uv[k] = {v.u, v.v};
            }
            glm::dvec3 light(m.emissive);
            if (m.tex_emissive >= 0) light *= mean_over(pictures[texture], uv);
            // In the world, so scaled and mirrored lamps have their real size.
            // Every light has two sides, as the path tracer sees it.
            const double area = 0.5 * glm::length(glm::cross(glm::dvec3(at[1]) - glm::dvec3(at[0]), glm::dvec3(at[2]) - glm::dvec3(at[0])));
            double weight = area * glm::dot(light, kLuminance);
            // Without a size it can be neither chosen nor hit. It keeps its
            // place in the list, so that places can be counted off.
            if (!(weight > 0) || !std::isfinite(weight) || !plain(at[0]) || !plain(at[1] - at[0]) || !plain(at[2] - at[0])) {
                weight = 0;
                at[0] = at[1] = at[2] = glm::vec3(0);
            }
            power.push_back(weight);
            sum += weight;
            list.lights.push_back({at[0], 0.0f, at[1] - at[0], number, at[2] - at[0], i, glm::vec3(light), flags});
        }
    }
    if (!(sum > 0) || !std::isfinite(sum)) return {};   // black pictures, or nothing with a size

    // Chance / area = (area x brightness / sum) / area: the area cancels.
    for (size_t i = 0; i < power.size(); ++i) {
        LightTriangle& light = list.lights[i];
        light.density = power[i] > 0 ? static_cast<float>(glm::dot(glm::dvec3(light.light), kLuminance) / sum) : 0.0f;
        if (power[i] > 0 && !std::isnormal(light.density)) {
            log_warn("lamps too large or too small to choose from: paths find them by chance only");
            return {};
        }
    }
    list.table = alias_table(power, sum);
    return list;
}
// book-end: build

// book-begin: problem
std::string light_list_problem(const ModelData& data, const LightListData& list)
{
    const size_t count = list.lights.size();
    if (count == 0) return list.table.empty() && list.first.empty() ? "" : "tables without lights";
    if (count > kMaxLights || list.table.size() != count) return std::format("{} slots for {} lights", list.table.size(), count);
    if (list.first.size() != data.instances.size()) return std::format("{} instances instead of {}", list.first.size(), data.instances.size());
    size_t next = 0;
    for (size_t n = 0; n < list.first.size(); ++n) {
        if (list.first[n] == kNoLight) continue;
        const uint32_t triangles = data.primitives[data.instances[n].primitive].index_count / 3;
        if (list.first[n] != next || triangles > count - next) return std::format("instance {} has no place in the list", n);
        for (uint32_t i = 0; i < triangles; ++i, ++next) {
            const LightTriangle& l = list.lights[next];
            if (l.instance != n || l.triangle != i) return std::format("light {} is not triangle {} of instance {}", next, i, n);
        }
    }
    if (next != count) return std::format("{} lights belong to nothing", count - next);

    std::vector<double> chance(count);
    double total = 0;
    for (size_t i = 0; i < count; ++i) {
        const LightTriangle& l = list.lights[i];
        const LightSlot& slot = list.table[i];
        if (!plain(l.corner) || !plain(l.edge1) || !plain(l.edge2) || !plain(l.light) || !(l.density >= 0) || !std::isfinite(l.density)) {
            return std::format("light {} is not made of plain numbers", i);
        }
        if (!(slot.own >= 0 && slot.own <= 1) || slot.other >= count) return std::format("slot {} leads out of the table", i);
        chance[i] += slot.own;
        chance[slot.other] += 1 - static_cast<double>(slot.own);
    }
    // What the table does must be what the lights claim: the claim goes into
    // every weight.
    for (size_t i = 0; i < count; ++i) {
        const LightTriangle& l = list.lights[i];
        const double claimed = l.density * 0.5 * glm::length(glm::cross(glm::dvec3(l.edge1), glm::dvec3(l.edge2)));
        const double real = chance[i] / static_cast<double>(count);
        total += claimed;
        if (std::abs(claimed - real) > 1e-3 * claimed + 1e-6 / static_cast<double>(count)) {
            return std::format("light {} is chosen with chance {:.3g}, not {:.3g}", i, real, claimed);
        }
    }
    if (std::abs(total - 1) > 1e-4) return std::format("all chances together are {:.6f}", total);
    return "";
}
// book-end: problem

void light_list_create(Gpu& gpu, const ModelData& data, LightList& out, bool also_moving)
{
    const LightListData list = light_list_build(data, also_moving);
    const std::string problem = light_list_problem(data, list);
    if (!problem.empty()) {
        // Right pictures all the same, only noisier.
        log_error("the list of lights is wrong and not used: {}", problem);
        return;
    }
    if (list.lights.empty()) return;
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const auto upload = [&](const auto& items, GpuBuffer& buffer) {
        return buffer_create_with_data(gpu, usage, items.data(), items.size() * sizeof(items[0]), buffer);
    };
    if (!upload(list.lights, out.lights) || !upload(list.table, out.table) || !upload(list.first, out.first)) {
        log_warn("no memory for the list of lights, paths find lamps by chance");
        light_list_destroy(gpu, out);
        return;
    }
    out.count = static_cast<uint32_t>(list.lights.size());
    log_info("{} glowing triangles to choose from", out.count);
}

LightListRef light_list_ref(Gpu& gpu, const LightList& list)
{
    if (list.count == 0) return {};
    return {buffer_address(gpu, list.lights), buffer_address(gpu, list.table), buffer_address(gpu, list.first), list.count, 0};
}

void light_list_destroy(Gpu& gpu, LightList& list)
{
    for (GpuBuffer* buffer : {&list.lights, &list.table, &list.first}) buffer_destroy(gpu, *buffer);
    list.count = 0;
}
