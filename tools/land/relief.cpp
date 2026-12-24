// The shape of the land. Noise makes bumps, and one sees that it does: no hollow of it leads anywhere. Real hills are what
// water has left over. So the land is lifted, and in the same time every drop runs to the lowest neighbour and takes along what it can: the more
// water has gathered and the steeper the way, the deeper it cuts (the stream power law; solved as in Cordonnier and others,
// "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion", 2016). Soil creeps down everywhere and rounds what is left.
#include "land.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>

namespace land {

namespace {

constexpr int kCells = 420;                     // along each side
constexpr float kCell = 30;                     // metres
constexpr int kRounds = 130;
constexpr float kYears = 2.0e5f;                // that one round stands for
constexpr float kCuts = 3.2e-6f;                // how easily the rock gives way
constexpr float kCreeps = 0.075f;               // square metres a year

struct Relief {
    std::vector<float> height = std::vector<float>(static_cast<size_t>(kCells) * kCells);
    std::vector<float> water = height;          // square metres of land that drain through a cell
    std::vector<int> to;                        // the cell each drains to; below 0: over the edge
};

// Where the ground rises, in metres a year. A valley lies before us, behind it hills, and behind these the mountains.
float uplift(float x, float z)
{
    const float north = -z, bent = north + 700 * noise2({x / 2600, 0.5f}, 0, 0, 41);
    const float hills = 0.55f * ramp(900, 2600, bent) + 0.75f * ramp(3000, 5600, bent) + 0.42f * ramp(150, 1500, -bent);
    return 1.45e-4f * (0.08f + hills) * (1 + 0.55f * noise2({x / 1900, z / 1900}, 0, 0, 42));
}

Relief carve()
{
    Relief r;
    const auto cell = [](int x, int z) { return static_cast<size_t>(z) * kCells + static_cast<size_t>(x); };
    const auto place = [](int i) { return (static_cast<float>(i) - kCells / 2) * kCell; };
    for (int z = 0; z < kCells; ++z) for (int x = 0; x < kCells; ++x) r.height[cell(x, z)] = 6 + 5 * fbm2({place(x) / 700, place(z) / 700}, 0, 0, 5, 43);
    std::vector<float> filled(r.height.size());
    std::vector<int> to(r.height.size()), order;
    static constexpr int kNext[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (int round = 0; round < kRounds; ++round) {
        // book-begin: runs
        // From the edge inwards, always the lowest first: so each cell is reached over the lowest pass, and hollows are full.
        using Entry = std::pair<float, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> shore;
        std::ranges::fill(to, -2);
        order.clear();
        for (int i = 0; i < kCells; ++i) {
            for (const size_t edge : {cell(i, 0), cell(i, kCells - 1), cell(0, i), cell(kCells - 1, i)}) {
                if (to[edge] == -1) continue;
                to[edge] = -1, filled[edge] = r.height[edge], shore.push({filled[edge], static_cast<int>(edge)});
            }
        }
        while (!shore.empty()) {
            const auto [level, at] = shore.top();
            shore.pop();
            order.push_back(at);
            const int x = at % kCells, z = at / kCells;
            for (const auto& [dx, dz] : kNext) {
                if (x + dx < 0 || z + dz < 0 || x + dx >= kCells || z + dz >= kCells) continue;
                const size_t next = cell(x + dx, z + dz);
                if (to[next] != -2) continue;
                to[next] = at;
                filled[next] = std::max(level, r.height[next]);
                shore.push({filled[next], static_cast<int>(next)});
            }
        }
        // Of the neighbours that are lower the steepest one gets the water.
        for (const int at : order) {
            if (to[static_cast<size_t>(at)] == -1) continue;
            const int x = at % kCells, z = at / kCells;
            float best = 0;
            for (const auto& [dx, dz] : kNext) {
                const size_t next = cell(x + dx, z + dz);
                const float fall = (filled[static_cast<size_t>(at)] - filled[next]) / (dx && dz ? 1.41421f : 1.0f);
                if (fall > best) best = fall, to[static_cast<size_t>(at)] = static_cast<int>(next);
            }
        }
        std::ranges::fill(r.water, kCell * kCell);
        for (size_t i = order.size(); i-- > 0;) if (const int next = to[static_cast<size_t>(order[i])]; next >= 0) r.water[static_cast<size_t>(next)] += r.water[static_cast<size_t>(order[i])];
        // book-end: runs
        // Each cell sinks towards the one below it, whose new height is known already.
        for (const int at : order) {
            const auto i = static_cast<size_t>(at);
            if (to[i] < 0) continue;
            const auto below = static_cast<size_t>(to[i]);
            const bool aslant = (to[i] % kCells != at % kCells) && (to[i] / kCells != at / kCells);
            const float cut = kYears * kCuts * std::sqrt(r.water[i]) / (aslant ? 1.41421f * kCell : kCell);
            const float lifted = r.height[i] + kYears * uplift(place(at % kCells), place(at / kCells));
            if (lifted > r.height[below]) r.height[i] = (lifted + cut * r.height[below]) / (1 + cut);
        }
        for (int pass = 0; pass < 40; ++pass) {
            const std::vector<float> was = r.height;
            const float part = kCreeps * kYears / 40 / (kCell * kCell);
            for (int z = 1; z + 1 < kCells; ++z) {
                for (int x = 1; x + 1 < kCells; ++x) {
                    const size_t i = cell(x, z);
                    r.height[i] += std::min(part, 0.2f) * (was[i - 1] + was[i + 1] + was[i - kCells] + was[i + kCells] - 4 * was[i]);
                }
            }
        }
    }
    r.to = to;
    return r;
}

const Relief& relief()
{
    static const Relief r = carve();
    return r;
}

// Smooth between the cells, slopes included (Catmull and Rom).
float between(const std::vector<float>& cells, vec2 at)
{
    const vec2 g = glm::clamp(at / kCell + vec2(kCells / 2), vec2(1), vec2(kCells - 3));
    const int x = static_cast<int>(g.x), z = static_cast<int>(g.y);
    const auto weights = [](float t) { return glm::vec4(-t + 2 * t * t - t * t * t, 2 - 5 * t * t + 3 * t * t * t, t + 4 * t * t - 3 * t * t * t, -t * t + t * t * t) * 0.5f; };
    const glm::vec4 wx = weights(g.x - static_cast<float>(x)), wz = weights(g.y - static_cast<float>(z));
    float sum = 0;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) sum += wx[i] * wz[j] * cells[static_cast<size_t>(z + j - 1) * kCells + static_cast<size_t>(x + i - 1)];
    return sum;
}

}   // namespace

float carved_height(vec2 at) { return between(relief().height, at); }
float gathered_water(vec2 at) { return std::max(between(relief().water, at), 0.0f); }

std::vector<std::vector<vec2>> streams(float least)
{
    const Relief& r = relief();
    std::vector<uint8_t> fed(r.water.size(), 0), seen(r.water.size(), 0);
    for (size_t i = 0; i < r.water.size(); ++i) if (r.water[i] >= least && r.to[i] >= 0) fed[static_cast<size_t>(r.to[i])] = 1;
    std::vector<std::vector<vec2>> all;
    for (size_t spring = 0; spring < r.water.size(); ++spring) {
        if (r.water[spring] < least || fed[spring]) continue;
        std::vector<vec2> way;
        for (int at = static_cast<int>(spring); at >= 0; at = r.to[static_cast<size_t>(at)]) {
            way.push_back((vec2(at % kCells, at / kCells) - static_cast<float>(kCells / 2)) * kCell);
            if (std::exchange(seen[static_cast<size_t>(at)], uint8_t{1})) break;        // it has joined another
        }
        // From cell to cell water would run in steps. It bends instead, the more the flatter the land.
        for (int pass = 0; pass < 6; ++pass) for (size_t i = 1; i + 1 < way.size(); ++i) way[i] = 0.25f * way[i - 1] + 0.5f * way[i] + 0.25f * way[i + 1];
        for (size_t i = 1; i + 1 < way.size(); ++i) way[i] += 9.0f * vec2(noise2(way[i] / 75.0f, 0, 0, 44), noise2(way[i] / 75.0f, 0, 0, 45));
        if (way.size() > 6) all.push_back(way);
    }
    return all;
}

}   // namespace land
