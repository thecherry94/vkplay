// What the graphics card answers to a walker's rays (base/world_rays.h), against the same rays on the CPU.
//   test_world_rays <scene.gltf> x,z,x,z[,y] [mistake]      places between these corners, some of them inside of things; y: how high the ground is there
#include "../felt_scene.h"

#include "base/accel.h"
#include "base/moving.h"
#include "base/skinning.h"
#include "base/walker.h"
#include "base/world_rays.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

using glm::vec3;

int main(int argc, char** argv)
{
    float x0, z0, x1, z1, ground = 0;
    if (argc < 3 || std::sscanf(argv[2], "%f,%f,%f,%f,%f", &x0, &z0, &x1, &z1, &ground) < 4) return std::printf("usage: test_world_rays <scene.gltf> x,z,x,z[,y] [mistake]\n"), 2;
    const uint32_t mistake = argc > 3 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : 0;
    constexpr double kTime = 7.3;
    ModelData data, same;
    if (!model_load(argv[1], data) || !model_load(argv[1], same)) return 1;
    FeltScene felt;
    felt_scene_build(std::move(same), kTime, felt);

    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
    TextureTable table;
    GpuImage white;
    VkSampler sampler = VK_NULL_HANDLE;
    Model model;
    SceneAccel accel;
    MovingBuffers buffers;
    Skinning skinning;
    MovingScene moving;
    WorldRays world;
    const uint8_t one[4] = {255, 255, 255, 255};
    bool ok = texture_table_create(gpu, table) && sampler_create(gpu, sampler) && texture_create(gpu, one, 1, 1, white) && texture_table_add(gpu, table, white.view, sampler) == 0 &&
              model_upload(gpu, data, table, model) && accel_build(gpu, data, model, accel) && world_rays_create(gpu, table.layout, data.materials, world);
    const bool moves = data.moving_instances + data.swaying_instances > 0;      // here no wind blows, but what could sway stands in the lists of a moving scene
    if (ok && moves) {
        moving = moving_scene(data, model.moving, model.draws);
        ok = moving_create(gpu, moving, model, buffers) && skinning_create(gpu, moving, model, skinning);
        moving_step(moving, kTime, false);
    }
    PathScene scene = {.tlas = accel.tlas, .textures = table.set};
    if (ok) {
        scene.vertices = buffer_address(gpu, model.vertices), scene.indices = buffer_address(gpu, model.indices);
        scene.instances = buffer_address(gpu, model.instances), scene.materials = buffer_address(gpu, model.materials);
    }

    std::mt19937 dice(7);
    const auto in = [&](float a, float b) { return a + (b - a) * static_cast<float>(dice() >> 8) / 16777216.0f; };
    uint32_t most_looked_at = 0;
    size_t rays = 0, hit = 0, by_moving = 0, wrong = 0, beside = 0;
    for (uint32_t frame = 0; ok && frame < 60; ++frame) {
        const uint32_t slot = frame % kFramesInFlight;
        Walker w;
        w.feet = vec3{in(x0, x1), ground, in(z0, z1)};
        w.edges[frame % kWalkerDirections] = 0.8f;
        std::array<WorldRay, kWalkerRays> asked;
        walker_rays(w, asked);
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            bool changed = false, safe = true;
            if (!moving.skins.empty()) safe = skinning_record(gpu, skinning, cmd, slot, moving, model, frame == 0, 0, changed);
            if (safe && !accel.bent.blas.empty() && (changed || frame == 0)) safe = accel_bend(gpu, accel, cmd, 2);
            if (moves) {
                scene.tlas = safe ? accel_move(gpu, accel, cmd, slot, moving.worlds, moving.shown) : VK_NULL_HANDLE;
                safe = scene.tlas && moving_upload(gpu, buffers, cmd, slot, moving, model, {});
            }
            if (safe) world_rays_trace(gpu, world, cmd, slot, nullptr, scene, asked, moves ? moving.first_instance : static_cast<uint32_t>(data.instances.size()), mistake);
        }) && validation_error_count() == 0;
        const std::span<const WorldHit> answers = world_rays_answers(gpu, world, slot);
        ok = ok && answers.size() == asked.size();
        for (size_t i = 0; ok && i < answers.size(); ++i) {
            const WorldHit right = felt_answer(felt, asked[i]), &found = answers[i];
            most_looked_at = std::max(most_looked_at, found.looked_at);
            ++rays, hit += right.t >= 0, by_moving += right.moving_t >= 0;
            const bool agree = std::abs(found.t - right.t) < 1e-3f && std::abs(found.moving_t - right.moving_t) < 1e-3f &&
                               (right.t < 0 || glm::dot(found.normal, right.normal) > 0.99f || glm::length(right.normal) < 0.5f);
            if (agree) continue;
            // A ray that passes close to an edge may be seen either way: moved a little it must agree with one of the answers around it.
            bool edge = false;
            for (int k = 0; k < 8 && !edge; ++k) {
                WorldRay moved = asked[i];
                moved.from += vec3{in(-1e-3f, 1e-3f), in(-1e-3f, 1e-3f), in(-1e-3f, 1e-3f)};
                const WorldHit there = felt_answer(felt, moved);
                edge = std::abs(found.t - there.t) < 3e-2f && std::abs(found.moving_t - there.moving_t) < 3e-2f;
            }
            edge ? ++beside : ++wrong;
            if (!edge && wrong < 6) {
                const WorldRay& r = asked[i];
                std::printf("ray %zu from %.3f %.3f %.3f towards %.3f %.3f %.3f: %.4f, moving %.4f; on the CPU %.4f, moving %.4f\n", i, r.from.x, r.from.y, r.from.z, r.direction.x, r.direction.y, r.direction.z,
                            found.t, found.moving_t, right.t, right.moving_t);
            }
        }
    }
    std::printf("%zu rays, %zu hit something that stays, %zu something that moves; %zu close to an edge, %zu wrong; one ray looked at %u triangles at most\n", rays, hit, by_moving, beside, wrong, most_looked_at);
    ok = ok && most_looked_at < 1024 && rays == 60 * kWalkerRays && hit > rays / 4 && wrong <= rays / 5000 && beside < rays / 100 && validation_error_count() == 0;

    vkDeviceWaitIdle(gpu.device);
    world_rays_destroy(gpu, world);
    skinning_destroy(gpu, skinning);
    moving_destroy(gpu, buffers);
    accel_destroy(gpu, accel);
    model_destroy(gpu, model);
    image_destroy(gpu, white);
    if (sampler) vkDestroySampler(gpu.device, sampler, nullptr);
    texture_table_destroy(gpu, table);
    gpu_destroy(gpu);
    std::printf(ok ? "the card and the processor agree\n" : "FAIL\n");
    return ok ? 0 : 1;
}
