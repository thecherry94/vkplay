#include "game/fight.h"

#include <algorithm>
#include <cmath>

namespace {

// Which rocks may be too close to a new one: cubes so large that only the neighbours of its own matter.
class Placed {
public:
    bool room_for(const glm::dvec3& place, float size) const
    {
        const glm::ivec3 at = cube(place);
        for (int z = std::max(at.z - 1, 0); z <= std::min(at.z + 1, kCount.z - 1); ++z)
            for (int y = std::max(at.y - 1, 0); y <= std::min(at.y + 1, kCount.y - 1); ++y)
                for (int x = std::max(at.x - 1, 0); x <= std::min(at.x + 1, kCount.x - 1); ++x)
                    for (const Rock& other : cubes_[number({x, y, z})])
                        if (glm::length(other.place - place) < static_cast<double>(size) + other.size + kRockGap) return false;
        return true;
    }
    void add(const Rock& rock) { cubes_[number(cube(rock.place))].push_back(rock); }

private:
    static constexpr double kCube = 2 * 200 + kRockGap;
    static constexpr glm::ivec3 kCount = {48, 10, 48};
    static glm::ivec3 cube(const glm::dvec3& p) { return glm::min(glm::ivec3((p + kFieldHalf) / kCube), kCount - 1); }
    static size_t number(const glm::ivec3& c) { return static_cast<size_t>((c.z * kCount.y + c.y) * kCount.x + c.x); }
    std::vector<std::vector<Rock>> cubes_ = std::vector<std::vector<Rock>>(static_cast<size_t>(kCount.x * kCount.y * kCount.z));
};

bool stays_free(const glm::dvec3& place, float size)
{
    return glm::length(place - kStart) >= kStartFree + static_cast<double>(size) && glm::length(place - kStation) >= kStationFree + static_cast<double>(size);
}

}   // namespace

std::vector<glm::dvec3> field_clumps(uint64_t seed)
{
    uint64_t chance = seed ^ 0xc1u;
    const glm::dvec3 room = kFieldHalf - kClumpRadius;
    for (;;) {
        std::vector<glm::dvec3> clumps = {kNearestClump};
        for (int tries = 0; tries < 1000 && clumps.size() < static_cast<size_t>(kClumps); ++tries) {
            const double x = chance_in(chance, -room.x, room.x), y = chance_in(chance, -room.y, room.y), z = chance_in(chance, -room.z, room.z);
            const glm::dvec3 at = {x, y, z};
            const bool apart = std::all_of(clumps.begin(), clumps.end(), [&](const glm::dvec3& c) { return glm::length(at - c) > 2 * kClumpRadius + 200; });
            if (apart && glm::length(at - kStation) > kClumpRadius + kStationFree && glm::length(at - kStart) > kClumpRadius + kStartFree) clumps.push_back(at);
        }
        if (clumps.size() == static_cast<size_t>(kClumps)) return clumps;
    }
}

std::vector<Rock> rocks_scatter(uint64_t seed, uint32_t count)
{
    const std::vector<glm::dvec3> clumps = field_clumps(seed);
    uint64_t chance = seed;
    // Many small ones and few large ones: half are smaller than 4 m, one in 25 larger than 50. The large ones first, as long as there is room.
    std::vector<float> sizes(count);
    for (float& size : sizes) size = static_cast<float>(2 / (1 - chance_share(chance) * 0.99));
    std::sort(sizes.begin(), sizes.end(), std::greater<>());

    Placed placed;
    std::vector<Rock> rocks;
    rocks.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Rock rock;
        rock.size = sizes[i];
        for (int tries = 0;; ++tries) {
            // 17 of 20 belong to a clump, each clump in its turn, and are denser towards its middle.
            if (i % 20 < 17) {
                const glm::dvec3 in = chance_ball(chance);
                rock.place = clumps[(i / 20 * 17 + i % 20) % clumps.size()] + in * (std::sqrt(glm::length(in)) * kClumpRadius);
            } else {
                const double x = chance_in(chance, -1, 1), y = chance_in(chance, -1, 1), z = chance_in(chance, -1, 1);
                rock.place = glm::dvec3(x, y, z) * kFieldHalf;
            }
            if (stays_free(rock.place, rock.size) && placed.room_for(rock.place, rock.size)) break;
            if (tries >= 200) rock.size = std::max(2.0f, rock.size / 2), tries = 0;      // no room for one so large
        }
        rock.shape = static_cast<uint32_t>(chance_next(chance) >> 32);
        // Evenly among all rotations: a point on the ball in four dimensions.
        glm::dvec4 q;
        double square = 0;
        do {
            for (int k = 0; k < 4; ++k) q[k] = chance_in(chance, -1, 1);
            square = glm::dot(q, q);
        } while (square > 1 || square < 0.01);
        rock.turned = glm::quat(glm::normalize(glm::dquat(q.w, q.x, q.y, q.z)));
        placed.add(rock);
        rocks.push_back(rock);
    }
    return rocks;
}
