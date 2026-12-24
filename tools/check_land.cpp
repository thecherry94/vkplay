// Checks "open land" (tools/land/) without a GPU, on what is stored: two thousand million triangles cannot be looked at one by one.
//   check_land <land.gltf> [--catch gap|twice|floats|blocked|thin|heavy|inside_out]
// --catch damages the scene first; then something must be noticed.
#include "scene_checks.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <utility>

using glm::mat4, glm::vec2, glm::vec3;

namespace {

constexpr size_t kMostStored = 8'000'000;       // compact_triangles.h can hold 8,388,608
constexpr size_t kMostObjects = 200'000;
const std::string kTrees[] = {"lime", "oak", "birch", "spruce", "bush"};

bool is_tree(const std::string& name) { return std::ranges::find(kTrees, name) != std::end(kTrees); }
const Primitive& first_part(const ModelData& m, const NodeData& n) { return m.primitives[m.meshes[n.mesh].first_primitive]; }

struct Ground {
    RayScene scene;
    float operator()(vec2 at) const
    {
        const RayHit hit = ray_nearest(scene, {at.x, 3000, at.y}, {0, -1, 0}, 0, 6000);
        if (!hit.found) problem("there is no ground at ({:.1f}, {:.1f})", at.x, at.y);
        else if (!hit.front) problem("the ground is inside out at ({:.1f}, {:.1f})", at.x, at.y);
        return 3000 - hit.t;
    }
};
Ground ground_of(const ModelData& m)
{
    const auto node = std::ranges::find(m.nodes, "ground", &NodeData::name);
    if (node == m.nodes.end()) return {};
    return {ray_scene_build(m, node->first_instance, node->first_instance + m.meshes[node->mesh].primitive_count)};
}

void check_cost(const ModelData& m)
{
    size_t stored = 0;
    for (const Primitive& p : m.primitives) stored += p.index_count / 3;
    log_info("{} triangles stored, {} placed, {} objects", stored, placed_triangles(m), m.instances.size());
    if (stored > kMostStored) problem("{} triangles are stored, more than {}", stored, kMostStored);
    if (m.instances.size() > kMostObjects) problem("{} objects are more than {}", m.instances.size(), kMostObjects);
}

// book-begin: carpet
// Meadow is laid in squares of 1, 4 and 8 metres. On a map with cells of half a metre none may be missing between others, and none may lie on another.
void check_carpet(const ModelData& m)
{
    constexpr float kCell = 0.5f;
    constexpr int kWide = 1400, kHigh = 2800;
    const vec2 corner(-350, -1050);
    std::vector<uint8_t> squares(static_cast<size_t>(kWide) * kHigh, 0), covered = squares;
    for (const NodeData& n : m.nodes) {
        const bool trodden = n.name == "short grass";
        if (n.name != "meadow" && !trodden && n.name != "track") continue;
        if (n.name == "track") {
            const Primitive& p = first_part(m, n);
            for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) {
                const vec2 at = (vec2(m.vertices[v].position.x, m.vertices[v].position.z) - corner) / kCell;
                if (at.x >= 0 && at.y >= 0 && at.x < kWide && at.y < kHigh) covered[static_cast<size_t>(at.y) * kWide + static_cast<size_t>(at.x)] = 1;
            }
            continue;
        }
        const Primitive& p = first_part(m, n);
        const float reach = p.max.x - p.min.x, size = reach < 3 ? 1.0f : reach < 6.5f ? 4.0f : 8.0f;       // blades lean over the edge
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
            if (covered[i]) continue;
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
        } else if (n.name == "house") {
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

// Nobody who walks along walk.txt runs into anything but grass, and the cameras are at the height of somebody's eyes.
void check_way(const ModelData& m, const RayScene& scene, const Ground& ground, const std::filesystem::path& folder)
{
    const std::vector<CameraKey> keys = read_flight(folder / "walk.txt");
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
                    ray_all(scene, from, way, 0, 0.45f, hits);
                    for (const RayHit& hit : hits) {
                        const std::string& material = m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material].name;
                        if (material != "meadow") problem("something of '{}' is in the way at ({:.1f}, {:.1f})", material, eye.x, eye.z);
                    }
                }
            }
        }
    }
    for (const NamedPose& view : read_poses(folder / "poses.txt")) {
        const float high = view.pose.position.y - ground({view.pose.position.x, view.pose.position.z});
        if (high < 0.4f || high > 2.2f) problem("the camera '{}' is {:.2f} m above the ground", view.name, high);
    }
    log_info("{} steps of the walk are free", steps);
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
        NodeData again = *one("meadow");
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
    } else if (what == "heavy") {
        m.primitives.insert(m.primitives.end(), m.primitives.begin(), m.primitives.end());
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
        log_error("usage: check_land <land.gltf> [--catch gap|twice|floats|blocked|thin|heavy|inside_out]");
        return 2;
    }
    const std::filesystem::path file = argv[1];
    ModelData model;
    if (!load_quietly(file, "land_check" + (caught.empty() ? "" : "_" + caught) + ".log", model)) return 1;
    if (!caught.empty() && !damage(model, caught)) return 2;
    const auto asks = [&](std::initializer_list<const char*> about) { return caught.empty() || std::ranges::any_of(about, [&](const char* one) { return caught == one; }); };
    if (asks({"heavy"})) check_cost(model);
    if (asks({})) check_materials(model, 0.0f);
    if (asks({"gap", "twice"})) check_carpet(model);
    if (asks({"inside_out"})) check_solids(model);
    if (asks({"thin"})) check_crowns(model);
    if (asks({"floats", "blocked"})) {
        const Ground ground = ground_of(model);
        if (asks({"floats"})) check_standing(model, ground);
        if (asks({"blocked"})) check_way(model, ray_scene_build(model, 0, UINT32_MAX, true), ground, file.parent_path());
    }
    if (!caught.empty()) {
        log_info("{}: {}", caught, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}
