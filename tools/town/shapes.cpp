// Simple shapes, and the parts that are stored once.
#include "town.h"

#include <cmath>
#include <map>

namespace town {

Rng dice(2412);

MeshData cuboid(vec3 size, float uv)
{
    MeshData all;
    for (const mat4& face : {mat4(1), turn_y(90), turn_y(180), turn_y(270), turn(90, {1, 0, 0}), turn(-90, {1, 0, 0})}) {
        const vec3 s = glm::abs(glm::mat3(glm::transpose(face)) * size);
        append(all, moved(sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * s.x, (v - 0.5f) * s.y, s.z / 2); },
                                [=](float u, float v) { return vec2(u * s.x, (1 - v) * s.y) / uv; }), face));
    }
    return all;
}

MeshData shell(vec3 size, float uv, bool front, bool lid)
{
    MeshData all;
    const vec2 shift = anywhere();
    const auto wall = [&](float width, float angle, float out) {
        append(all, moved(sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * width, v * size.y, out); },
                                [=](float u, float v) { return shift + vec2(u * width, -v * size.y) / uv; }), turn_y(angle)));
    };
    if (front) wall(size.x, 0, size.z / 2);
    wall(size.z, 90, size.x / 2), wall(size.x, 180, size.z / 2), wall(size.z, 270, size.x / 2);
    if (lid) append(all, sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * size.x, size.y, (0.5f - v) * size.z); }, [=](float u, float v) { return vec2(u * size.x, v * size.z) / uv; }));
    return all;
}

MeshData ball(float radius, int around, int high)
{
    std::vector<OutlinePoint> line;
    for (int i = 0; i <= high; ++i) {
        const float a = kPi * (static_cast<float>(i) / static_cast<float>(high) - 0.5f);
        line.push_back({i == 0 || i == high ? 0 : radius * std::cos(a), radius * std::sin(a)});
    }
    return turned(line, around, 1, 1, 1);
}

MeshData curtain(float width, float height, int folds, float depth, uint32_t seed, vec2 uv0, vec2 uv1)
{
    return sheet(folds * 6, 5, [=](float u, float v) {
        const float down = 1 - v, wave = std::sin(u * static_cast<float>(folds) * 2 * kPi + 1.3f * noise2({u * 4, down}, 0, 0, seed));
        return vec3(u * width, -down * height, depth * wave * (0.45f + 0.55f * down) + 0.6f * depth * noise2({u * 3, down * 2}, 0, 0, seed + 1) * down);
    }, [=](float u, float v) { return glm::mix(uv0, uv1, vec2(u, 1 - v)); });
}

int once(const std::string& name, const std::function<void(Parts&)>& make)
{
    static std::map<std::string, int> known;
    if (const auto it = known.find(name); it != known.end()) return it->second;
    Parts parts;
    make(parts);
    return known[name] = file().mesh(name, parts);
}

}   // namespace town
