#include "base/rain_map.h"

#include "base/log.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

// Squares looked at for all triangles together: about a second. The night lane
// needs a twentieth of a second. A small file can place a large floor many times.
constexpr uint64_t kMostWork = uint64_t{1} << 26;

bool plain(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// Every square whose middle lies under the triangle. Returns how many it
// had to look at.
uint64_t put(RainMap& map, const glm::vec3 (&p)[3])
{
    glm::vec2 q[3];
    for (int i = 0; i < 3; ++i) q[i] = (glm::vec2(p[i].x, p[i].z) - map.corner) * map.per_metre - 0.5f;
    const float area = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[2].x - q[0].x) * (q[1].y - q[0].y);
    if (std::abs(area) < 1e-9f) return 0;       // seen from above it is a line
    const auto first = [](float a, float b, float c) { return static_cast<int>(std::ceil(std::max(std::min({a, b, c}), 0.0f))); };
    const auto last = [](float a, float b, float c, uint32_t count) { return static_cast<int>(std::floor(std::min(std::max({a, b, c}), static_cast<float>(count) - 1.0f))); };
    const int left = first(q[0].x, q[1].x, q[2].x), right = last(q[0].x, q[1].x, q[2].x, map.size.x);
    const int top = first(q[0].y, q[1].y, q[2].y), bottom = last(q[0].y, q[1].y, q[2].y, map.size.y);
    for (int z = top; z <= bottom; ++z) {
        for (int x = left; x <= right; ++x) {
            const glm::vec2 at(x, z);
            const float b = ((at.x - q[0].x) * (q[2].y - q[0].y) - (q[2].x - q[0].x) * (at.y - q[0].y)) / area;
            const float c = ((q[1].x - q[0].x) * (at.y - q[0].y) - (at.x - q[0].x) * (q[1].y - q[0].y)) / area;
            if (b < 0 || c < 0 || b + c > 1) continue;
            float& height = map.squares[static_cast<size_t>(z) * map.size.x + static_cast<size_t>(x)].height;
            height = std::max(height, p[0].y + b * (p[1].y - p[0].y) + c * (p[2].y - p[0].y));
        }
    }
    return left <= right && top <= bottom ? uint64_t(right - left + 1) * uint64_t(bottom - top + 1) : 0;
}

// book-begin: shelter
// Every square learns from its neighbours where rain gets lower than its own
// roof: twice over the map, there and back, each time from the four
// neighbours that are done already. (Danielsson, "Euclidean Distance
// Mapping", 1980.) What a neighbour knows counts only if it is lower than
// this roof, too.
void find_shelter(RainMap& map)
{
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    std::vector<int> source(map.squares.size(), -1);        // the closest lower square known so far
    const auto far_from = [&](int i, int j) { return glm::length(glm::vec2(i % wide - j % wide, i / wide - j / wide)); };
    const auto ask = [&](int x, int z, int dx, int dz) {
        if (x + dx < 0 || x + dx >= wide || z + dz < 0 || z + dz >= high) return;
        const int i = z * wide + x, beside = (z + dz) * wide + x + dx;
        for (const int j : {beside, source[beside]}) {
            if (j < 0 || !(map.squares[j].height < map.squares[i].height - kClearlyLower)) continue;
            if (source[i] < 0 || far_from(i, j) < far_from(i, source[i])) source[i] = j;
        }
    };
    for (int z = 0; z < high; ++z) {
        for (int x = 0; x < wide; ++x) for (const auto [dx, dz] : {std::pair{-1, 0}, {-1, -1}, {0, -1}, {1, -1}}) ask(x, z, dx, dz);
        for (int x = wide - 1; x >= 0; --x) ask(x, z, 1, 0);
    }
    for (int z = high - 1; z >= 0; --z) {
        for (int x = wide - 1; x >= 0; --x) for (const auto [dx, dz] : {std::pair{1, 0}, {1, 1}, {0, 1}, {-1, 1}}) ask(x, z, dx, dz);
        for (int x = 0; x < wide; ++x) ask(x, z, -1, 0);
    }
    for (int i = 0; i < wide * high; ++i) {
        // To the border of that square, not to its middle.
        map.squares[i].shelter = source[i] < 0 ? kMostShelter : std::min(std::max(far_from(i, source[i]) - 0.5f, 0.0f) / map.per_metre, kMostShelter);
    }
}
// book-end: shelter

}   // namespace

// book-begin: rain-map
RainMap rain_map_build(const ModelData& data)
{
    std::vector<bool> bends(data.instances.size());
    for (const NodeData& node : data.nodes) {
        if (node.skin == kNoSkin) continue;
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) bends[node.first_instance + i] = true;
    }
    const auto each_triangle = [&](const auto& use) {
        for (size_t number = 0; number < data.instances.size(); ++number) {
            const Instance& instance = data.instances[number];
            const Primitive& part = data.primitives[instance.primitive];
            if (bends[number] || data.materials[part.material].alpha_mask) continue;
            for (uint32_t i = 0; i + 2 < part.index_count; i += 3) {
                glm::vec3 p[3];
                for (uint32_t k = 0; k < 3; ++k) {
                    p[k] = instance.world * glm::vec4(data.vertices[part.first_vertex + data.indices[part.first_index + i + k]].position, 1.0f);
                }
                if (plain(p[0]) && plain(p[1]) && plain(p[2])) use(p);
            }
        }
    };
    glm::vec2 lo(1e30f), hi(-1e30f);
    each_triangle([&](const glm::vec3 (&p)[3]) {
        for (const glm::vec3& v : p) {
            lo = glm::min(lo, glm::vec2(v.x, v.z));
            hi = glm::max(hi, glm::vec2(v.x, v.z));
        }
    });
    if (!(lo.x <= hi.x) || !(glm::length(hi - lo) < 1e6f)) return {};
    RainMap map = {.corner = lo};
    const float side = std::max(std::max(hi.x - lo.x, hi.y - lo.y) / static_cast<float>(kMaxRainSquares), 0.05f);
    map.per_metre = 1 / side;
    map.size = glm::clamp(glm::uvec2(glm::ceil((hi - lo) / side)), glm::uvec2(1), glm::uvec2(kMaxRainSquares));
    map.squares.assign(size_t{map.size.x} * map.size.y, {});
    uint64_t work = 0;
    each_triangle([&](const glm::vec3 (&p)[3]) { work += work < kMostWork ? put(map, p) : 0; });
    if (work >= kMostWork) {
        log_warn("no rain: too many large surfaces lie above each other to find out where it could fall");
        return {};
    }
    find_shelter(map);
    return map;
}
// book-end: rain-map

bool open_to_sky(const RainMap& map, glm::vec3 at)
{
    const glm::vec2 place = (glm::vec2(at.x, at.z) - map.corner) * map.per_metre;
    if (!(place.x >= 0 && place.y >= 0 && place.x < static_cast<float>(map.size.x) && place.y < static_cast<float>(map.size.y))) return false;
    // A little below the surface still counts: ground is not level within a square.
    return at.y > map.squares[static_cast<size_t>(place.y) * map.size.x + static_cast<size_t>(place.x)].height - 0.03f;
}
