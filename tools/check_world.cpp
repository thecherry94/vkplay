// Looks at where a town ends and the land begins, in a world out of several files (base/world_file.h, tools/land/world.cpp).
//   check_world <world.txt> [--catch sunk|bare|straight|blocked|kerb|off_wall|in_air|across|open]
//   check_world <town_1.gltf> --backs        prints the southern walls of a quarter, as tools/land/outskirts.cpp wants to know them
// Somebody goes out by the southern street of the first quarter. Nothing may make them stumble, nothing may stand in the way, there is no gap one can look
// into, and the border between gravel and meadow is no line. --catch damages the scene first; then something must be noticed.
#include "base/log.h"
#include "base/world_file.h"
#include "ray_scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

namespace {

int g_problems = 0;
template <typename... Args> void problem(std::format_string<Args...> text, Args&&... args)
{
    if (++g_problems <= 12) log_info("problem: {}", std::format(text, std::forward<Args>(args)...));
}

const std::set<std::string> kFloors = {"gravel", "yard", "soil", "road", "road a", "road b", "road patch", "bitumen", "crack", "kerb", "slabs", "near cover", "far cover", "cut grass", "field soil"};
constexpr float kMouth = 36, kStreet = 38.5f;           // where the street ends, and its middle

const std::string& material(const ModelData& m, const RayScene& scene, const RayHit& hit)
{
    return m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material].name;
}

// The ground: the highest thing that is made of what grounds are made of. Fences and trailers stand on it and are no steps.
RayHit floor_at(const ModelData& m, const RayScene& scene, float x, float z, float from)
{
    std::vector<RayHit> all;
    ray_all(scene, {x, from, z}, {0, -1, 0}, 0, from + 3, all);
    RayHit best;
    for (const RayHit& hit : all) {
        const MaterialData& of = m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material];
        if (kFloors.contains(of.name) && hit.front && (!best.found || hit.t < best.t)) best = hit;
    }
    return best;
}

// Along the street and out, on seven lines side by side: five centimetres further it is never much higher or lower.
void check_joint(const ModelData& m, const RayScene& scene)
{
    float worst = 0;
    for (int line = -3; line <= 3; ++line) {
        const float x = kStreet + 0.55f * static_cast<float>(line);
        float before = NAN;
        for (float z = kMouth - 5; z < kMouth + 12; z += 0.05f) {
            const RayHit hit = floor_at(m, scene, x, z, 1.0f);
            if (!hit.found) {
                problem("there is no ground at {:.2f}, {:.2f}", x, z);
                continue;
            }
            const float high = 1 - hit.t, step = std::isnan(before) ? 0 : std::abs(high - before);
            worst = std::max(worst, step);
            if (step > 0.02f) problem("the way has a step of {:.0f} mm at {:.2f}, {:.2f}", 1000 * step, x, z);
            before = high;
        }
    }
    for (const float up : {0.6f, 1.2f, 1.7f}) {
        for (int line = -2; line <= 2; ++line) {
            const RayHit hit = ray_nearest(scene, {kStreet + 0.6f * static_cast<float>(line), up, kMouth - 5}, {0, 0, 1}, 0, 20);
            if (hit.found) problem("{} stands in the way, {:.1f} m behind the end of the street", material(m, scene, hit), hit.t - 5);
        }
    }
    log_info("from the street to the road no step is higher than {:.1f} mm", 1000 * worst);
}

// All along the southern edge: ground everywhere, no step one could look into, and kerbs that go down.
void check_edge(const ModelData& m, const RayScene& scene)
{
    float worst = 0;
    glm::vec2 there(0);
    for (float x = -60; x < 104; x += 0.5f) {
        float before = NAN;
        const bool kerb = std::abs(x - kStreet) > 1.7f && std::abs(x - kStreet) < 2.9f;
        for (float z = kMouth - 3.5f; z < kMouth + 10; z += 0.1f) {
            const RayHit hit = floor_at(m, scene, x, z, 0.5f);
            if (!hit.found) {
                problem("there is no ground at {:.2f}, {:.2f}", x, z);
                continue;
            }
            const float high = 0.5f - hit.t, step = std::isnan(before) ? 0 : std::abs(high - before);
            if (!kerb && step > worst) worst = step, there = {x, z};
            if (step > (kerb ? 0.05f : 0.06f)) problem("the ground has a step of {:.0f} mm at {:.2f}, {:.2f}", 1000 * step, x, z);
            before = high;
        }
    }
    log_info("along the edge no step is higher than {:.1f} mm, the one at {:.1f}, {:.1f}", 1000 * worst, there.x, there.y);
}

// How far the gravel reaches into the meadow, metre by metre: not everywhere the same, and not nowhere.
void check_border(const ModelData& m, const RayScene& scene)
{
    double sum = 0, squares = 0;
    int count = 0;
    for (float x = -60; x < 104; x += 1) {
        if (std::abs(x - kStreet) < 6) continue;
        float reaches = 0;
        for (float z = kMouth; z < kMouth + 12; z += 0.1f) {
            const RayHit hit = floor_at(m, scene, x, z, 0.5f);
            if (hit.found && material(m, scene, hit) == "gravel") reaches = z - kMouth;
        }
        sum += reaches, squares += reaches * reaches, ++count;
    }
    const double mean = sum / count, spread = std::sqrt(std::max(squares / count - mean * mean, 0.0));
    log_info("gravel reaches {:.1f} m into the meadow, {:.2f} m more or less", mean, spread);
    if (mean < 2 || mean > 10) problem("gravel reaches {:.1f} m into the meadow", mean);
    if (spread < 0.4) problem("the border of the gravel is a line, it varies by {:.2f} m only", spread);
}

// What stands and hangs there (tools/land/outskirts.cpp), by the names of its nodes in the file of the land. The town is another file: if one of its walls moves, nobody tells the door.
bool named(const NodeData& n, std::initializer_list<const char*> names) { return std::ranges::any_of(names, [&](const char* one) { return n.name == one; }); }
bool nearby(glm::vec3 at) { return at.x > -62 && at.x < 106 && at.z > -20 && at.z < kMouth + 70; }

void check_things(const ModelData& m, const RayScene& scene)
{
    int hang = 0, stand = 0;
    for (const NodeData& n : m.nodes) {
        const glm::vec3 at = n.world[3];
        if (n.mesh == UINT32_MAX || !nearby(at)) continue;
        glm::vec3 low(INFINITY), high(-INFINITY);
        for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) {
            const Primitive& p = m.primitives[m.meshes[n.mesh].first_primitive + k];
            low = glm::min(low, p.min), high = glm::max(high, p.max);
        }
        if (named(n, {"back door", "back window", "climber", "old sign", "trace of a shed"})) {
            // A hand's breadth beside it on both sides there is a wall, in its own plane.
            for (const float x : {low.x - 0.08f, high.x + 0.08f}) {
                const glm::vec3 from = n.world * glm::vec4(x, 0.5f * (low.y + high.y), 1.2f, 1), in = -glm::normalize(glm::vec3(n.world[2]));
                bool wall = false;
                std::vector<RayHit> hits;
                ray_all(scene, from, in, 0, 1.32f, hits);
                for (const RayHit& hit : hits) wall = wall || std::abs(hit.t - 1.2f) < 0.06f;
                if (!wall) problem("there is no wall behind a {} at {:.1f}, {:.1f}", n.name, at.x, at.z);
            }
            ++hang;
        } else if (named(n, {"garage", "hut", "container", "pallets", "water tank", "crates", "tyres", "planks", "dustbin", "trailer", "barrel", "bench", "compost", "foil tunnel"})) {
            // Below the four corners and the middle of its foot there is ground: at least below three of them, no deeper than a hand's breadth.
            int firm = 0;
            for (const glm::vec2 c : {glm::vec2(0.5f), {0.1f, 0.1f}, {0.9f, 0.1f}, {0.1f, 0.9f}, {0.9f, 0.9f}}) {
                const glm::vec3 foot = n.world * glm::vec4(glm::mix(low.x, high.x, c.x), 0, glm::mix(low.z, high.z, c.y), 1);
                const RayHit hit = floor_at(m, scene, foot.x, foot.z, foot.y + 0.5f);
                if (hit.found && hit.t - 0.5f < 0.12f) ++firm;
            }
            if (firm < 3) problem("a {} at {:.1f}, {:.1f} stands in the air", n.name, at.x, at.z);
            ++stand;
        }
    }
    if (hang < 20 || stand < 60) problem("only {} things hang on walls and {} stand at the end of the street", hang, stand);
    log_info("{} doors, windows and climbers have a wall behind them, {} things stand on the ground", hang, stand);
}

// Down the road for seventy metres nothing reaches into it.
void check_road_is_free(const ModelData& m, const RayScene& scene)
{
    float before = kStreet;
    for (float z = kMouth + 2; z < kMouth + 70; z += 2) {
        // The middle of the asphalt.
        float left = NAN, right = NAN;
        for (float x = before - 4; x < before + 4; x += 0.1f) {
            const RayHit hit = floor_at(m, scene, x, z, 3);
            if (!hit.found || !material(m, scene, hit).starts_with("road")) continue;
            if (std::isnan(left)) left = x;
            right = x;
        }
        if (std::isnan(left) || right - left < 4) {
            problem("the road is lost {:.0f} m behind the end of the street", z - kMouth);
            continue;
        }
        before = 0.5f * (left + right);
        const float ground = 3 - floor_at(m, scene, before, z, 3).t;
        for (const float up : {0.4f, 1.0f, 1.7f, 2.6f}) {
            const RayHit hit = ray_nearest(scene, {left + 0.2f, ground + up, z}, {1, 0, 0}, 0, right - left - 0.4f);
            if (hit.found) problem("{} reaches into the road, {:.0f} m behind the end of the street", material(m, scene, hit), z - kMouth);
        }
    }
}

// Somebody stands in the fields around the first quarter, on the sides that no road leads to. How often do trees, bushes and fences stand before the first metre of its walls and its ground?
void check_belt(const RayScene& scene)
{
    int seen = 0, hidden = 0;
    const auto look = [&](glm::vec2 from, glm::vec2 to) {
        const RayHit ground = ray_nearest(scene, {from.x, 60, from.y}, {0, -1, 0}, 0, 200);
        if (!ground.found) return;
        const glm::vec3 eye(from.x, 61.7f - ground.t, from.y), way = glm::vec3(to.x, 0.6f, to.y) - eye;
        const RayHit hit = ray_nearest(scene, eye, glm::normalize(way), 0, glm::length(way) - 0.5f);
        ++(hit.found ? hidden : seen);
    };
    for (float s = 0; s < 1; s += 0.004f) {
        const float z = glm::mix(-285.0f, 25.0f, s), x = glm::mix(-130.0f, 175.0f, s);
        look({250, z + 12}, {181, z}), look({-205, z + 12}, {-137, z}), look({x + 12, -358}, {x, -289});
    }
    const float share = static_cast<float>(hidden) / static_cast<float>(std::max(hidden + seen, 1));
    log_info("{:.0f} of 100 looks from the fields at the foot of the town end in a tree or a bush", 100 * share);
    if (share < 0.7f) problem("the town stands bare in the fields: only {:.0f} of 100 looks end in green", 100 * share);
}

// Only what is near the end of the street: a tree for all of a world takes long. all_sides: what is around the first quarter.
void keep_near(ModelData& m, bool all_sides = false)
{
    if (all_sides) {
        std::erase_if(m.instances, [&](const Instance& i) {
            const Primitive& p = m.primitives[i.primitive];
            if (glm::length(p.max - p.min) > 300) return false;             // the ground
            const glm::vec3 at = i.world * glm::vec4((p.min + p.max) * 0.5f, 1);
            return at.x < -230 || at.x > 275 || at.z < -385 || at.z > 45 || (at.x > -125 && at.x < 165 && at.z > -275);
        });
        m.moving_instances = m.swaying_instances = 0;
        return;
    }
    std::erase_if(m.instances, [&](const Instance& i) {
        const Primitive& p = m.primitives[i.primitive];
        glm::vec3 low(INFINITY), high(-INFINITY);
        for (int c = 0; c < 8; ++c) {
            const glm::vec3 at = i.world * glm::vec4(c & 1 ? p.max.x : p.min.x, c & 2 ? p.max.y : p.min.y, c & 4 ? p.max.z : p.min.z, 1);
            low = glm::min(low, at), high = glm::max(high, at);
        }
        return high.x < -62 || low.x > 106 || high.z < -25 || low.z > kMouth + 74;
    });
    m.moving_instances = m.swaying_instances = 0;
}

// False if there is nothing to damage: a name may have changed since.
bool damage(ModelData& m, const std::string& what)
{
    size_t changed = 0;
    const auto of = [&](const Instance& i) -> const std::string& { return m.materials[m.primitives[i.primitive].material].name; };
    if (what == "sunk") {                       // the road lies 6 cm deeper
        for (Instance& i : m.instances) if (of(i) == "road" || of(i) == "road patch" || of(i) == "bitumen" || of(i) == "crack") i.world[3].y -= 0.06f, ++changed;
    } else if (what == "bare") {                // no gravel: one looks under the plate again
        changed = std::erase_if(m.instances, [&](const Instance& i) { return of(i) == "gravel"; });
    } else if (what == "straight") {            // no bumps: an even sheet has a straight border
        for (const Instance& i : m.instances) {
            const Primitive& p = m.primitives[i.primitive];
            if (of(i) != "gravel") continue;
            for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) {
                glm::vec3& at = m.vertices[v].position;
                ++changed;
                at.y = (i.world[3].y > 1 ? -i.world[3].y : 0) - 0.02f - 0.036f * std::max((i.world * glm::vec4(at, 1)).z - kMouth, 0.0f);
            }
        }
    } else if (what == "blocked") {             // a kerb stands across the way
        const auto stone = std::ranges::find_if(m.instances, [&](const Instance& i) { const Primitive& p = m.primitives[i.primitive]; return of(i) == "kerb" && glm::length(p.min + p.max) < 0.8f && glm::length(p.max - p.min) > 0.3f; });        // a single stone, not a row of them
        if (stone == m.instances.end()) return false;
        Instance moved = *stone;
        moved.world = glm::mat4(4.0f);
        moved.world[3] = {kStreet, 0.8f, kMouth + 4, 1};
        m.instances.push_back(moved);
        ++changed;
    } else if (what == "kerb") {                // the last stones do not go down
        for (Instance& i : m.instances) if (i.world[3].z > kMouth - 1.7f && (of(i) == "kerb" || of(i) == "slabs" || of(i) == "yard") && std::abs(i.world[2].y) + std::abs(i.world[0].y) > 0.01f) i.world[3].y += 0.12f, ++changed;
    } else if (what == "off_wall" || what == "in_air") {        // a door that has lost its wall; a stack of pallets a foot above the ground
        for (NodeData& n : m.nodes) {
            if (n.mesh == UINT32_MAX || n.name != (what == "in_air" ? "pallets" : "back door") || !nearby(n.world[3]) || changed) continue;
            n.world[3] += what == "in_air" ? glm::vec4(0, 0.3f, 0, 0) : glm::vec4(0, 0, 0.35f, 0);
            for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) m.instances[n.first_instance + k].world = n.world;
            ++changed;
        }
    } else if (what == "across") {              // a fence has been put up across the road
        for (NodeData& n : m.nodes) {
            if (n.mesh == UINT32_MAX || n.name != "board fence" || changed) continue;
            n.world = glm::mat4(1);
            n.world[3] = {37.5f, 0, kMouth + 30, 1};
            for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) m.instances[n.first_instance + k].world = n.world;
            ++changed;
        }
    } else if (what == "open") {                // no trees and no bushes around the town
        for (const NodeData& n : m.nodes) {
            if (n.mesh == UINT32_MAX || !named(n, {"bush", "lime", "oak", "birch", "thicket"})) continue;
            for (uint32_t k = 0; k < m.meshes[n.mesh].primitive_count; ++k) m.instances[n.first_instance + k].world[3].y -= 200, ++changed;
        }
    } else {
        return false;
    }
    return changed > 0;
}

// From where on along x the southernmost wall stands at which z, and how high it is.
void print_backs(const ModelData& m)
{
    const RayScene scene = ray_scene_build(m, 0, static_cast<uint32_t>(m.instances.size()) - m.moving_instances, true);
    const auto wall_at = [&](float x, float y) { const RayHit hit = ray_nearest(scene, {x, y, 60}, {0, 0, -1}, 0, 100); return hit.found ? 60 - hit.t : 1e9f; };
    const auto end = [&](float from, float to, float z) {
        if (z > 1e8f || to - from < 1.5f) return;
        float high = 0;
        for (float y = 0.5f; y < 40; y += 0.25f) if (std::abs(wall_at((from + to) / 2 + 0.13f, y) - z) < 0.4f) high = y;
        std::printf("{%.1ff, %.1ff, %.2ff, %.1ff}, ", from, to, z, high);
    };
    float from = 0, z = 1e9f;
    for (float x = -62; x < 108; x += 0.25f) {
        const float here = std::min(wall_at(x, 1.4f), wall_at(x, 0.6f));
        if (std::abs(here - z) < 0.05f) continue;
        end(from, x, z);
        from = x, z = here;
    }
    end(from, 108, z);
    std::printf("\n");
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string caught = argc == 4 && std::string(argv[2]) == "--catch" ? argv[3] : "";
    if (argc != 2 && caught.empty() && !(argc == 3 && std::string(argv[2]) == "--backs")) {
        log_error("usage: check_world <world.txt> [--catch sunk|bare|straight|blocked|kerb|off_wall|in_air|across|open]");
        return 2;
    }
    WorldFile world;
    ModelData m;
    if (caught.empty() && argc == 3 && std::string(argv[2]) == "--backs") {
        if (!model_load(argv[1], m)) return 1;
        print_backs(m);
        return 0;
    }
    if (!is_world(argv[1]) || !world_read(argv[1], VKPLAY_SOURCE_ASSETS, world) || !world_load(world, m, {})) return 1;
    // Nodes know their parts by number, so what moves one of them comes before anything is left out; what looks for a part near the street comes after that.
    const bool of_nodes = caught == "off_wall" || caught == "in_air" || caught == "across" || caught == "open";
    if (of_nodes && !damage(m, caught)) return 2;
    if (caught.empty() || caught == "open") {           // from all sides
        ModelData around = m;
        keep_near(around, true);
        check_belt(ray_scene_build(around, 0, UINT32_MAX, true));
    }
    keep_near(m);
    if (!caught.empty() && !of_nodes && !damage(m, caught)) return 2;
    const RayScene scene = ray_scene_build(m, 0, UINT32_MAX, true);
    check_joint(m, scene);
    check_edge(m, scene);
    check_border(m, scene);
    check_things(m, scene);
    check_road_is_free(m, scene);
    if (!caught.empty()) {
        log_info("{}: {}", caught, g_problems ? "noticed" : "NOT NOTICED");
        return g_problems ? 0 : 1;
    }
    log_info("{} problems", g_problems);
    return g_problems ? 1 : 0;
}
