#include "base/light_list.h"

#include "base/log.h"
#include "base/share_work.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <span>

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

}   // namespace

bool light_glows(const MaterialData& m)
{
    const glm::dvec3 e(m.emissive);
    return plain(e) && e.r >= 0 && e.g >= 0 && e.b >= 0 && glm::dot(e, kLuminance) > 0;
}

uint32_t light_first_of_body(float radius) { return kLightBodies | glm::packHalf1x16(std::clamp(radius, 1e-3f, 100.0f)); }

// book-begin: build
LightListData light_list_build(const ModelData& data, std::span<const LightTriangle> unseen)
{
    LightListData list;
    // What is the body of a lamp without triangles sends out nothing by itself.
    std::vector<float> body(data.instances.size());
    for (const NodeData& n : data.nodes) {
        if (n.body > 0) std::fill_n(body.begin() + n.first_instance, data.meshes[n.mesh].primitive_count, n.body);
    }
    uint64_t count = unseen.size();
    for (size_t i = 0; i < data.instances.size(); ++i) {
        const Primitive& p = data.primitives[data.instances[i].primitive];
        if (!light_glows(data.materials[p.material]) || data.instances[i].reserved) body[i] = 0;        // who comes later says so then (comings.h)
        else if (body[i] > 0) ++list.bodies;
        else count += p.index_count / 3;
    }
    const auto only_bodies = [&] {
        LightListData without = {.bodies = list.bodies};
        for (size_t i = 0; i < body.size() && list.bodies > 0; ++i) without.first.push_back(body[i] > 0 ? light_first_of_body(body[i]) : kNoLight);
        return without;
    };
    if (count == 0) return only_bodies();
    if (count > kMaxLights) {
        log_warn("{} glowing triangles are too many to choose from (at most {}): paths find them by chance only", count, kMaxLights);
        return only_bodies();
    }

    // A lamp that is bent has its corners only on the GPU. It is left out:
    // whoever hits it counts all of its light (light_claim).
    const size_t firm = data.instances.size() - data.skinned.size();
    std::vector<Thumbnail> pictures(data.textures.size());
    std::vector<bool> made(data.textures.size());
    // What each triangle of a part shines is the same in all its places: 64 lanes have the lamps of one.
    std::vector<std::vector<glm::dvec3>> shines(data.primitives.size());
    std::vector<double> power;
    double sum = 0;
    list.lights.reserve(static_cast<size_t>(count));
    for (LightTriangle light : unseen) {
        light.flags = kLightUnseen;
        light.instance = kNoLight;
        light.triangle = list.unseen++;
        power.push_back(0.5 * glm::length(glm::cross(glm::dvec3(light.edge1), glm::dvec3(light.edge2))) * glm::dot(glm::dvec3(light.light), kLuminance));
        sum += power.back();
        list.lights.push_back(light);
    }
    for (uint32_t number = 0; number < data.instances.size(); ++number) {
        const Instance& instance = data.instances[number];
        const Primitive& p = data.primitives[instance.primitive];
        const MaterialData& m = data.materials[p.material];
        if (body[number] > 0) {
            list.first.push_back(light_first_of_body(body[number]));
            continue;
        }
        list.first.push_back(number < firm && light_glows(m) && !instance.reserved && p.index_count >= 3 ? static_cast<uint32_t>(list.lights.size()) : kNoLight);
        if (list.first.back() == kNoLight) continue;

        const size_t texture = static_cast<size_t>(std::max(m.tex_emissive, 0));
        if (m.tex_emissive >= 0 && !made[texture]) {
            pictures[texture] = thumbnail(data.textures[texture]);
            made[texture] = true;
        }
        std::vector<glm::dvec3>& shine = shines[instance.primitive];
        for (uint32_t i = static_cast<uint32_t>(shine.size()); i < p.index_count / 3; ++i) {
            std::array<glm::dvec2, 3> uv;
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]];
                uv[k] = {v.u, v.v};
            }
            shine.push_back(glm::dvec3(m.emissive) * (m.tex_emissive >= 0 ? mean_over(pictures[texture], uv) : glm::dvec3(1)));
        }
        const uint32_t flags = (m.tex_emissive >= 0 || m.alpha_mask || m.flickers ? kLightVaries : 0) | (m.double_sided ? 0 : kLightOneSided) |
                               (glm::determinant(glm::mat3(instance.world)) < 0.0f ? kLightMirrored : 0);
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            glm::vec3 at[3];
            for (uint32_t k = 0; k < 3; ++k) at[k] = instance.world * glm::vec4(data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]].position, 1.0f);
            const glm::dvec3 light = shine[i];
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
    if (!(sum > 0) || !std::isfinite(sum)) return only_bodies();   // black pictures, or nothing with a size

    // Chance / area = (area x brightness / sum) / area: the area cancels.
    for (size_t i = 0; i < power.size(); ++i) {
        LightTriangle& light = list.lights[i];
        light.density = power[i] > 0 ? static_cast<float>(glm::dot(glm::dvec3(light.light), kLuminance) / sum) : 0.0f;
        if (power[i] > 0 && !std::isnormal(light.density)) {
            log_warn("lamps too large or too small to choose from: paths find them by chance only");
            return only_bodies();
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
    const auto bodies = std::ranges::count_if(list.first, [](uint32_t first) { return first >= kLightBodies && first != kNoLight; });
    if (static_cast<size_t>(bodies) != list.bodies) return std::format("{} bodies of lamps instead of {}", bodies, list.bodies);
    if (count == 0) return list.table.empty() && list.first.size() == (list.bodies > 0 ? data.instances.size() : 0) ? "" : "tables without lights";
    if (count > kMaxLights || list.table.size() != count) return std::format("{} slots for {} lights", list.table.size(), count);
    if (list.first.size() != data.instances.size()) return std::format("{} instances instead of {}", list.first.size(), data.instances.size());
    size_t next = list.unseen;
    if (next > count) return "more flames than lights";
    for (size_t n = 0; n < list.first.size(); ++n) {
        if (list.first[n] >= kLightBodies) continue;
        const uint32_t triangles = data.primitives[data.instances[n].primitive].index_count / 3;
        if (list.first[n] != next || triangles > count - next) return std::format("instance {} has no place in the list", n);
        for (uint32_t i = 0; i < triangles; ++i, ++next) {
            const LightTriangle& l = list.lights[next];
            if (l.instance != n || l.triangle != i || (l.flags & kLightUnseen) != 0) return std::format("light {} is not triangle {} of instance {}", next, i, n);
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

// ---- Regions ---------------------------------------------------------------------

namespace {

struct Box {
    glm::dvec3 lo = glm::dvec3(1e300), hi = glm::dvec3(-1e300);
    void add(const Box& other)
    {
        lo = glm::min(lo, other.lo);
        hi = glm::max(hi, other.hi);
    }
    double size() const { return hi.x >= lo.x ? glm::length(hi - lo) : 0; }
};

double power_of(const LightTriangle& l)     // of the whole list's
{
    return l.density * 0.5 * glm::length(glm::cross(glm::dvec3(l.edge1), glm::dvec3(l.edge2)));
}

// What the search for good pieces asks of each light, again and again.
struct Spot {
    double power;                           // 0: never chosen, wherever it is
    Box box;
};
std::vector<Spot> spots_of(const LightListData& list)
{
    std::vector<Spot> spots(list.lights.size());
    std::ranges::transform(list.lights, spots.begin(), [](const LightTriangle& l) {
        const glm::dvec3 a(l.corner), b = a + glm::dvec3(l.edge1), c = a + glm::dvec3(l.edge2);
        return Spot{std::max(power_of(l), 0.0), {glm::min(glm::min(a, b), c), glm::max(glm::max(a, b), c)}};
    });
    return spots;
}

// A piece of the list, and how badly it needs to be cut: much light that is
// spread over much space.
struct Piece {
    uint32_t first, count;
    double power = 0;
    Box box;
    void add(const Spot& spot)
    {
        if (!(spot.power > 0)) return;
        power += spot.power;
        box.add(spot.box);
    }
    double need() const { return count > 1 ? spread() : 0; }
    double spread() const { return power * box.size(); }
};
Piece piece(std::span<const Spot> spots, uint32_t first, uint32_t count)
{
    Piece p = {first, count};
    for (const Spot& spot : spots.subspan(first, count)) p.add(spot);
    return p;
}

// Where to cut so that the two parts need it least.
uint32_t best_cut(std::span<const Spot> spots, const Piece& whole)
{
    std::vector<double> before(whole.count);
    Piece left = {}, right = {};
    for (uint32_t i = 0; i < whole.count; ++i) {
        before[i] = left.spread();
        left.add(spots[whole.first + i]);
    }
    uint32_t best = whole.count / 2;
    double least = 1e300;
    for (uint32_t i = whole.count - 1; i > 0; --i) {
        right.add(spots[whole.first + i]);
        if (const double both = before[i] + right.spread(); both < least) {
            least = both;
            best = i;
        }
    }
    return best;
}

}   // namespace

// book-begin: build-regions
LightRegionsData light_regions_build(const LightListData& list, glm::vec3 lo, glm::vec3 hi)
{
    if (list.lights.empty()) return {};
    LightRegionsData r;
    const std::vector<Spot> spots = spots_of(list);
    std::vector<Piece> pieces = {piece(spots, 0, static_cast<uint32_t>(spots.size()))};
    while (pieces.size() < light_groups_for(list.lights.size())) {
        const auto worst = std::max_element(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.need() < b.need(); });
        if (!(worst->need() > 0)) break;
        const uint32_t cut = best_cut(spots, *worst), first = worst->first, count = worst->count;
        *worst = piece(spots, first, cut);
        pieces.push_back(piece(spots, first + cut, count - cut));
    }
    std::sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.first < b.first; });

    r.group_of.resize(list.lights.size());
    r.members.resize(list.lights.size());
    double all = 0;
    for (const Piece& p : pieces) {
        std::vector<double> powers(p.count);
        for (uint32_t i = 0; i < p.count; ++i) powers[i] = spots[p.first + i].power;
        // Of a piece without power nobody asks for the members.
        const std::vector<LightSlot> table = p.power > 0 ? alias_table(powers, p.power) : std::vector<LightSlot>(p.count, {0.0f, 0});
        for (uint32_t i = 0; i < p.count; ++i) {
            r.members[p.first + i] = {table[i].own, p.first + table[i].other};
            r.group_of[p.first + i] = static_cast<uint32_t>(r.groups.size());
        }
        r.groups.push_back({p.first, p.count});
        all += p.power;
    }

    // Cubes, as small as their number allows.
    glm::dvec3 from(lo), space = glm::dvec3(hi) - from;
    if (!plain(from) || !plain(space)) from = space = glm::dvec3(0);
    space = glm::clamp(space, glm::dvec3(1e-3), glm::dvec3(1e6));
    double side = std::max(std::cbrt(space.x * space.y * space.z / light_regions_for(list.lights.size())), 0.05);
    const auto cubes = [&] { return glm::dvec3(std::ceil(space.x / side), std::ceil(space.y / side), std::ceil(space.z / side)); };
    while (cubes().x * cubes().y * cubes().z > light_regions_for(list.lights.size())) side *= 1.05;
    r.corner = from;
    r.per_metre = static_cast<float>(1 / side);
    r.size = glm::uvec3(cubes());

    // Light falls with the square of the distance, here between the boxes of
    // region and group. But beside a lamp it does not grow without end: closer
    // than the lamp is large, it hardly grows at all. The same goes for the
    // region, whose surfaces may be anywhere in it. What is in the way nobody
    // knows here, so a fifth of the choice stays as it is everywhere: the
    // closest lamp may be behind a wall.
    constexpr double kEverywhere = 0.2;
    const double half_region = 0.5 * std::sqrt(3.0) * side;
    r.slots.resize(size_t{r.size.x} * r.size.y * r.size.z * pieces.size());
    r.arrives.resize(size_t{r.size.x} * r.size.y * r.size.z);
    double light = 0;                   // of all lamps: luminance times area
    for (const LightTriangle& l : list.lights) light += glm::dot(l.light, glm::vec3(0.2126f, 0.7152f, 0.0722f)) * 0.5 * glm::length(glm::cross(glm::dvec3(l.edge1), glm::dvec3(l.edge2)));
    share_work(r.size.y * r.size.z, work_threads(), [&](uint32_t row) {
        std::vector<double> weights(pieces.size());
        RegionSlot* slot = &r.slots[size_t{row} * r.size.x * pieces.size()];
        for (uint32_t x = 0; x < r.size.x; ++x) {
            const glm::dvec3 near_corner = from + side * glm::dvec3(x, row % r.size.y, row / r.size.y), far_corner = near_corner + side;
            double sum = 0;
            for (size_t i = 0; i < pieces.size(); ++i) {
                const glm::dvec3 gap = glm::max(glm::max(pieces[i].box.lo - far_corner, near_corner - pieces[i].box.hi), glm::dvec3(0));
                const double half_group = 0.5 * pieces[i].box.size();
                weights[i] = pieces[i].power > 0 ? pieces[i].power / (glm::dot(gap, gap) + half_group * half_group + half_region * half_region) : 0;
                sum += weights[i];
            }
            r.arrives[size_t{row} * r.size.x + x] = static_cast<float>(std::min(sum / all * light, 1e30));
            double total = 0;
            for (size_t i = 0; i < pieces.size(); ++i) {
                weights[i] = (1 - kEverywhere) * weights[i] / sum + kEverywhere * pieces[i].power / all;
                total += weights[i];
            }
            const std::vector<LightSlot> table = alias_table(weights, total);
            for (size_t i = 0; i < pieces.size(); ++i) {
                const double factor = pieces[i].power > 0 ? weights[i] / total / pieces[i].power : 0;
                *slot++ = {table[i].own, table[i].other, static_cast<float>(factor)};
            }
        }
    });
    return r;
}
// book-end: build-regions

LightRegionsData light_regions_build(const LightListData& list, const ModelData& data)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        if (instance.reserved) continue;
        if (data.materials[p.material].sheltered) continue;         // the houses at the end of the world, see rain_map.h
        for (int i = 0; i < 8; ++i) {
            const glm::vec3 corner = instance.world * glm::vec4(i & 1 ? p.max.x : p.min.x, i & 2 ? p.max.y : p.min.y, i & 4 ? p.max.z : p.min.z, 1.0f);
            if (!plain(corner)) continue;
            lo = glm::min(lo, corner);
            hi = glm::max(hi, corner);
        }
    }
    return light_regions_build(list, lo, hi);
}

LightRegionsRef light_regions_ref(const LightRegionsData& r, VkDeviceAddress groups, VkDeviceAddress group_of, VkDeviceAddress members, VkDeviceAddress slots,
                                  VkDeviceAddress arrives)
{
    return {glm::vec4(r.corner, r.per_metre), glm::uvec4(r.size, static_cast<uint32_t>(r.groups.size())), groups, group_of, members, slots, arrives};
}

std::string light_regions_problem(const LightListData& list, const LightRegionsData& r)
{
    const size_t lights = list.lights.size(), groups = r.groups.size();
    if (lights == 0) return groups + r.slots.size() + r.members.size() + r.group_of.size() == 0 ? "" : "regions without lights";
    if (groups == 0 || groups > kMaxLightGroups) return std::format("{} groups", groups);
    const uint64_t regions = std::min<uint64_t>(r.size.x, 1u << 16) * std::min<uint64_t>(r.size.y, 1u << 16) * std::min<uint64_t>(r.size.z, 1u << 16);
    if (regions == 0 || regions > kMaxLightRegions) return std::format("{} regions", regions);
    if (r.arrives.size() != regions) return std::format("the light of {} regions, but there are {}", r.arrives.size(), regions);
    for (const float light : r.arrives) if (!(light >= 0) || !std::isfinite(light)) return "a region with impossible light";
    if (r.slots.size() != regions * groups) return std::format("{} slots for {} regions and {} groups", r.slots.size(), regions, groups);
    if (r.members.size() != lights || r.group_of.size() != lights) return "not every light has a group";
    if (!plain(r.corner) || !(r.per_metre > 0) || !std::isfinite(r.per_metre)) return "the regions have no place";

    // The groups follow each other, and each chooses among its own.
    std::vector<double> powers(groups), chance(lights);
    size_t next = 0;
    for (size_t g = 0; g < groups; ++g) {
        const LightGroup& group = r.groups[g];
        if (group.first != next || group.count == 0 || group.count > lights - next) return std::format("group {} has no place in the list", g);
        for (; next < size_t{group.first} + group.count; ++next) {
            const LightSlot& slot = r.members[next];
            if (r.group_of[next] != g) return std::format("light {} is not in group {}", next, g);
            powers[g] += power_of(list.lights[next]);
            if (!(slot.own >= 0 && slot.own <= 1)) return std::format("member {} has no share", next);
            if (slot.other < group.first || slot.other >= group.first + group.count) return std::format("member {} leads out of its group", next);
            chance[next] += slot.own;
            chance[slot.other] += 1 - static_cast<double>(slot.own);
        }
    }
    if (next != lights) return std::format("{} lights are in no group", lights - next);
    for (size_t i = 0; i < lights; ++i) {
        const size_t g = r.group_of[i];
        const double claimed = powers[g] > 0 ? power_of(list.lights[i]) / powers[g] : 0, real = chance[i] / r.groups[g].count;
        if (powers[g] > 0 && std::abs(claimed - real) > 1e-3 * claimed + 1e-6 / r.groups[g].count) {
            return std::format("light {} is chosen in its group with chance {:.3g}, not {:.3g}", i, real, claimed);
        }
    }
    // And what each region's table does is what its factors claim.
    std::vector<double> real(groups);
    for (uint64_t region = 0; region < regions; ++region) {
        const RegionSlot* slots = r.slots.data() + region * groups;
        std::fill(real.begin(), real.end(), 0.0);
        for (size_t g = 0; g < groups; ++g) {
            if (!(slots[g].own >= 0 && slots[g].own <= 1) || slots[g].other >= groups) return std::format("region {}, slot {} leads out", region, g);
            real[g] += slots[g].own / static_cast<double>(groups);
            real[slots[g].other] += (1 - static_cast<double>(slots[g].own)) / static_cast<double>(groups);
        }
        for (size_t g = 0; g < groups; ++g) {
            const double claimed = slots[g].factor * powers[g];
            if (!(std::abs(claimed - real[g]) <= 1e-3 * claimed + 1e-6 / static_cast<double>(groups))) {
                return std::format("region {} chooses group {} with chance {:.3g}, not {:.3g}", region, g, real[g], claimed);
            }
        }
    }
    return "";
}

LightListMade light_list_make(const ModelData& data, std::span<const LightTriangle> unseen)
{
    LightListMade made = {.list = light_list_build(data, unseen), .regions = {}};
    if (const std::string problem = light_list_problem(data, made.list); !problem.empty()) {
        // Right pictures all the same, only noisier.
        log_error("the list of lights is wrong and not used: {}", problem);
        return {};
    }
    if (made.list.lights.empty()) return made;
    // Without these the choice is the same everywhere.
    made.regions = light_regions_build(made.list, data);
    if (const std::string wrong = light_regions_problem(made.list, made.regions); !wrong.empty()) {
        log_error("the regions of the lights are wrong and not used: {}", wrong);
        made.regions = {};
    }
    return made;
}

LightListData light_list_create(Gpu& gpu, LightListMade made, LightList& out)
{
    LightListData& list = made.list;
    const LightRegionsData& regions = made.regions;
    if (list.lights.empty() && list.bodies == 0) return {};
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const auto upload = [&](const auto& items, GpuBuffer& buffer) {
        return buffer_create_with_data(gpu, usage, items.data(), items.size() * sizeof(items[0]), buffer);
    };
    if (list.lights.empty()) {
        if (upload(list.first, out.first)) out.bodies = list.bodies;
        else log_warn("no memory for the bodies of lamps, whose light counts twice");
        return std::move(list);
    }
    if (!upload(list.lights, out.lights) || !upload(list.table, out.table) || !upload(list.first, out.first)) {
        log_warn("no memory for the list of lights, paths find lamps by chance");
        light_list_destroy(gpu, out);
        return {};
    }
    out.count = static_cast<uint32_t>(list.lights.size());
    out.bodies = list.bodies;
    out.brightest = 0;
    for (const LightTriangle& l : list.lights) out.brightest = std::max(out.brightest, glm::dot(l.light, glm::vec3(0.2126f, 0.7152f, 0.0722f)));
    log_info("{} glowing triangles to choose from, the brightest of {:.1f}", out.count, out.brightest);
    if (regions.groups.empty()) return std::move(list);
    bool ok = upload(regions.groups, out.groups) && upload(regions.group_of, out.group_of) && upload(regions.members, out.members) &&
              upload(regions.slots, out.slots) && upload(regions.arrives, out.arrives);
    if (ok) {
        const LightRegionsRef ref = light_regions_ref(regions, out.groups.address, out.group_of.address,
                                                      out.members.address, out.slots.address, out.arrives.address);
        ok = buffer_create_with_data(gpu, usage, &ref, sizeof(ref), out.regions);
    }
    if (!ok) {
        log_warn("no memory for the regions of the lights, going on without");
        for (GpuBuffer* buffer : {&out.regions, &out.groups, &out.group_of, &out.members, &out.slots, &out.arrives}) buffer_destroy(gpu, *buffer);
        return std::move(list);
    }
    out.by_region = light_regions_use(regions.groups.size());
    log_info("in {} groups, for {} x {} x {} regions of {:.2f} m, {:.1f} MiB", regions.groups.size(), regions.size.x, regions.size.y, regions.size.z,
             1 / regions.per_metre, static_cast<double>(regions.slots.size() * sizeof(RegionSlot)) / (1024.0 * 1024.0));
    return std::move(list);
}

LightListRef light_list_ref(const LightList& list, bool by_region)
{
    if (list.count == 0) return {.first = list.first.address};
    return {list.lights.address, list.table.address, list.first.address, list.count, 0,
            by_region ? list.regions.address : 0, by_region && list.regions.buffer ? list.by_region : 0};
}

void light_list_destroy(Gpu& gpu, LightList& list)
{
    for (GpuBuffer* buffer : {&list.lights, &list.table, &list.first, &list.regions, &list.groups, &list.group_of, &list.members, &list.slots, &list.arrives}) {
        buffer_destroy(gpu, *buffer);
    }
    list.count = list.bodies = 0;
}
