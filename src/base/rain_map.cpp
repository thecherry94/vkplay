#include "base/rain_map.h"

#include "base/log.h"
#include "base/rain_rooms.h"
#include "base/share_work.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <mutex>

namespace {

// Squares looked at for all triangles together: about a second. The night lane
// needs a twentieth of a second. A small file can place a large floor many times.
constexpr uint64_t kMostWork = uint64_t{1} << 26;

// Several threads put their triangles down at the same time. Which of them comes first
// does not matter: the highest stays the highest.
template <typename Better>
void improve(float& stored, float value, const Better& better)
{
    std::atomic_ref<float> shared(stored);
    float was = shared.load(std::memory_order_relaxed);
    while (better(value, was) && !shared.compare_exchange_weak(was, value, std::memory_order_relaxed)) {}
}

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
            improve(map.squares[square].height, height, std::greater<>());
            improve(lowest[square], height, std::less<>());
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

// The best height in the rectangle that holds all these ways from a square: first of
// each row, then of these. Written so that the processor does several squares at once.
template <typename Best>
std::vector<float> best_within(const RainMap& map, const std::vector<Way>& ways, const Best& best)
{
    int reach = 0;
    for (const Way& w : ways) reach = std::max(reach, std::abs(w.x));
    const int wide = static_cast<int>(map.size.x), high = static_cast<int>(map.size.y);
    std::vector<float> along(map.squares.size()), all(map.squares.size());
    share_work(map.size.y, work_threads(), [&](uint32_t z) {
        std::vector<float> heights(wide);
        for (int x = 0; x < wide; ++x) heights[x] = map.squares[size_t{z} * map.size.x + x].height;
        float* row = &along[size_t{z} * map.size.x];
        std::copy(heights.begin(), heights.end(), row);
        for (int k = 1; k <= std::min(reach, wide - 1); ++k) {
            for (int x = 0; x < wide - k; ++x) row[x] = best(row[x], heights[x + k]);
            for (int x = k; x < wide; ++x) row[x] = best(row[x], heights[x - k]);
        }
    });
    share_work(map.size.y, work_threads(), [&](uint32_t row) {
        const int z = static_cast<int>(row);
        float* to = &all[size_t{row} * map.size.x];
        std::copy_n(&along[size_t{row} * map.size.x], wide, to);
        for (int k = std::max(z - reach, 0); k <= std::min(z + reach, high - 1); ++k) {
            const float* from = &along[static_cast<size_t>(k) * map.size.x];
            for (int x = 0; x < wide; ++x) to[x] = best(to[x], from[x]);
        }
    });
    return all;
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
    // Most squares have nothing lower around them, and nothing higher. The lowest and the highest within reach tell which.
    const std::vector<float> lowest = best_within(map, to_shelter, [](float a, float b) { return std::min(a, b); });
    const std::vector<float> highest = best_within(map, to_step, [](float a, float b) { return std::max(a, b); });
    const auto stored = [](float metres, float most, float as) { return std::lround(std::clamp(metres / most, 0.0f, 1.0f) * as); };
    share_work(map.size.y, work_threads(), [&](uint32_t row) {
        for (int x = 0, z = static_cast<int>(row); x < wide; ++x) {
            const size_t number = size_t{row} * map.size.x + x;
            RainSquare& square = map.squares[number];
            const float shelter = lowest[number] < square.height - 0.3f ? closest(to_shelter, x, z, [](float rise) { return rise < -0.3f; }) : kFarthest;
            const float foot = highest[number] > square.height + 0.04f ? closest(to_step, x, z, [](float rise) { return rise > 0.05f && rise < 0.4f; }) : kFarthest;
            square.shelter = static_cast<uint16_t>(stored(shelter, kFarthest, 65535.0f));
            square.foot = static_cast<uint8_t>(stored(foot, kStepEnds, 255.0f));
        }
    });
}
// book-end: shelter

}   // namespace

RainTriangles::RainTriangles(const ModelData& data, bool also_sheltered) : data_(data)
{
    std::vector<bool> bends(data.instances.size());
    for (const NodeData& node : data.nodes) {
        if (node.skin == kNoSkin) continue;
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) bends[node.first_instance + i] = true;
    }
    for (uint32_t number = 0; number < data.instances.size(); ++number) {
        const Primitive& part = data.primitives[data.instances[number].primitive];
        const MaterialData& material = data.materials[part.material];
        if (!bends[number] && !data.instances[number].reserved && !material.alpha_mask && (!material.sheltered || also_sheltered) && part.index_count >= 3) objects_.push_back(number);
    }
}

// book-begin: rain-map
RainMap rain_map_build(const ModelData& data, uint32_t mistake)
{
    const RainTriangles triangles(data, mistake == kBreakFarCounts);
    glm::vec2 lo(1e30f), hi(-1e30f);
    std::mutex both;
    share_work(triangles.objects(), work_threads(), [&](uint32_t object) {
        glm::vec2 low(1e30f), high(-1e30f);
        triangles.of(object, [&](const RainTriangle& p) {
            for (const glm::vec3& v : p) {
                low = glm::min(low, glm::vec2(v.x, v.z));
                high = glm::max(high, glm::vec2(v.x, v.z));
            }
        });
        const std::lock_guard lock(both);
        lo = glm::min(lo, low);
        hi = glm::max(hi, high);
    });
    if (!(lo.x <= hi.x) || !(glm::length(hi - lo) < 1e6f)) return {};
    RainMap map = {.corner = lo};
    const float side = std::max(std::max(hi.x - lo.x, hi.y - lo.y) / static_cast<float>(kMaxRainSquares), 0.05f);
    map.per_metre = 1 / side;
    map.size = glm::clamp(glm::uvec2(glm::ceil((hi - lo) / side)), glm::uvec2(1), glm::uvec2(kMaxRainSquares));
    map.squares.assign(size_t{map.size.x} * map.size.y, {});
    std::vector<float> lowest(map.squares.size(), kNothingBelow);
    std::atomic<uint64_t> work = 0;
    share_work(triangles.objects(), work_threads(), [&](uint32_t object) {
        uint64_t own = work;                    // and what the others have done so far
        const uint64_t before = own;
        triangles.of(object, [&](const RainTriangle& p) { own += own < kMostWork ? put(map, lowest, p) : 0; });
        work += own - before;
    });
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
