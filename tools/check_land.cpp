// Checks "open land" (tools/land/) without a GPU, on what is stored: two thousand million triangles cannot be looked at one by one.
//   check_land <land.gltf> [--catch gap|twice|floats|blocked|thin|heavy|inside_out|loose|stone_up|stones_meet|stumble|bare|no_twig|sunk|overgrown|sown|hangs|no_wall|gate_shut]
// --catch damages the scene first; then something must be noticed.
#include "scene_checks.h"

#include "base/growing.h"
#include "base/sway.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <numeric>
#include <set>
#include <unordered_map>
#include <utility>

using glm::mat4, glm::vec2, glm::vec3;

namespace {

constexpr size_t kMostStored = 8'000'000;       // for the sake of memory: compact_triangles.h can hold 8,388,608, and what the wind bends is not among them
constexpr size_t kMostObjects = 240'000;         // each takes 850 bytes on the card. 10,000 more than before there was a hamlet: 8 MiB and 0.01 ms
const std::string kTrees[] = {"lime", "oak", "birch", "spruce", "bush"};

bool is_tree(const std::string& name) { return std::ranges::find(kTrees, name) != std::end(kTrees); }
const Primitive& first_part(const ModelData& m, const NodeData& n) { return m.primitives[m.meshes[n.mesh].first_primitive]; }

struct Ground {
    RayScene scene, bank;                   // bank: a finer piece of shore, which lies on the ground (lake.cpp)
    float operator()(vec2 at) const
    {
        const RayHit hit = ray_nearest(scene, {at.x, 3000, at.y}, {0, -1, 0}, 0, 6000);
        if (!hit.found) problem("there is no ground at ({:.1f}, {:.1f})", at.x, at.y);
        else if (!hit.front) problem("the ground is inside out at ({:.1f}, {:.1f})", at.x, at.y);
        const RayHit finer = ray_nearest(bank, {at.x, 3000, at.y}, {0, -1, 0}, 0, 6000);
        return 3000 - (finer.found ? std::min(finer.t, hit.t) : hit.t);
    }
};
Ground ground_of(const ModelData& m)
{
    const auto scene_of = [&](const char* name) {
        const auto node = std::ranges::find(m.nodes, name, &NodeData::name);
        return node == m.nodes.end() ? RayScene() : ray_scene_build(m, node->first_instance, node->first_instance + m.meshes[node->mesh].primitive_count);
    };
    return {scene_of("ground"), scene_of("bank")};
}

void check_cost(const ModelData& m)
{
    size_t stored = 0;
    for (const Primitive& p : m.primitives) stored += p.index_count / 3;
    log_info("{} triangles stored, {} placed, {} objects", stored, placed_triangles(m), m.instances.size());
    if (stored > kMostStored) problem("{} triangles are stored, more than {}", stored, kMostStored);
    if (m.instances.size() > kMostObjects) problem("{} objects are more than {}", m.instances.size(), kMostObjects);
}

// book-begin: loose
// Which vertices of a part hang together, by triangles or because they lie in the same place: for each the number of its piece.
struct Pieces {
    std::vector<uint32_t> above;            // union-find
    uint32_t of(uint32_t i)
    {
        while (above[i] != i) i = above[i] = above[above[i]];
        return i;
    }
    void join(uint32_t a, uint32_t b) { above[of(a)] = of(b); }
};
Pieces pieces_of(const ModelData& m, const Primitive& p)
{
    Pieces pieces;
    pieces.above.resize(p.vertex_count);
    std::iota(pieces.above.begin(), pieces.above.end(), 0u);
    std::map<std::array<float, 3>, uint32_t> there;
    for (uint32_t v = 0; v < p.vertex_count; ++v) {
        const vec3 at = m.vertices[p.first_vertex + v].position;
        const auto [first, isnew] = there.try_emplace({at.x, at.y, at.z}, v);
        if (!isnew) pieces.join(v, first->second);
    }
    for (uint32_t i = 0; i < p.index_count; i += 3) for (uint32_t k = 1; k < 3; ++k) pieces.join(m.indices[p.first_index + i], m.indices[p.first_index + i + k]);
    return pieces;
}

float away_from_triangle(vec3 p, vec3 a, vec3 b, vec3 c)
{
    const vec3 ab = b - a, ac = c - a, n = glm::cross(ab, ac), ap = p - a;
    const auto to_edge = [&](vec3 from, vec3 way) { return glm::distance(p, from + way * std::clamp(glm::dot(p - from, way) / std::max(glm::dot(way, way), 1e-12f), 0.0f, 1.0f)); };
    const float nn = glm::dot(n, n), u = nn > 0 ? glm::dot(glm::cross(ap, ac), n) / nn : -1, v = nn > 0 ? glm::dot(glm::cross(ab, ap), n) / nn : -1;
    if (u >= 0 && v >= 0 && u + v <= 1) return std::abs(glm::dot(ap, n)) / std::sqrt(nn);
    return std::min({to_edge(a, ab), to_edge(a, ac), to_edge(b, c - b)});
}

// A plant is made of pieces that are put onto each other: a stalk, twigs, grains. Every piece has to hang on something that hangs on something ... that stands
// on the ground. Two millimetres are touching. Of the squares one looks at from close by.
void check_plants(const ModelData& m)
{
    constexpr float kTouch = 0.002f, kCell = 0.02f;
    size_t looked_at = 0, loose = 0;
    for (const MeshRange& mesh : m.meshes) {
        if (mesh.windy != Windy::Grass || mesh.primitive_count != 1) continue;
        const Primitive& p = m.primitives[mesh.first_primitive];
        const auto at = [&](uint32_t v) { return m.vertices[p.first_vertex + v].position; };
        Pieces pieces = pieces_of(m, p);
        std::vector<float> lowest(p.vertex_count, 1e9f);
        for (uint32_t v = 0; v < p.vertex_count; ++v) lowest[pieces.of(v)] = std::min(lowest[pieces.of(v)], at(v).y);
        // Triangles by cells of two centimetres. They are slim: points along the longest side find all cells but the neighbours.
        const auto cell = [](vec3 v) { return glm::ivec3(glm::floor(v / kCell)); };
        const auto key = [](glm::ivec3 c) { return (static_cast<uint64_t>(c.x + 1000) << 40) | (static_cast<uint64_t>(c.y + 1000) << 20) | static_cast<uint64_t>(c.z + 1000); };
        std::unordered_map<uint64_t, std::vector<uint32_t>> cells;
        const auto corner = [&](uint32_t i) { return m.indices[p.first_index + i]; };
        for (uint32_t i = 0; i < p.index_count; i += 3) {
            const vec3 a = at(corner(i)), b = at(corner(i + 1)), c = at(corner(i + 2));
            const float ab = glm::distance(a, b), bc = glm::distance(b, c), ca = glm::distance(c, a);
            const auto [from, to] = ab >= bc && ab >= ca ? std::pair{a, b} : bc >= ca ? std::pair{b, c} : std::pair{c, a};
            const int points = static_cast<int>(glm::distance(from, to) / (0.5f * kCell)) + 1;
            for (int k = 0; k <= points; ++k) {
                std::vector<uint32_t>& list = cells[key(cell(glm::mix(from, to, static_cast<float>(k) / static_cast<float>(points))))];
                if (list.empty() || list.back() != i) list.push_back(i);
            }
        }
        const auto stands = [&](uint32_t piece) { return lowest[piece] < 0.01f; };
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            if (stands(pieces.of(v))) continue;
            const glm::ivec3 here = cell(at(v));
            for (int n = 0; n < 27; ++n) {
                const auto found = cells.find(key(here + glm::ivec3(n % 3 - 1, n / 3 % 3 - 1, n / 9 - 1)));
                if (found == cells.end()) continue;
                for (const uint32_t i : found->second) {
                    const uint32_t mine = pieces.of(v), other = pieces.of(corner(i));
                    if (mine == other || away_from_triangle(at(v), at(corner(i)), at(corner(i + 1)), at(corner(i + 2))) > kTouch) continue;
                    const float low = std::min(lowest[mine], lowest[other]);
                    pieces.join(mine, other);
                    lowest[pieces.of(mine)] = low;
                }
            }
        }
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            if (pieces.of(v) != v) continue;
            ++looked_at;
            if (!stands(v) && ++loose <= 6) problem("a piece of a plant hangs in the air, {:.2f} m above the ground, in the square of meadow {}", lowest[v], &mesh - m.meshes.data());
        }
    }
    log_info("{} plants stand by themselves, {} pieces are loose", looked_at - loose, loose);
}
// book-end: loose

// book-begin: carpet
// Meadow and lawns are laid in squares of 1, 2, 4 and 8 metres. On a map with cells of half a metre none may be missing between others, and none may lie on another.
void check_carpet(const ModelData& m)
{
    constexpr float kCell = 0.5f;
    constexpr int kWide = 1400, kHigh = 2800;
    const vec2 corner(-350, -1050);
    std::vector<uint8_t> squares(static_cast<size_t>(kWide) * kHigh, 0), covered = squares, sown = squares;      // sown: beside crops, whose squares lie askew, the ground may show
    for (const NodeData& n : m.nodes) {
        const bool mown = n.name == "mown grass", trodden = n.name == "short grass" || mown;
        if (n.name == "crop") {
            const vec2 at = (vec2(n.world[3].x, n.world[3].z) - corner) / kCell;
            const Primitive& p = first_part(m, n);
            const float reach = 0.7f * (p.max.x - p.min.x) / kCell;
            for (int z = std::max(static_cast<int>(at.y - reach), 0); z <= std::min(static_cast<int>(at.y + reach), kHigh - 1); ++z) {
                for (int x = std::max(static_cast<int>(at.x - reach), 0); x <= std::min(static_cast<int>(at.x + reach), kWide - 1); ++x) sown[static_cast<size_t>(z) * kWide + static_cast<size_t>(x)] = 1;
            }
            continue;
        }
        if (n.name == "farmhouse" || n.name == "barn" || n.name == "shed" || n.name == "church") {        // what lies under a roof
            glm::vec3 lo(1e9f), hi(-1e9f);
            const MeshRange& mesh = m.meshes[n.mesh];
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) lo = glm::min(lo, m.primitives[mesh.first_primitive + k].min), hi = glm::max(hi, m.primitives[mesh.first_primitive + k].max);
            for (float z = lo.z; z <= hi.z; z += 0.5f * kCell) {
                for (float x = lo.x; x <= hi.x; x += 0.5f * kCell) {
                    const vec3 w = n.world * glm::vec4(x, 0, z, 1);
                    const vec2 at = (vec2(w.x, w.z) - corner) / kCell;
                    if (at.x >= 0 && at.y >= 0 && at.x < kWide && at.y < kHigh) covered[static_cast<size_t>(at.y) * kWide + static_cast<size_t>(at.x)] = 1;
                }
            }
            continue;
        }
        if (n.name == "grass row") {                    // stands along the foot of a wall
            for (float x = -0.75f; x <= 0.75f; x += 0.15f) {
                for (const float z : {-0.35f, 0.0f, 0.35f}) {
                    const vec3 w = n.world * glm::vec4(x, 0, z, 1);
                    const vec2 at = (vec2(w.x, w.z) - corner) / kCell;
                    if (at.x >= 0 && at.y >= 0 && at.x < kWide && at.y < kHigh) covered[static_cast<size_t>(at.y) * kWide + static_cast<size_t>(at.x)] = 1;
                }
            }
            continue;
        }
        const bool way = n.name == "track" || n.name == "road" || n.name == "yard" || n.name == "garden";
        if (n.name != "meadow" && !trodden && !way) continue;
        if (way) {
            const MeshRange& mesh = m.meshes[n.mesh];
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
                const Primitive& p = m.primitives[mesh.first_primitive + k];
                for (uint32_t i = 0; i < p.index_count; i += 3) {
                    vec2 c[3];
                    for (uint32_t j = 0; j < 3; ++j) { const vec3 at = m.vertices[p.first_vertex + m.indices[p.first_index + i + j]].position; c[j] = (vec2(at.x, at.z) - corner) / kCell; }
                    const int steps = std::min(static_cast<int>(1.5f * std::max(glm::distance(c[0], c[1]), glm::distance(c[0], c[2]))) + 1, 40);
                    for (int a = 0; a <= steps; ++a) {
                        for (int b = 0; a + b <= steps; ++b) {
                            const vec2 at = c[0] + ((c[1] - c[0]) * static_cast<float>(a) + (c[2] - c[0]) * static_cast<float>(b)) / static_cast<float>(steps);
                            if (at.x >= 0 && at.y >= 0 && at.x < kWide && at.y < kHigh) covered[static_cast<size_t>(at.y) * kWide + static_cast<size_t>(at.x)] = 1;
                        }
                    }
                }
            }
            continue;
        }
        const Primitive& p = first_part(m, n);
        const float reach = p.max.x - p.min.x, size = reach < 2.05f ? 1.0f : reach < 3.6f ? 2.0f : reach < 6.5f ? 4.0f : 8.0f;       // blades lean over the edge
        const glm::mat2 back = glm::inverse(glm::mat2(n.world[0].x, n.world[0].z, n.world[2].x, n.world[2].z));       // seen from above; lean and slope do not move the feet sideways
        const vec2 at(n.world[3].x, n.world[3].z), low = (at - 0.75f * size - corner) / kCell, high = (at + 0.75f * size - corner) / kCell;
        for (int z = std::max(static_cast<int>(low.y), 0); z <= std::min(static_cast<int>(high.y), kHigh - 1); ++z) {
            for (int x = std::max(static_cast<int>(low.x), 0); x <= std::min(static_cast<int>(high.x), kWide - 1); ++x) {
                const vec2 cell = corner + (vec2(x, z) + 0.5f) * kCell;
                const vec2 inside = back * (cell - at);
                if (std::abs(inside.x) > size / 2 + 0.01f || std::abs(inside.y) > size / 2 + 0.01f) continue;
                const size_t i = static_cast<size_t>(z) * kWide + static_cast<size_t>(x);
                covered[i] = 1;
                if (!trodden) squares[i] = static_cast<uint8_t>(std::min(squares[i] + 1, 9));
            }
        }
    }
    size_t area = 0, twice = 0, holes = 0;
    for (int z = 0; z < kHigh; ++z) {
        for (int x = 0; x < kWide; ++x) {
            const size_t i = static_cast<size_t>(z) * kWide + static_cast<size_t>(x);
            area += covered[i];
            if (squares[i] > 1 && ++twice <= 3) problem("meadow lies on meadow at ({:.1f}, {:.1f})", corner.x + kCell * static_cast<float>(x), corner.y + kCell * static_cast<float>(z));
            if (covered[i] || sown[i]) continue;
            // A hole has meadow within three metres on all four sides, and is more than a single cell: half a metre is what leaves lean over.
            int sides = 0;
            bool alone = true;
            for (const auto& [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                for (int s = 1; s <= 6; ++s) {
                    const int px = x + s * dx, pz = z + s * dz;
                    if (px < 0 || pz < 0 || px >= kWide || pz >= kHigh) break;
                    alone = alone && (s > 1 || covered[static_cast<size_t>(pz) * kWide + static_cast<size_t>(px)]);
                    if (covered[static_cast<size_t>(pz) * kWide + static_cast<size_t>(px)]) {
                        ++sides;
                        break;
                    }
                }
            }
            if (sides == 4 && !alone && ++holes <= 3) problem("a hole in the meadow at ({:.1f}, {:.1f})", corner.x + kCell * static_cast<float>(x), corner.y + kCell * static_cast<float>(z));
        }
    }
    log_info("{:.0f} square metres of meadow, {:.2f} missing, {:.2f} twice", static_cast<double>(area) * kCell * kCell, static_cast<double>(holes) * kCell * kCell, static_cast<double>(twice) * kCell * kCell);
    if (area < 100000) problem("the meadow is too small");
}
// book-end: carpet

// What stands does so on the ground: a tree a hand's breadth in it, a house on a foundation that reaches it at every corner.
void check_standing(const ModelData& m, const Ground& ground)
{
    size_t looked = 0;
    for (const NodeData& n : m.nodes) {
        const vec3 foot = n.world[3];
        if (is_tree(n.name) || n.name == "wood" || n.name == "bale") {
            const float above = foot.y - ground({foot.x, foot.z}) - (n.name == "bale" ? 0.66f : 0.0f);
            if (above < -0.45f || above > 0.12f) problem("{} at ({:.1f}, {:.1f}) stands {:.2f} m above the ground", n.name, foot.x, foot.z, above);
        } else if (n.name == "house" || n.name == "farmhouse") {
            const Primitive& p = first_part(m, n);
            for (int c = 0; c < 4; ++c) {
                const vec3 at(n.world * glm::vec4(c & 1 ? p.max.x : p.min.x, 0, c & 2 ? p.max.z : p.min.z, 1));
                const float above = at.y - ground({at.x, at.z});
                if (above > 1.45f || above < -0.9f) problem("a house at ({:.1f}, {:.1f}): a corner is {:.2f} m above the ground", foot.x, foot.z, above);
            }
        } else {
            continue;
        }
        ++looked;
    }
    log_info("{} things stand on the ground", looked);
}

// A road lies on the ground, by a few centimetres, and nothing grows on it but at its rim.
void check_roads(const ModelData& m, const Ground& ground)
{
    constexpr float kCell = 0.25f;
    std::set<std::pair<int, int>> asphalt, yards;
    size_t looked = 0;
    for (const NodeData& n : m.nodes) {
        if (n.name != "road" && n.name != "yard" && n.name != "garden") continue;
        auto& into = n.name == "road" ? asphalt : yards;
        const MeshRange& mesh = m.meshes[n.mesh];
        for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
            const Primitive& p = m.primitives[mesh.first_primitive + k];
            if (m.materials[p.material].name != "road" && n.name == "road") continue;
            const auto rim = [&](const ModelVertex& v) { return std::abs(v.u - 0.5f) * 5.9f - 2.3f; };          // road_floor in tools/land/road.cpp
            for (uint32_t i = 0; i < p.index_count; i += 3) {
                const ModelVertex* c[3];
                for (uint32_t j = 0; j < 3; ++j) c[j] = &m.vertices[p.first_vertex + m.indices[p.first_index + i + j]];
                if (n.name == "road" && std::max({rim(*c[0]), rim(*c[1]), rim(*c[2])}) > 0) continue;
                const vec3 a = c[0]->position, b = c[1]->position - a, d = c[2]->position - a, middle = a + (b + d) / 3.0f;
                if (n.name == "road" && ++looked % 7 == 0) if (const float above = middle.y - ground({middle.x, middle.z}); above < 0.004f || above > 0.2f) problem("a road lies {:.2f} m above the ground at ({:.1f}, {:.1f})", above, middle.x, middle.z);
                const int steps = std::min(static_cast<int>(2 * std::max(glm::length(b), glm::length(d)) / kCell) + 1, 60);
                for (int x = 0; x <= steps; ++x) for (int y = 0; x + y <= steps; ++y) {
                    const vec3 at = a + (b * static_cast<float>(x) + d * static_cast<float>(y)) / static_cast<float>(steps);
                    into.insert({static_cast<int>(std::floor(at.x / kCell)), static_cast<int>(std::floor(at.z / kCell))});
                }
            }
        }
    }
    for (const NodeData& n : m.nodes) {
        if (n.name != "crop" && n.name != "meadow" && n.name != "short grass" && !is_tree(n.name)) continue;
        const std::pair<int, int> cell = {static_cast<int>(std::floor(n.world[3].x / kCell)), static_cast<int>(std::floor(n.world[3].z / kCell))};
        if (n.name == "crop" && yards.contains(cell)) problem("the farmer has sown a yard at ({:.1f}, {:.1f})", n.world[3].x, n.world[3].z);
        if (asphalt.contains(cell)) problem("a {} stands on a road at ({:.1f}, {:.1f})", n.name, n.world[3].x, n.world[3].z);
    }
    log_info("{} pieces of asphalt lie on the ground", looked);
}

// Nobody who walks along walk.txt runs into anything but grass, and the cameras are at the height of somebody's eyes.
// Somebody whose eyes follow a flight and who is `reach` metres wide to each side.
void walk_is_free(const ModelData& m, const RayScene& scene, const Ground& ground, const std::filesystem::path& flight, float reach)
{
    const std::vector<CameraKey> keys = read_flight(flight);
    if (keys.size() < 2) problem("there is no walk in {}", flight.filename().string());
    size_t steps = 0;
    for (size_t k = 0; k + 1 < keys.size(); ++k) {
        for (int s = 0; s < 8; ++s, ++steps) {
            const vec3 eye = glm::mix(keys[k].pose.position, keys[k + 1].pose.position, static_cast<float>(s) / 8);
            const float high = eye.y - ground({eye.x, eye.z});
            if (high < 1.3f || high > 2.0f) problem("the walk is {:.2f} m above the ground at ({:.1f}, {:.1f})", high, eye.x, eye.z);
            for (const float down : {0.0f, 0.6f, 1.2f}) {
                for (int a = 0; a < 8; ++a) {
                    const float angle = static_cast<float>(a) * std::numbers::pi_v<float> / 4;
                    const vec3 from = eye - vec3(0, down, 0), way(std::cos(angle), 0, std::sin(angle));
                    std::vector<RayHit> hits;
                    ray_all(scene, from, way, 0, reach, hits);
                    for (const RayHit& hit : hits) {
                        const std::string& material = m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material].name;
                        if (material != "meadow" && material != "crops") problem("something of '{}' is in the way at ({:.1f}, {:.1f})", material, eye.x, eye.z);
                    }
                }
            }
        }
    }
    log_info("{} steps of {} are free", steps, flight.filename().string());
}
void check_way(const ModelData& m, const RayScene& scene, const Ground& ground, const std::filesystem::path& folder)
{
    walk_is_free(m, scene, ground, folder / "walk.txt", 0.45f);
    for (const NamedPose& view : read_poses(folder / "poses.txt")) {
        const float high = view.pose.position.y - ground({view.pose.position.x, view.pose.position.z});
        if (high < 0.4f || high > 2.2f) problem("the camera '{}' is {:.2f} m above the ground", view.name, high);
    }
}

// book-begin: stones
// What lies on the track lies in it: none of it above the ground, hardly any out of sight below, and no stone inside another. And whoever walks there does not stumble.
void check_track(const ModelData& m)
{
    const auto node = std::ranges::find(m.nodes, "track", &NodeData::name);
    if (node == m.nodes.end()) return problem("there is no track");
    const RayScene surface = ray_scene_build(m, node->first_instance, node->first_instance + 1);
    struct Stone { vec3 at; float radius; };
    std::map<std::pair<int, int>, std::vector<Stone>> cells;        // of half a metre
    size_t lie = 0, buried = 0, shown = 0;
    for (const NodeData& n : m.nodes) {
        if (n.name != "stone" && n.name != "clod" && n.name != "gravel") continue;
        const Primitive& p = first_part(m, n);
        const vec3 at = n.world[3];
        const RayHit hit = ray_nearest(surface, {at.x, at.y + 5, at.z}, {0, -1, 0}, 0, 10);
        if (!hit.found) {
            problem("a {} at ({:.1f}, {:.1f}) lies beside the track", n.name, at.x, at.z);
            continue;
        }
        const float ground = at.y + 5 - hit.t, size = glm::length(vec3(n.world[0])), low = at.y + p.min.y * size, high = at.y + p.max.y * size;
        ++lie;
        if (low > ground + 0.004f && ++shown <= 6) problem("a {} at ({:.2f}, {:.2f}) floats {:.1f} mm above the track", n.name, at.x, at.z, 1000 * (low - ground));
        buried += high < ground + 0.001f;
        if (n.name != "stone") continue;
        const Stone stone{at, size * (p.max.x - p.min.x + p.max.z - p.min.z) / 4};
        const std::pair<int, int> cell = {static_cast<int>(std::floor(2 * at.x)), static_cast<int>(std::floor(2 * at.z))};
        for (int i = 0; i < 9; ++i) {
            const auto near_by = cells.find({cell.first + i % 3 - 1, cell.second + i / 3 - 1});
            if (near_by == cells.end()) continue;
            for (const Stone& o : near_by->second) {
                const float apart = glm::distance(vec2(o.at.x, o.at.z), vec2(at.x, at.z));
                if (apart < 0.65f * (o.radius + stone.radius) && ++shown <= 6) problem("two stones are inside each other at ({:.2f}, {:.2f}): {:.0f} mm apart, {:.0f} and {:.0f} mm large", at.x, at.z, 1000 * apart, 2000 * o.radius, 2000 * stone.radius);
            }
        }
        cells[cell].push_back(stone);
    }
    if (lie < 10000) problem("only {} things lie on the track", lie);
    if (buried * 25 > lie) problem("{} of {} things on the track are below it", buried, lie);
    log_info("{} things lie on the track, {} of them out of sight", lie, buried);
}

// Nothing on it that a body would feel, from its beginning in the wood to the hamlet.
void check_free_track(const ModelData& m, const RayScene& scene)
{
    const auto node = std::ranges::find(m.nodes, "track", &NodeData::name);
    if (node == m.nodes.end()) return;
    const Primitive& p = first_part(m, *node);
    size_t steps = 0, shown = 0;
    vec3 last(1e9f);
    for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) {
        if (std::abs(m.vertices[v].u - 0.5f) > 1e-4f || glm::distance(m.vertices[v].position, last) < 0.8f) continue;
        const vec3 middle = last = m.vertices[v].position;
        ++steps;
        for (const float high : {0.35f, 0.9f, 1.5f}) {
            for (int a = 0; a < 8; ++a) {
                const float angle = static_cast<float>(a) * std::numbers::pi_v<float> / 4;
                std::vector<RayHit> hits;
                ray_all(scene, middle + vec3(0, high, 0), {std::cos(angle), 0, std::sin(angle)}, 0, 0.9f, hits);
                for (const RayHit& hit : hits) {
                    const MaterialData& material = m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material];
                    if (!material.soft && ++shown <= 6) problem("one runs into '{}' on the track at ({:.1f}, {:.1f})", material.name, middle.x, middle.z);
                }
            }
        }
    }
    if (steps < 1000) problem("the track is only {} steps long", steps);
    log_info("{} steps of the track are free", steps);
}
// book-end: stones

// Close to the ways the ground is a picture of what one stands on. Pictures of the land from above, forty centimetres to a dot, are for the eyes of birds.
void check_floor(const ModelData& m, const Ground& ground)
{
    const auto node = std::ranges::find(m.nodes, "track", &NodeData::name);
    if (node == m.nodes.end()) return;
    const Primitive& p = first_part(m, *node);
    std::vector<vec2> ways = {{-146, -892}, {-113, -902}, {-80, -912}};
    for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) {
        const ModelVertex& at = m.vertices[v];
        if (std::abs(at.u - 0.5f) < 1e-4f && at.position.z < 90 && at.position.z > -740 && glm::distance(ways.back(), vec2(at.position.x, at.position.z)) > 5) ways.push_back({at.position.x, at.position.z});
    }
    size_t looked = 0, bare = 0;
    for (const vec2 way : ways) {
        for (int i = 0; i < 24; ++i) {
            const float a = 2.4f * static_cast<float>(i), r = 1.6f * static_cast<float>(i);
            const vec2 at = way + r * vec2(std::cos(a), std::sin(a));
            const RayHit hit = ray_nearest(ground.scene, {at.x, 3000, at.y}, {0, -1, 0}, 0, 6000);
            if (!hit.found) continue;
            const std::string& material = m.materials[m.primitives[m.instances[ray_triangle(ground.scene, hit).instance].primitive].material].name;
            ++looked;
            if (material.ends_with("cover") && ++bare <= 3) problem("the ground at ({:.1f}, {:.1f}) is a picture from above, {:.0f} m from the way", at.x, at.y, r);
        }
    }
    log_info("{} places beside the ways looked at, {} of them bare", looked, bare);
}

// From afar a crown has fewer leaves, but not less of them: square metres of leaves above one of ground.
void check_crowns(const ModelData& m)
{
    std::map<std::string, std::map<uint32_t, float>> crowns;        // by the mesh's triangles, most first
    std::map<uint32_t, bool> seen;
    for (const NodeData& n : m.nodes) {
        if (!is_tree(n.name) || std::exchange(seen[n.mesh], true)) continue;
        float area = 0, wide = 0;
        uint32_t triangles = 0;
        for (uint32_t i = 0; i < m.meshes[n.mesh].primitive_count; ++i) {
            const Primitive& p = m.primitives[m.meshes[n.mesh].first_primitive + i];
            triangles += p.index_count / 3;
            if (!m.materials[p.material].name.ends_with("leaves")) continue;
            wide = ((p.max.x - p.min.x) + (p.max.z - p.min.z)) / 2;
            for (uint32_t k = p.first_index; k < p.first_index + p.index_count; k += 3) {
                const auto at = [&](uint32_t c) { return m.vertices[p.first_vertex + m.indices[k + c]].position; };
                area += glm::length(glm::cross(at(1) - at(0), at(2) - at(0))) / 2;
            }
        }
        crowns[n.name][UINT32_MAX - triangles] = area / (std::numbers::pi_v<float> / 4 * wide * wide);
    }
    for (const auto& [name, all] : crowns) {
        std::string text;
        for (const auto& [order, density] : all) {
            text += std::format(" {:.1f}", density);
            // What one sees through them, if leaves hung anywhere: exp(-density / 2).
            if (std::abs(std::exp(-density / 2) - std::exp(-all.begin()->second / 2)) > 0.09f) problem("a {} of {} triangles has {:.1f} square metres of leaves above one of ground, close by it has {:.1f}", name, UINT32_MAX - order, density, all.begin()->second);
        }
        log_info("{}: square metres of leaves above one of ground, from close by to afar:{}", name, text);
    }
}

// book-begin: twigs
// Whoever stands below the tree beside the track looks into its lower boughs. There every leaf begins where a stalk ends, in the very same point, so that the wind cannot part them (bend.slang).
constexpr float kLooksInto = 5.0f;
uint32_t finest_lime(const ModelData& m)
{
    uint32_t finest = UINT32_MAX, most = 0;
    for (const NodeData& n : m.nodes) {
        if (n.name != "lime") continue;
        uint32_t triangles = 0;
        for (uint32_t i = 0; i < m.meshes[n.mesh].primitive_count; ++i) triangles += m.primitives[m.meshes[n.mesh].first_primitive + i].index_count / 3;
        if (triangles > most) most = triangles, finest = n.mesh;
    }
    return finest;
}
void check_twigs(const ModelData& m)
{
    const uint32_t lime = finest_lime(m);
    if (lime == UINT32_MAX) return problem("there is no lime");
    std::set<std::array<float, 3>> ends;
    const Primitive* leaves = nullptr;
    for (uint32_t i = 0; i < m.meshes[lime].primitive_count; ++i) {
        const Primitive& p = m.primitives[m.meshes[lime].first_primitive + i];
        const std::string& material = m.materials[p.material].name;
        if (material == "leaves") leaves = &p;
        if (material != "twigs") continue;
        for (uint32_t k = p.first_index; k < p.first_index + p.index_count; ++k) {
            const vec3 at = m.vertices[p.first_vertex + m.indices[k]].position;
            ends.insert({at.x, at.y, at.z});
        }
    }
    if (!leaves) return problem("the lime has no leaves");
    const std::vector<uint32_t> corners = leaf_corners(m, *leaves);
    size_t looked = 0, loose = 0;
    for (uint32_t v = 0; v < leaves->vertex_count; ++v) {
        const vec3 at = m.vertices[leaves->first_vertex + v].position;
        if (corners[v] != 0 || at.y > kLooksInto) continue;
        ++looked;
        if (!ends.contains({at.x, at.y, at.z}) && ++loose <= 3) problem("a leaf of the lime hangs on nothing at ({:.2f}, {:.2f}, {:.2f})", at.x, at.y, at.z);
    }
    if (looked < 10000) problem("only {} leaves of the lime hang where one stands", looked);
    log_info("{} leaves of the lime hang on stalks, {} on nothing", looked - loose, loose);
}
// book-end: twigs

// Solid things show their fronts.
void check_solids(const ModelData& m)
{
    std::map<uint32_t, bool> seen;
    for (const NodeData& n : m.nodes) {
        if ((n.name != "rock" && n.name != "bale" && n.name != "house") || std::exchange(seen[n.mesh], true)) continue;
        double volume = 0;                          // of the solid, if its triangles look outwards
        for (uint32_t i = 0; i < m.meshes[n.mesh].primitive_count; ++i) {
            const Primitive& p = m.primitives[m.meshes[n.mesh].first_primitive + i];
            const std::string& material = m.materials[p.material].name;
            if (material != "rock" && material != "hay" && !material.starts_with("wall")) continue;
            for (uint32_t k = p.first_index; k < p.first_index + p.index_count; k += 3) {
                const auto at = [&](uint32_t c) { return m.vertices[p.first_vertex + m.indices[k + c]].position; };
                volume += glm::dot(at(0), glm::cross(at(1), at(2))) / 6;
            }
        }
        if (volume < 0) problem("a {} is inside out", n.name);
    }
}

// book-begin: farms
// What a hand puts down can lie wrong in ways that no arithmetic notices: a bench hangs in the air, a window has lost its wall, a gate is shut across the way.
void check_farms(const ModelData& m, const RayScene& scene)
{
    static const std::set<std::string> kStands = {"bench", "barrel", "cans", "trailer", "firewood", "compost", "flower pot", "post", "wire pole", "gravestone", "round bench", "trough", "notice board", "bus shelter", "stop sign", "iron gate", "door steps", "low wall", "stone wall"};
    const auto part_of = [&](const RayHit& hit) { return ray_triangle(scene, hit).instance; };
    size_t things = 0, windows = 0;
    for (const NodeData& n : m.nodes) {
        const auto itself = [&](const RayHit& hit) { const uint32_t i = part_of(hit); return i >= n.first_instance && i < n.first_instance + m.meshes[n.mesh].primitive_count; };
        if (kStands.contains(n.name)) {
            // From its middle down: the next thing below its lowest point is close, or it reaches into the ground.
            vec3 low(1e9f), high(-1e9f);
            for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) {
                const Primitive& p = m.primitives[m.meshes[n.mesh].first_primitive + k];
                low = glm::min(low, p.min), high = glm::max(high, p.max);
            }
            const vec3 middle = n.world * glm::vec4((low.x + high.x) / 2, high.y, (low.z + high.z) / 2, 1), foot = n.world * glm::vec4((low.x + high.x) / 2, low.y, (low.z + high.z) / 2, 1);
            std::vector<RayHit> hits;
            ray_all(scene, middle, {0, -1, 0}, 0, middle.y - foot.y + 0.12f, hits);
            if (std::ranges::all_of(hits, itself)) problem("a {} at ({:.1f}, {:.1f}) stands on nothing", n.name, foot.x, foot.z);
            ++things;
        } else if (n.name == "window" || n.name == "church window" || n.name == "bell window" || n.name == "shutters" || n.name == "front door" || n.name == "church door") {
            // Beside it on both sides, a hand's breadth away, there is a wall, and it is where it should be.
            float left = 1e9f, right = -1e9f, low = 1e9f, high = -1e9f;
            for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) {
                const Primitive& p = m.primitives[m.meshes[n.mesh].first_primitive + k];
                left = std::min(left, p.min.x), right = std::max(right, p.max.x), low = std::min(low, p.min.y), high = std::max(high, p.max.y);
            }
            const vec3 in = -glm::normalize(vec3(n.world[2]));
            for (const float x : {left - 0.06f, right + 0.06f}) {
                const vec3 from = vec3(n.world * glm::vec4(x, (low + high) / 2, 0, 1)) - 0.30f * in;
                std::vector<RayHit> hits;
                ray_all(scene, from, in, 0, 0.36f, hits);
                if (hits.empty()) problem("there is no wall beside a {} at ({:.1f}, {:.1f}, {:.1f})", n.name, n.world[3].x, n.world[3].y, n.world[3].z);
            }
            if (n.name.ends_with("door")) {             // nothing stands before it, and no daylight comes through between its boards
                for (const float x : {-0.31f, -0.16f, 0.0f, 0.155f, 0.31f}) {
                    const RayHit hit = ray_nearest(scene, vec3(n.world * glm::vec4(x, 0.30f, 1.0f, 1)), in, 0, 3);
                    if (!hit.found || !itself(hit)) problem("a {} at ({:.1f}, {:.1f}) has something before it, or a gap", n.name, n.world[3].x, n.world[3].z);
                }
            }
            ++windows;
        }
    }
    if (things == 0 || windows == 0) problem("there is no hamlet");
    log_info("{} things of the hamlet stand on something, {} windows and doors are in walls", things, windows);
}
// book-end: farms

// What the map says (base/growth_map.h) as things that stand there, so that all of it can be looked at: each square metre between the meadow and the hamlet, and everything small.
void plant(ModelData& m)
{
    const GrowthMap& map = *m.growth;
    const GrowthGround ground = growth_ground(map, m, map.ground, mat4(1));
    const std::vector<GrowthGrid> grids = growth_grids(map);
    std::vector<GrownSquare> squares;
    growth_squares(map, grids, {-20, -350}, {.fine = 700, .middle = 701, .last = 720}, squares);
    const auto put = [&](const GrownSquare& s) {
        const std::string name = s.kind == kSmallThing ? map.names[growth_thing(map, s).name].data() : "";
        NodeData n = {.mesh = s.mesh, .first_instance = static_cast<uint32_t>(m.instances.size()), .world = growth_stands(map, s, ground), .sways = growth_sways(map, s)};
        n.name = s.kind == kSmallThing ? (name.starts_with("corn beside") ? "crop" : name) : s.kind < 6 ? "meadow" : s.kind == 6 ? "short grass" : "crop";
        for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) m.instances.push_back({.primitive = m.meshes[n.mesh].first_primitive + k, .world = n.world});
        m.nodes.push_back(std::move(n));
    };
    for (const GrownSquare& s : squares) if (s.size == 0 && s.kind != kSmallThing) put(s);
    GrowthMap all = map;                // and all things, however small
    for (GrowthThing& t : all.things) t.reach = 1000;
    all.farthest = 1000;
    growth_squares(all, grids, {-20, -350}, {.fine = 1, .middle = 2, .last = 4}, squares);
    for (const GrownSquare& s : squares) if (s.kind == kSmallThing) put(s);
}

// Whether one place anywhere needs more plants than there is room for.
void check_places(const GrowthMap& map)
{
    const std::vector<GrowthGrid> grids = growth_grids(map);
    std::vector<GrownSquare> squares;
    size_t most = 0;
    vec2 where(0);
    const vec2 low = vec2(map.corner) + 60.0f, wide = vec2(map.pieces * kGrowthPiece) - 120.0f;
    for (int i = 0; i < 1600; ++i) {
        // Places that are spread evenly; two in three of them where there are roads and houses, or along the track.
        const vec2 share(std::fmod(0.5f + 0.7548777f * static_cast<float>(i), 1.0f), std::fmod(0.5f + 0.5698403f * static_cast<float>(i), 1.0f));
        const vec2 eye = i % 3 == 0 ? low + share * wide : i % 3 == 1 ? vec2(-400, -1010) + share * vec2(900, 560) : vec2(-60, -720) + share * vec2(120, 800);
        growth_squares(map, grids, eye, {}, squares);
        const size_t many = static_cast<size_t>(std::ranges::count_if(squares, [&](const GrownSquare& s) { return growth_sways(map, s) > 0; }));
        if (many > most) most = many, where = eye;
    }
    log_info("at most {} squares and small things grow around one place, at ({:.0f}, {:.0f})", most, where.x, where.y);
    if (most > kMostGrown) problem("{} squares grow around ({:.0f}, {:.0f}), and there is room for {}", most, where.x, where.y, kMostGrown);
}

bool damage(ModelData& m, const std::string& what)
{
    const auto one = [&](const std::string& name) { return std::ranges::find(m.nodes, name, &NodeData::name); };
    const auto move = [&](NodeData& n, vec3 by) {
        n.world[3] += glm::vec4(by, 0);
        for (uint32_t i = 0; i < m.meshes[n.mesh].primitive_count; ++i) m.instances[n.first_instance + i].world = n.world;
    };
    if (what == "gap") {
        return std::erase_if(m.nodes, [](const NodeData& n) { return n.name == "meadow" && std::abs(n.world[3].x + 20) < 1.1f && std::abs(n.world[3].z + 20) < 1.1f; }) > 0;
    } else if (what == "twice") {
        const NodeData again = *std::ranges::find_if(m.nodes, [](const NodeData& n) { return n.name == "meadow" && std::abs(n.world[3].x) < 200 && std::abs(n.world[3].z + 300) < 400; });
        m.nodes.push_back(again);
    } else if (what == "floats") {
        move(*one("oak"), {0, 1, 0});
    } else if (what == "blocked") {             // a bush has been put down on the track
        NodeData& bush = *one("bush");
        move(bush, vec3(-2.2f, 4, 40) - vec3(bush.world[3]));
    } else if (what == "thin") {                // the second lime has lost half of its leaves
        const auto lime = std::ranges::find_if(m.nodes, [&](const NodeData& n) { return n.name == "lime" && n.mesh != one("lime")->mesh; });
        for (uint32_t i = 0; i < m.meshes[lime->mesh].primitive_count; ++i) {
            Primitive& p = m.primitives[m.meshes[lime->mesh].first_primitive + i];
            if (m.materials[p.material].name.ends_with("leaves")) p.index_count = p.index_count / 6 * 3;
        }
    } else if (what == "loose") {               // the highest grain of a square is two centimetres higher
        const Primitive& p = first_part(m, *one("meadow"));
        Pieces pieces = pieces_of(m, p);
        uint32_t top = 0;
        for (uint32_t v = 0; v < p.vertex_count; ++v) if (m.vertices[p.first_vertex + v].position.y > m.vertices[p.first_vertex + top].position.y) top = v;
        for (uint32_t v = 0; v < p.vertex_count; ++v) if (pieces.of(v) == pieces.of(top)) m.vertices[p.first_vertex + v].position.y += 0.02f;
    } else if (what == "no_twig") {             // half of the twigs and stalks are gone
        const MeshRange& lime = m.meshes[finest_lime(m)];
        for (uint32_t i = 0; i < lime.primitive_count; ++i) if (Primitive& p = m.primitives[lime.first_primitive + i]; m.materials[p.material].name == "twigs") p.index_count = p.index_count / 6 * 3;
    } else if (what == "heavy") {
        m.primitives.insert(m.primitives.end(), m.primitives.begin(), m.primitives.end());
    } else if (what == "stone_up") {            // a stone lies on the tips of the grass
        move(*std::ranges::find_if(m.nodes, [](const NodeData& n) { return n.name == "stone" && n.world[3].z < 0; }), {0, 0.05f, 0});
    } else if (what == "stones_meet") {         // and one where another is
        const auto first = one("stone"), second = std::ranges::find(first + 1, m.nodes.end(), "stone", &NodeData::name);
        move(*second, vec3(first->world[3] - second->world[3]) + vec3(0.004f, 0, 0));
    } else if (what == "stumble") {             // a bale has rolled onto the track, far from where the walk goes
        NodeData& bale = *one("bale");
        move(bale, vec3(-65, -31, -346.7f) - vec3(bale.world[3]));
    } else if (what == "bare") {                // the fields are green sheets again
        const NodeData& ground = *one("ground");
        for (uint32_t i = 0; i < m.meshes[ground.mesh].primitive_count; ++i) {
            Primitive& p = m.primitives[m.meshes[ground.mesh].first_primitive + i];
            if (m.materials[p.material].name == "cut grass") p.material = static_cast<uint32_t>(std::ranges::find(m.materials, "near cover", &MaterialData::name) - m.materials.begin());
        }
    } else if (what == "sunk") {                // a road that the ground comes through
        const Primitive& p = m.primitives[m.meshes[one("road")->mesh].first_primitive + 2];
        for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) m.vertices[v].position.y -= 0.08f;
    } else if (what == "overgrown") {           // a square of wheat in its middle
        NodeData& crop = *one("crop");
        move(crop, vec3(-60, crop.world[3].y, -772.4f) - vec3(crop.world[3]));
    } else if (what == "sown") {                // and one before the door of the first farm
        const vec3 steps = one("door steps")->world[3];
        NodeData& crop = *one("crop");
        move(crop, vec3(steps.x, crop.world[3].y, steps.z) + 3.0f * glm::normalize(vec3(one("door steps")->world[2])) - vec3(crop.world[3].x, crop.world[3].y, crop.world[3].z));
    } else if (what == "hangs") {               // a bench two hands above the gravel
        move(*one("bench"), {0, 0.25f, 0});
    } else if (what == "no_wall") {             // a window that has come out of its hole
        move(*one("window"), 0.4f * glm::normalize(vec3(one("window")->world[2])));
    } else if (what == "gate_shut") {           // the one that the walk goes through
        NodeData& gate = *one("garden gate");
        gate.world = gate.world * glm::rotate(mat4(1), glm::radians(-84.0f), vec3(0, 1, 0));
        move(gate, {});
    } else if (what == "inside_out") {
        const Primitive& p = first_part(m, *one("rock"));
        for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    } else {
        return false;
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string caught = argc == 4 && std::string(argv[2]) == "--catch" ? argv[3] : "";
    if (argc != 2 && caught.empty()) {
        log_error("usage: check_land <land.gltf> [--catch gap|twice|floats|blocked|thin|heavy|inside_out|loose|stone_up|stones_meet|stumble|bare|no_twig|sunk|overgrown|sown|hangs|no_wall|gate_shut]");
        return 2;
    }
    const std::filesystem::path file = argv[1];
    ModelData model;
    if (!load_quietly(file, "land_check" + (caught.empty() ? "" : "_" + caught) + ".log", model)) return 1;
    growth_read(file, model);
    if (caught.empty()) check_cost(model);
    if (caught.empty() && model.growth) check_places(*model.growth);
    if (model.growth) plant(model);
    if (!caught.empty() && !damage(model, caught)) return 2;
    const auto asks = [&](std::initializer_list<const char*> about) { return caught.empty() || std::ranges::any_of(about, [&](const char* one) { return caught == one; }); };
    if (caught == "heavy") check_cost(model);
    if (asks({})) check_materials(model, 0.0f);
    if (asks({"gap", "twice"})) check_carpet(model);
    if (asks({"inside_out"})) check_solids(model);
    if (asks({"thin"})) check_crowns(model);
    if (asks({"loose"})) check_plants(model);
    if (asks({"no_twig"})) check_twigs(model);
    if (asks({"stone_up", "stones_meet"})) check_track(model);
    if (asks({"floats", "blocked", "stumble", "bare", "sunk", "overgrown", "sown", "hangs", "no_wall", "gate_shut"})) {
        const Ground ground = ground_of(model);
        if (asks({"floats"})) check_standing(model, ground);
        if (asks({"bare"})) check_floor(model, ground);
        if (asks({"sunk", "overgrown", "sown"})) check_roads(model, ground);
        if (asks({"blocked", "stumble", "hangs", "no_wall", "gate_shut"})) {
            const RayScene scene = ray_scene_build(model, 0, UINT32_MAX, true);
            if (asks({"blocked"})) check_way(model, scene, ground, file.parent_path());
            if (asks({"stumble"})) check_free_track(model, scene);
            if (asks({"hangs", "no_wall"})) check_farms(model, scene);
            if (asks({"gate_shut"})) walk_is_free(model, scene, ground, file.parent_path() / "hamlet.txt", 0.30f);
        }
    }
    if (!caught.empty()) {
        log_info("{}: {}", caught, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}
