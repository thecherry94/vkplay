// What the loader makes of glTF files, and how long it takes. No GPU.
//   model_stats [--repeat <n>] <file>...
#include "base/accel_plan.h"
#include "base/moving.h"
#include "base/tangents.h"
#include "base/vertex_pack.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

// The angle between the tangents of `a` and `b`, corner by corner. Only
// where a normal map makes use of them.
void compare(const char* label, const std::vector<ModelVertex>& a, const std::vector<uint32_t>& a_indices,
             const std::vector<ModelVertex>& b, const std::vector<uint32_t>& b_indices)
{
    std::vector<float> angles;
    size_t flipped = 0;
    for (size_t i = 0; i < a_indices.size(); ++i) {
        const glm::vec4 s = a[a_indices[i]].tangent, t = b[b_indices[i]].tangent;
        angles.push_back(glm::degrees(std::acos(std::clamp(glm::dot(glm::vec3(s), glm::vec3(t)), -1.0f, 1.0f))));
        if (s.w != t.w) ++flipped;
    }
    if (angles.empty()) return;
    std::sort(angles.begin(), angles.end());
    double sum = 0;
    for (float angle : angles) sum += angle;
    const auto above = [&](float limit) { return 100.0 * static_cast<double>(angles.end() - std::upper_bound(angles.begin(), angles.end(), limit)) / static_cast<double>(angles.size()); };
    std::printf("  %s: mean %.3f, 99 %% below %.2f, largest %.1f degrees; %.2f %% above 1, %.2f %% above 10; %zu of %zu corners on the other side\n",
                label, sum / static_cast<double>(angles.size()), angles[angles.size() * 99 / 100], angles.back(), above(1), above(10), flipped, angles.size());
}

// Computes all tangents again, both ways, from vertices as they were
// before any were split.
void compare_tangents(const ModelData& m)
{
    std::vector<ModelVertex> loaded, exact, average;
    std::vector<uint32_t> loaded_indices, exact_indices, average_indices;
    size_t before = 0;
    const auto append = [](std::vector<ModelVertex>& to, std::vector<uint32_t>& to_indices, const std::vector<ModelVertex>& v, const std::vector<uint32_t>& i) {
        for (uint32_t index : i) to_indices.push_back(index + static_cast<uint32_t>(to.size()));
        to.insert(to.end(), v.begin(), v.end());
    };
    for (const Primitive& p : m.primitives) {
        if (m.materials[p.material].tex_normal < 0) continue;
        const std::vector<ModelVertex> own(m.vertices.begin() + p.first_vertex, m.vertices.begin() + p.first_vertex + p.vertex_count);
        const std::vector<uint32_t> own_indices(m.indices.begin() + p.first_index, m.indices.begin() + p.first_index + p.index_count);
        std::map<std::array<float, 8>, uint32_t> seen;
        std::vector<ModelVertex> v;
        std::vector<uint32_t> i;
        for (uint32_t index : own_indices) {
            const ModelVertex& x = own[index];
            const auto [it, added] = seen.try_emplace({x.position.x, x.position.y, x.position.z, x.normal.x, x.normal.y, x.normal.z, x.u, x.v},
                                                      static_cast<uint32_t>(v.size()));
            if (added) v.push_back(x);
            i.push_back(it->second);
        }
        before += v.size();
        append(loaded, loaded_indices, own, own_indices);
        std::vector<ModelVertex> w = v;
        tangents_average(w, i);
        append(average, average_indices, w, i);
        uint64_t budget = kTangentBudget;
        if (tangents_mikktspace(v, i, budget) != TangentResult::Done) std::printf("  no exact tangents for a primitive\n");
        append(exact, exact_indices, v, i);
    }
    if (before == 0) {
        std::printf("  no normal maps\n");
        return;
    }
    std::printf("  with normal map: %zu vertices as loaded, %zu different without tangents, %zu with MikkTSpace\n", loaded.size(), before, exact.size());
    compare("loaded against MikkTSpace", loaded, loaded_indices, exact, exact_indices);
    compare("loaded against averaged", loaded, loaded_indices, average, average_indices);
    compare("averaged against MikkTSpace", average, average_indices, exact, exact_indices);
}

// What things that move cost the processor in every frame: all that comes
// before the GPU's part (move_things in model_scene.cpp).
bool measure_moving(ModelData& m)
{
    if (m.moving_instances == 0) return true;
    PackedVertices packed;
    AccelPlan plan;
    if (!vertices_pack(m, packed) || !accel_plan(m, plan)) return false;
    for (auto& i : plan.instances) i.accelerationStructureReference = 0x10000 + i.accelerationStructureReference * 256;    // never read
    const auto checked = std::span(plan.instances).last(plan.moving);
    std::vector<ModelDraw> draws = model_draws(m);
    std::vector<GpuInstance> instances;
    for (size_t i = m.instances.size() - m.moving_instances; i < m.instances.size(); ++i) instances.push_back(gpu_instance(m, packed, m.instances[i]));
    MovingScene scene = moving_scene(m, std::move(instances), draws);
    std::vector<double> times;
    for (int frame = 0; frame < 1000; ++frame) {
        const auto start = std::chrono::steady_clock::now();
        moving_step(scene, frame / 60.0, false);
        moving_draws(scene, draws);
        const std::vector<AccelPlaced> list = accel_place_moving(checked, scene.worlds, scene.shown);
        if (!accel_moving_problem(list, checked).empty()) return false;
        times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
    }
    std::sort(times.begin(), times.end());
    std::printf("  %zu objects can move: %.1f microseconds per frame on the processor (median of 1000; 99 %% below %.1f)\n",
                scene.objects.size(), times[500], times[990]);
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    int repeat = 1;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--repeat") == 0 && i + 1 < argc) repeat = std::max(1, std::atoi(argv[++i]));
        else files.push_back(argv[i]);
    }
    if (files.empty()) {
        std::printf("usage: model_stats [--repeat <n>] <file>...\n");
        return 2;
    }
    for (const std::string& file : files) {
        ModelData m;
        std::vector<double> times;
        for (int i = 0; i < repeat; ++i) {
            const auto start = std::chrono::steady_clock::now();
            if (!model_load(file, m)) return 1;
            times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        std::sort(times.begin(), times.end());
        std::printf("%s\n  %zu vertices, %zu triangles, %zu primitives, %zu materials, %zu textures\n", file.c_str(),
                    m.vertices.size(), m.indices.size() / 3, m.primitives.size(), m.materials.size(), m.textures.size());
        std::printf("  loaded in %.0f ms (median of %d; fastest %.0f, slowest %.0f)\n", times[times.size() / 2], repeat,
                    times.front(), times.back());
        std::printf("  %u triangles without area\n", m.zero_area_triangles);
        compare_tangents(m);
        if (!measure_moving(m)) return 1;
    }
    return 0;
}
