#include "base/rain_map.h"

#include "base/log.h"
#include "base/rain_rooms.h"
#include "base/share_work.h"

#include <algorithm>
#include <cmath>

namespace {

// Squares looked at for all triangles together: about a second. The night lane
// needs a twentieth of a second. A small file can place a large floor many times.
constexpr uint64_t kMostWork = uint64_t{1} << 26;

bool plain(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// Every square whose middle lies under the triangle: the highest thing over it,
// and the lowest. Returns how many it had to look at.
uint64_t put(RainMap& map, std::vector<float>& lowest, const RainTriangle& p)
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
            const size_t square = static_cast<size_t>(z) * map.size.x + static_cast<size_t>(x);
            const float height = p[0].y + b * (p[1].y - p[0].y) + c * (p[2].y - p[0].y);
            map.squares[square].height = std::max(map.squares[square].height, height);
            lowest[square] = std::min(lowest[square], height);
        }
    }
    return left <= right && top <= bottom ? uint64_t(right - left + 1) * uint64_t(bottom - top + 1) : 0;
}

// book-begin: shelter
// What lies close to each square: how far it is to the next one where rain gets
// clearly lower, and to the next one that is a step higher. All squares within
// reach are asked, the closest first, up to the first that fits. (Handing
// distances on from neighbour to neighbour is quicker and wrong: what I need
// to know may not concern the roof between us.)
struct Way {
    int x, z;
    float metres;               // to the border of that square, not to its middle
};
std::vector<Way> ways_within(float metres, float per_metre)
{
    std::vector<Way> ways;
    const int most = static_cast<int>(std::ceil(metres * per_metre + 0.5f));
    for (int z = -most; z <= most; ++z) {
        for (int x = -most; x <= most; ++x) {
            const float away = (std::sqrt(static_cast<float>(x * x + z * z)) - 0.5f) / per_metre;
            if ((x != 0 || z != 0) && away < metres) ways.push_back({x, z, away});
        }
    }
    std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.metres < b.metres; });
    return ways;
}

void find_neighbours(RainMap& map)
{
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    // A cable is a roof of one square, under which gusts blow. But it is no kerb: a step ends at 40 cm.
    const std::vector<Way> to_shelter = ways_within(kFarthest, map.per_metre), to_step = ways_within(kStepEnds, map.per_metre);
    const auto height = [&](int x, int z) { return map.squares[static_cast<size_t>(z) * map.size.x + x].height; };
    const auto closest = [&](const std::vector<Way>& ways, int x, int z, const auto& fits) {
        const float here = height(x, z);
        for (const Way& w : ways) {
            const int at_x = x + w.x, at_z = z + w.z;
            if (at_x >= 0 && at_z >= 0 && at_x < wide && at_z < high && fits(height(at_x, at_z) - here)) return w.metres;
        }
        return kFarthest;
    };
    // Most squares have nothing lower around them. The lowest within reach, first along x, then along z, tells which.
    const int reach = static_cast<int>(std::ceil(kFarthest * map.per_metre + 0.5f));
    std::vector<float> along(map.squares.size()), lowest(map.squares.size());
    share_work(map.size.y, work_threads(), [&](size_t z) {
        for (int x = 0; x < wide; ++x) {
            float least = 1e30f;
            for (int k = std::max(x - reach, 0); k <= std::min(x + reach, wide - 1); ++k) least = std::min(least, height(k, static_cast<int>(z)));
            along[z * map.size.x + x] = least;
        }
    });
    const auto stored = [](float metres, float most, float as) { return std::lround(std::clamp(metres / most, 0.0f, 1.0f) * as); };
    share_work(map.size.y, work_threads(), [&](size_t row) {
        const int z = static_cast<int>(row);
        float* least = &lowest[row * map.size.x];
        std::fill_n(least, wide, 1e30f);
        for (int k = std::max(z - reach, 0); k <= std::min(z + reach, high - 1); ++k) {
            for (int x = 0; x < wide; ++x) least[x] = std::min(least[x], along[static_cast<size_t>(k) * map.size.x + x]);
        }
        for (int x = 0; x < wide; ++x) {
            RainSquare& square = map.squares[row * map.size.x + x];
            const bool below = least[x] < square.height - 0.3f;
            const float shelter = below ? closest(to_shelter, x, z, [](float rise) { return rise < -0.3f; }) : kFarthest;
            square.shelter = static_cast<uint16_t>(stored(shelter, kFarthest, 65535.0f));
            square.foot = static_cast<uint8_t>(stored(closest(to_step, x, z, [](float rise) { return rise > 0.05f && rise < 0.4f; }), kStepEnds, 255.0f));
        }
    });
}
// book-end: shelter

}   // namespace

std::vector<RainTriangle> rain_triangles(const ModelData& data)
{
    std::vector<bool> bends(data.instances.size());
    for (const NodeData& node : data.nodes) {
        if (node.skin == kNoSkin) continue;
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) bends[node.first_instance + i] = true;
    }
    std::vector<RainTriangle> triangles;
    for (size_t number = 0; number < data.instances.size(); ++number) {
        const Instance& instance = data.instances[number];
        const Primitive& part = data.primitives[instance.primitive];
        if (bends[number] || data.materials[part.material].alpha_mask) continue;
        for (uint32_t i = 0; i + 2 < part.index_count; i += 3) {
            RainTriangle p;
            for (uint32_t k = 0; k < 3; ++k) {
                p[k] = instance.world * glm::vec4(data.vertices[part.first_vertex + data.indices[part.first_index + i + k]].position, 1.0f);
            }
            if (plain(p[0]) && plain(p[1]) && plain(p[2])) triangles.push_back(p);
        }
    }
    return triangles;
}

// book-begin: rain-map
RainMap rain_map_build(const ModelData& data, uint32_t mistake)
{
    const std::vector<RainTriangle> triangles = rain_triangles(data);
    glm::vec2 lo(1e30f), hi(-1e30f);
    for (const RainTriangle& p : triangles) {
        for (const glm::vec3& v : p) {
            lo = glm::min(lo, glm::vec2(v.x, v.z));
            hi = glm::max(hi, glm::vec2(v.x, v.z));
        }
    }
    if (!(lo.x <= hi.x) || !(glm::length(hi - lo) < 1e6f)) return {};
    RainMap map = {.corner = lo};
    const float side = std::max(std::max(hi.x - lo.x, hi.y - lo.y) / static_cast<float>(kMaxRainSquares), 0.05f);
    map.per_metre = 1 / side;
    map.size = glm::clamp(glm::uvec2(glm::ceil((hi - lo) / side)), glm::uvec2(1), glm::uvec2(kMaxRainSquares));
    map.squares.assign(size_t{map.size.x} * map.size.y, {});
    std::vector<float> lowest(map.squares.size(), kNothingBelow);
    uint64_t work = 0;
    for (const RainTriangle& p : triangles) work += work < kMostWork ? put(map, lowest, p) : 0;
    if (work >= kMostWork) {
        log_warn("no rain: too many large surfaces lie above each other to find out where it could fall");
        return {};
    }
    find_neighbours(map);
    if (mistake != kBreakNoWalls && !rain_find_rooms(map, lowest, triangles)) log_warn("rain gets into houses: they have too many large walls to look at them all");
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

float rain_blown_in(const RainSquare& square, float y, float shift, float gusts)
{
    const float lid = square.height - static_cast<float>(square.lid & (kIndoors - 1)) * kLayer;
    if (y < lid && (square.lid & kIndoors) != 0) return 0;
    const float reach = rain_reach((y < lid ? lid : square.height) - y, gusts), share = static_cast<float>(square.shelter) / 65535.0f * kFarthest / reach + shift;
    const float x = std::clamp((share - 0.3f) / 0.7f, 0.0f, 1.0f);
    return 1 - x * x * (3 - 2 * x);
}
