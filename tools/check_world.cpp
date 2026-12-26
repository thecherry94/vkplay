// Looks at where a town ends and the land begins, in a world out of several files (base/world_file.h, tools/land/world.cpp).
//   check_world <world.txt> [--catch sunk|bare|straight|blocked|kerb]
// Somebody goes out by the southern street of the first quarter. Nothing may make them stumble, nothing may stand in the way, there is no gap one can look
// into, and the border between gravel and meadow is no line. --catch damages the scene first; then something must be noticed.
#include "base/log.h"
#include "base/world_file.h"
#include "ray_scene.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

int g_problems = 0;
template <typename... Args> void problem(std::format_string<Args...> text, Args&&... args)
{
    if (++g_problems <= 12) log_info("problem: {}", std::format(text, std::forward<Args>(args)...));
}

constexpr float kMouth = 36, kStreet = 38.5f;           // where the street ends, and its middle

const std::string& material(const ModelData& m, const RayScene& scene, const RayHit& hit)
{
    return m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material].name;
}

// What one would stand on: the highest thing that is firm. Plants are not.
RayHit floor_at(const ModelData& m, const RayScene& scene, float x, float z, float from)
{
    std::vector<RayHit> all;
    ray_all(scene, {x, from, z}, {0, -1, 0}, 0, from + 3, all);
    RayHit best;
    for (const RayHit& hit : all) {
        const MaterialData& of = m.materials[m.primitives[m.instances[ray_triangle(scene, hit).instance].primitive].material];
        if (!of.soft && hit.front && (!best.found || hit.t < best.t)) best = hit;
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
            worst = std::max(worst, kerb ? 0 : step);
            if (step > (kerb ? 0.05f : 0.06f)) problem("the ground has a step of {:.0f} mm at {:.2f}, {:.2f}", 1000 * step, x, z);
            before = high;
        }
    }
    log_info("along the edge no step is higher than {:.1f} mm", 1000 * worst);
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

// Only what is near the end of the street: a tree for all of a world takes long.
void keep_near(ModelData& m)
{
    std::erase_if(m.instances, [&](const Instance& i) {
        const Primitive& p = m.primitives[i.primitive];
        glm::vec3 low(INFINITY), high(-INFINITY);
        for (int c = 0; c < 8; ++c) {
            const glm::vec3 at = i.world * glm::vec4(c & 1 ? p.max.x : p.min.x, c & 2 ? p.max.y : p.min.y, c & 4 ? p.max.z : p.min.z, 1);
            low = glm::min(low, at), high = glm::max(high, at);
        }
        return high.x < -62 || low.x > 106 || high.z < kMouth - 8 || low.z > kMouth + 24;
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
        const auto stone = std::ranges::find_if(m.instances, [&](const Instance& i) { return of(i) == "kerb"; });
        if (stone == m.instances.end()) return false;
        Instance moved = *stone;
        moved.world = glm::mat4(4.0f);
        moved.world[3] = {kStreet, 0.8f, kMouth + 4, 1};
        m.instances.push_back(moved);
        ++changed;
    } else if (what == "kerb") {                // the last stones do not go down
        for (Instance& i : m.instances) if (i.world[3].z > kMouth - 1.7f && (of(i) == "kerb" || of(i) == "slabs" || of(i) == "yard") && std::abs(i.world[2].y) + std::abs(i.world[0].y) > 0.01f) i.world[3].y += 0.12f, ++changed;
    } else {
        return false;
    }
    return changed > 0;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string caught = argc == 4 && std::string(argv[2]) == "--catch" ? argv[3] : "";
    if (argc != 2 && caught.empty()) {
        log_error("usage: check_world <world.txt> [--catch sunk|bare|straight|blocked|kerb]");
        return 2;
    }
    WorldFile world;
    ModelData m;
    if (!is_world(argv[1]) || !world_read(argv[1], VKPLAY_SOURCE_ASSETS, world) || !world_load(world, m, {})) return 1;
    keep_near(m);
    if (!caught.empty() && !damage(m, caught)) return 2;
    const RayScene scene = ray_scene_build(m, 0, UINT32_MAX, true);
    check_joint(m, scene);
    check_edge(m, scene);
    check_border(m, scene);
    if (!caught.empty()) {
        log_info("{}: {}", caught, g_problems ? "noticed" : "NOT NOTICED");
        return g_problems ? 0 : 1;
    }
    log_info("{} problems", g_problems);
    return g_problems ? 1 : 0;
}
