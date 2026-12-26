#include "base/texture_wishes.h"

#include "base/model.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>

namespace {

// How often a picture of this shape (width by height) lies on a metre of a triangle, as far as it matters: in the direction in which it lies more loosely. There a level that is
// too coarse shows first, for along the other one the filter takes several samples, up to 16.
float density_on(const ModelVertex& a, const ModelVertex& b, const ModelVertex& c, float shape)
{
    const glm::vec3 along = b.position - a.position, across = c.position - a.position;
    const float width = glm::length(along), height = glm::length(glm::cross(along, across)) / width, slant = glm::dot(along, across) / width;
    // What a metre along the first edge, and one square to it, are on the picture. As if it were square: its texels are, whatever its shape is.
    const glm::vec2 fit = {std::sqrt(shape), 1 / std::sqrt(shape)};
    const glm::vec2 x = glm::vec2(b.u - a.u, b.v - a.v) * fit / width, y = (glm::vec2(c.u - a.u, c.v - a.v) * fit - x * slant) / height;
    // A circle of a metre becomes an ellipse there; its half axes are what is wanted.
    const float sum = glm::dot(x, x) + glm::dot(y, y), apart = std::hypot(glm::dot(x, x) - glm::dot(y, y), 2 * glm::dot(x, y));
    const float most = std::sqrt((sum + apart) / 2), least = std::sqrt(std::max(sum - apart, 0.0f) / 2);
    return std::max(least, most / 16);
}

// The same for a whole part: nine tenths of its area have the picture lying at least as densely. One splinter with hardly any picture on it shall not decide.
float density_of(const ModelData& data, const Primitive& p, float shape)
{
    std::vector<std::pair<float, float>> found;         // density, area
    double all = 0;
    for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
        const ModelVertex* v[3];
        for (uint32_t k = 0; k < 3; ++k) v[k] = &data.vertices[p.first_vertex + data.indices[p.first_index + i + k]];
        const float area = glm::length(glm::cross(v[1]->position - v[0]->position, v[2]->position - v[0]->position)), density = area > 0 ? density_on(*v[0], *v[1], *v[2], shape) : 0;
        if (!(density > 0) || !std::isfinite(density)) continue;
        found.push_back({density, area});
        all += area;
    }
    std::ranges::sort(found);
    double sum = 0;
    for (const auto& [density, area] : found) {
        sum += area;
        if (sum >= 0.1 * all) return density;
    }
    return 0;
}

std::array<int, 5> textures_of(const MaterialData& m) { return {m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_occlusion, m.tex_emissive}; }

}   // namespace

// book-begin: find-spots
TextureSpots texture_spots(const ModelData& data)
{
    std::map<std::pair<uint32_t, float>, float> densities;              // of a part, for pictures of a shape
    TextureSpots out;
    std::map<std::tuple<int, int, int, uint32_t>, uint32_t> cubes;      // which spot is for this texture in this cube
    const size_t first_moving = data.instances.size() - data.moving_instances;
    for (size_t n = 0; n < data.instances.size(); ++n) {
        const Instance& instance = data.instances[n];
        const Primitive& p = data.primitives[instance.primitive];
        const auto textures = textures_of(data.materials[p.material]);
        if (std::ranges::all_of(textures, [](int t) { return t < 0; })) continue;
        // A thing made larger has a coarser picture.
        const glm::mat3 turned(instance.world);
        const float larger = std::max({glm::length(turned[0]), glm::length(turned[1]), glm::length(turned[2]), 1e-6f});
        TextureSpot spot;
        world_box(instance.world, p.min, p.max, spot.min, spot.max);
        if (instance.reserved) spot.min = glm::vec3(-1e9f), spot.max = glm::vec3(1e9f);       // it may come anywhere
        const glm::ivec3 cube = glm::floor(glm::clamp((spot.min + spot.max) * (0.5f / kSpotsApart), glm::vec3(-1e8f), glm::vec3(1e8f)));
        for (size_t t = 0; t < textures.size(); ++t) {
            if (textures[t] < 0 || std::find(textures.begin(), textures.begin() + static_cast<ptrdiff_t>(t), textures[t]) != textures.begin() + static_cast<ptrdiff_t>(t)) continue;
            spot.texture = static_cast<uint32_t>(textures[t]);
            const TextureData& picture = data.textures[spot.texture];
            const float shape = picture.height > 0 ? static_cast<float>(picture.width) / static_cast<float>(picture.height) : 1.0f;
            const auto [known_density, is_new_part] = densities.try_emplace({instance.primitive, shape}, 0.0f);
            if (is_new_part) known_density->second = density_of(data, p, shape);
            spot.density = known_density->second / larger;
            if (n >= first_moving) {
                out.moving.push_back(spot);
                out.part.push_back(static_cast<uint32_t>(n - first_moving));
                continue;
            }
            const auto [known, is_new] = cubes.try_emplace({cube.x, cube.y, cube.z, spot.texture}, static_cast<uint32_t>(out.rest.size()));
            if (is_new) {
                out.rest.push_back(spot);
                continue;
            }
            TextureSpot& all = out.rest[known->second];
            all.min = glm::min(all.min, spot.min);
            all.max = glm::max(all.max, spot.max);
            all.density = std::min(all.density, spot.density);
        }
    }
    return out;
}
// book-end: find-spots

// book-begin: wishes
std::vector<uint8_t> texture_wishes(const TextureSpots& spots, std::span<const float> sizes, const TextureViewer& viewer, std::span<const MovedBox> moved, std::vector<float>* fills)
{
    if (fills) fills->assign(sizes.size(), 0.0f);
    // For each texture the most texels that any thing has for a pixel, squared and turned round: the smaller, the finer it must be.
    std::vector<float> least(sizes.size(), INFINITY);
    const glm::vec3 way = viewer.to - viewer.from;
    const float length2 = glm::dot(way, way);
    const auto ask = [&](const TextureSpot& s) {
        if (s.texture >= least.size()) return;
        // The distance from the box to the way, or a little less: to the closest of a few places on it.
        float away2 = INFINITY;
        for (int i = 0; i <= (length2 > 0.01f ? 4 : 0); ++i) {
            const glm::vec3 at = viewer.from + way * (static_cast<float>(i) / 4), off = glm::max(glm::max(s.min - at, at - s.max), glm::vec3(0));
            away2 = std::min(away2, glm::dot(off, off));
        }
        const float away = std::max(std::sqrt(away2) - 0.125f * std::sqrt(length2), kClosest), texels = s.density * sizes[s.texture];      // texels: on a metre
        least[s.texture] = std::min(least[s.texture], texels * away / viewer.pixels);
        if (!fills) return;
        // Its largest side, seen from here.
        const glm::vec3 size = s.max - s.min, middle = (s.min + s.max) * 0.5f - viewer.from;
        const float side = std::max({size.x * size.y, size.y * size.z, size.z * size.x});
        // Whatever reaches round the camera is in front as well.
        const bool behind = glm::dot(middle, viewer.ahead) + 0.5f * glm::length(size) < 0;
        (*fills)[s.texture] = std::max((*fills)[s.texture], std::min(side / (away * away), kFillsAll) * (behind ? 0.25f : 1.0f));
    };
    for (const TextureSpot& s : spots.rest) ask(s);
    for (size_t i = 0; i < spots.moving.size(); ++i) {
        TextureSpot s = spots.moving[i];
        if (spots.part[i] < moved.size()) s.min = moved[spots.part[i]].min - kMayWalk, s.max = moved[spots.part[i]].max + kMayWalk;
        ask(s);
    }
    std::vector<uint8_t> wishes(sizes.size(), kNoWish);
    for (size_t t = 0; t < sizes.size(); ++t) {
        if (std::isinf(least[t])) continue;
        // Two texels for a pixel: the next level is enough.
        wishes[t] = static_cast<uint8_t>(std::clamp(std::floor(std::log2(std::max(least[t], 1.0f))), 0.0f, 15.0f));
    }
    return wishes;
}
// book-end: wishes

uint64_t bytes_from(const TextureLevels& levels, uint8_t first)
{
    uint64_t sum = 0;
    for (size_t i = first; i < levels.bytes.size(); ++i) sum += levels.bytes[i];
    return sum;
}

// book-begin: plan
TexturePlan texture_plan(std::span<const TextureLevels> textures, std::span<const uint8_t> wishes, uint64_t memory, std::span<const float> fills)
{
    TexturePlan plan;
    const auto wanted = [&](size_t t, uint8_t coarser) {
        const TextureLevels& x = textures[t];
        if (x.fixed) return x.there;
        if (x.whole) return uint8_t{0};
        const int wish = t < wishes.size() ? wishes[t] : kNoWish;
        return static_cast<uint8_t>(std::min<int>(wish == kNoWish ? x.tail : wish + coarser, x.tail));
    };
    // A texture is exchanged as a whole, so for a moment old and new are both there. Room for the largest one is kept free: then, whenever nothing is on
    // its way, any of them can be exchanged, and nobody waits for ever for room that only the next exchange would make.
    uint64_t largest = 0;
    for (const TextureLevels& x : textures) largest = std::max(largest, bytes_from(x, 0));
    const uint64_t to_fill = memory > largest ? memory - largest : 0;
    // What everybody wants has to fit. If it does not, all get along with less, instead of some with nothing.
    for (; plan.coarser < 15; ++plan.coarser) {
        uint64_t sum = 0;
        for (size_t t = 0; t < textures.size(); ++t) sum += bytes_from(textures[t], wanted(t, plan.coarser));
        if (sum <= to_fill) break;
    }

    uint64_t taken = 0, settled = 0;            // now, and once all has arrived
    size_t on_their_way = 0;
    for (const TextureLevels& x : textures) {
        taken += bytes_from(x, x.there) + (on_its_way(x) ? bytes_from(x, x.coming) : 0);
        settled += bytes_from(x, x.coming);
        on_their_way += on_its_way(x);
    }
    std::vector<uint32_t> missing, too_fine;
    for (uint32_t t = 0; t < textures.size(); ++t) {
        const TextureLevels& x = textures[t];
        if (on_its_way(x)) continue;                          // one thing after the other
        const uint8_t want = wanted(t, plan.coarser);
        if (want < x.there || x.renew) missing.push_back(t);
        else if (want > x.there) too_fine.push_back(t);
    }
    // One step for each: something of everything, before the finest of anything.
    const auto next = [&](uint32_t t) {
        const uint8_t want = wanted(t, plan.coarser), there = textures[t].there;
        return static_cast<uint8_t>(there > want + kLevelsAtOnce ? there - kLevelsAtOnce : want);
    };
    // Whoever is furthest from what it should be comes first, but twice the area counts as much as one level; among equals the one that costs least.
    const auto urgent = [&](uint32_t t) {
        return static_cast<float>(textures[t].there - wanted(t, plan.coarser)) + (t < fills.size() ? std::log2(std::max(fills[t], 1e-6f)) : 0.0f);
    };
    std::ranges::stable_sort(missing, [&](uint32_t a, uint32_t b) {
        const float urgent_a = urgent(a), urgent_b = urgent(b);
        return urgent_a != urgent_b ? urgent_a > urgent_b : bytes_from(textures[a], next(a)) < bytes_from(textures[b], next(b));
    });
    bool short_of_room = false;
    for (const uint32_t t : missing) {
        if (on_their_way == kMostOnTheirWay) break;
        const uint8_t want = next(t);
        const uint64_t more = bytes_from(textures[t], want), less = bytes_from(textures[t], textures[t].there);
        if (settled + more - less > to_fill) short_of_room = true;          // others have to go first
        if (settled + more - less > to_fill || taken + more > memory) continue;
        plan.fetch.push_back({t, want});
        taken += more;
        settled += more - less;
        ++on_their_way;
    }
    // Nothing is dropped in a hurry, unless somebody waits for the room: then the one that has not been needed for longest.
    std::ranges::stable_sort(too_fine, [&](uint32_t a, uint32_t b) { return textures[a].idle > textures[b].idle; });
    for (const uint32_t t : too_fine) {
        if (on_their_way == kMostOnTheirWay) break;
        if (textures[t].idle < kIdleSeconds && !short_of_room) break;
        const uint8_t want = wanted(t, plan.coarser);
        if (taken + bytes_from(textures[t], want) > memory) continue;
        plan.drop.push_back({t, want});
        taken += bytes_from(textures[t], want);
        ++on_their_way;
    }
    return plan;
}
// book-end: plan
