// Simple shapes, and the parts that are stored once.
#include "town.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace town {

Rng dice(2412);
bool in_a_world = false;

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
    high = std::max(high, enough_sides(radius, around) / 2);
    std::vector<OutlinePoint> line;
    for (int i = 0; i <= high; ++i) {
        const float a = kPi * (static_cast<float>(i) / static_cast<float>(high) - 0.5f);
        line.push_back({i == 0 || i == high ? 0 : radius * std::cos(a), radius * std::sin(a)});
    }
    return turned(line, around, 1, 1, 1);
}

MeshData blade(float width, float height)
{
    return sheet(1, 1, [=](float u, float v) { return vec3((u - 0.5f) * width * (v > 0.5f ? 0.55f : 1.0f), v * height, 0); }, [](float u, float v) { return vec2(u, v); });
}

namespace {

std::map<std::string, MeshData> fallen;

}   // namespace

bool read_crumpled(const std::filesystem::path& file)
{
    std::ifstream in(file);
    std::string line;
    MeshData* mesh = nullptr;
    size_t vertices = 0;
    while (std::getline(in, line)) {
        if (line.starts_with("thing ")) {           // thing <name of several words> <vertices> <triangles>
            const size_t second = line.rfind(' '), first = line.rfind(' ', second - 1);
            mesh = &fallen[line.substr(6, first - 6)];
            vertices = std::stoul(line.substr(first + 1));
            continue;
        }
        std::istringstream numbers(line);
        if (mesh && mesh->vertices.size() < vertices) {
            Vertex v{};
            numbers >> v.position.x >> v.position.y >> v.position.z >> v.uv.x >> v.uv.y;
            mesh->vertices.push_back(v);
        } else if (mesh) {
            uint32_t a = 0, b = 0, c = 0;
            numbers >> a >> b >> c;
            if (!numbers || std::max({a, b, c}) >= vertices) return false;
            mesh->indices.insert(mesh->indices.end(), {a, b, c});
        }
    }
    if (fallen.empty()) std::printf("cannot read %s\n", file.string().c_str());
    return !fallen.empty();
}

MeshData crumpled(const std::string& name)
{
    const auto it = fallen.find(name);
    if (it != fallen.end()) return it->second;
    std::printf("nothing crumpled is called '%s'\n", name.c_str());
    std::exit(1);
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

int streaked(int mesh, const std::vector<Streak>& streaks)
{
    static std::set<int> known;
    if (known.insert(mesh).second) file().leaves_streaks(mesh, streaks);
    return mesh;
}

int repainted(const std::string& name, int mesh, const char* from, const char* to)
{
    static std::map<std::string, int> known;
    const auto [it, added] = known.try_emplace(name, 0);
    if (added) it->second = file().repainted(name, mesh, from, to);
    return it->second;
}
int combined(const std::string& name, const std::vector<int>& of)
{
    static std::map<std::string, int> known;
    const auto [it, added] = known.try_emplace(name, 0);
    if (added) it->second = file().combined(name, of);
    return it->second;
}

}   // namespace town
