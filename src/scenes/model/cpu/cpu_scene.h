// What the shaders of the model scene need to run on the CPU, translated to
// C++ by slangc: a scene in memory, a tree for finding what a ray hits
// (raytrace.slang). Used by path_on_cpu and realtime_on_cpu.
#pragma once

#include "base/compact_triangles.h"
#include "base/environment.h"
#include "base/model.h"
#include "base/moving.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/skin_on_cpu.h"
#include "base/texture_bake.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

// Must match cpu/raytrace.slang.
struct CpuTriangle {
    glm::vec4 corner, edge1, edge2;
    glm::uvec4 ids;
};
struct CpuNode {
    glm::vec4 lo, hi;
    glm::uvec4 content;
};
struct CpuTexture {
    const glm::vec4* texels;
    glm::uvec4 size;
};
struct CpuScene {
    const CpuNode* nodes;
    const CpuTriangle* triangles;
    const CpuTexture* textures;
    uint32_t* rays = nullptr;       // counts them, if it is there
    uint32_t first_traveller = UINT32_MAX;      // instances from this one on leave their place
};

struct Scene {
    ModelData data;
    PackedVertices vertices;
    std::vector<GpuMaterial> materials;
    std::vector<GpuInstance> instances;
    std::vector<CpuTriangle> triangles;
    std::vector<CpuNode> nodes;
    std::vector<std::vector<glm::vec4>> texels;
    std::vector<CpuTexture> textures;
    CompactTriangles compact;
    std::vector<glm::mat4> worlds;      // of each instance, now
    std::vector<uint8_t> shown;
    MovingScene moving;
    LightListData lights;               // what moves is brought up to date by `move`
    std::vector<uint32_t> rest;         // skins: undeformed vertices, as the GPU gets them
    std::vector<SkinJob> jobs;
    std::vector<glm::vec3> ways;        // how far each of these vertices has come
    std::vector<uint32_t> first_way;    // per instance that moves; only for deformed ones it means something
    uint32_t bent = 0;
};

// A tree of boxes: triangles sorted along the longest side, halved.
inline uint32_t build(Scene& scene, uint32_t first, uint32_t count)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    const auto corner = [](const CpuTriangle& t, int i) {
        return glm::vec3(t.corner) + (i == 1 ? glm::vec3(t.edge1) : i == 2 ? glm::vec3(t.edge2) : glm::vec3(0));
    };
    for (uint32_t i = first; i < first + count; ++i) {
        for (int c = 0; c < 3; ++c) {
            lo = glm::min(lo, corner(scene.triangles[i], c));
            hi = glm::max(hi, corner(scene.triangles[i], c));
        }
    }
    const glm::vec3 size = hi - lo;
    const float margin = 1e-5f * std::max({std::abs(lo.x), std::abs(lo.y), std::abs(lo.z), std::abs(hi.x), std::abs(hi.y), std::abs(hi.z), 1.0f});
    const uint32_t number = static_cast<uint32_t>(scene.nodes.size());
    scene.nodes.push_back({glm::vec4(lo - margin, 0), glm::vec4(hi + margin, 0), {first, count, 0, 0}});
    if (count <= 4) return number;
    const int axis = size.x > size.y ? (size.x > size.z ? 0 : 2) : (size.y > size.z ? 1 : 2);
    const auto begin = scene.triangles.begin() + first;
    std::nth_element(begin, begin + count / 2, begin + count, [&](const CpuTriangle& a, const CpuTriangle& b) {
        return 3 * a.corner[axis] + a.edge1[axis] + a.edge2[axis] < 3 * b.corner[axis] + b.edge1[axis] + b.edge2[axis];
    });
    const uint32_t left = build(scene, first, count / 2), right = build(scene, first + count / 2, count - count / 2);
    scene.nodes[number].content = {left, 0, right, 0};
    return number;
}

inline float linear(uint8_t stored, bool srgb)
{
    const float s = static_cast<float>(stored) / 255.0f;
    if (!srgb) return s;
    return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
}

// All light of the sky, as luminance: what Environment::params.x is.
inline float all_sky_light()
{
    constexpr int kDirections = 20000;
    double sum = 0;
    for (int i = 0; i < kDirections; ++i) {
        const float y = 1 - (static_cast<float>(i) + 0.5f) * 2 / kDirections, r = std::sqrt(1 - y * y), phi = 2.3999632f * static_cast<float>(i);
        sum += glm::dot(environment_sky({r * std::cos(phi), y, r * std::sin(phi)}), glm::vec3(0.2126f, 0.7152f, 0.0722f));
    }
    return static_cast<float>(sum / kDirections * 4 * 3.14159265358979);
}

// The triangles and their tree, with every object where it is now.
inline void place(Scene& scene)
{
    const ModelData& data = scene.data;
    scene.triangles.clear();
    scene.nodes.clear();
    for (uint32_t number = 0; number < data.instances.size(); ++number) {
        if (!scene.shown[number]) continue;
        const Primitive& p = data.primitives[data.instances[number].primitive];
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            glm::vec3 c[3];
            for (uint32_t k = 0; k < 3; ++k) {
                glm::vec3 at;            // from where the shaders read it, bent or not
                std::memcpy(&at, &scene.vertices.words[size_t{p.first_vertex + data.indices[p.first_index + 3 * i + k]} * kPositionWords], kPositionBytes);
                c[k] = scene.worlds[number] * glm::vec4(at, 1.0f);
            }
            scene.triangles.push_back({glm::vec4(c[0], 0), glm::vec4(c[1] - c[0], 0), glm::vec4(c[2] - c[0], 0),
                                       {number, i, scene.instances[number].material_flags >> 24, 0}});
        }
    }
    build(scene, 0, static_cast<uint32_t>(scene.triangles.size()));
}

// As the renderer does it at the start of each frame.
inline void move(Scene& scene, double time, bool cut, uint32_t mistake = 0)
{
    MovingScene& m = scene.moving;
    if (m.objects.empty()) return;
    moving_step(m, time, cut, static_cast<int>(mistake));
    std::copy(m.instances.begin(), m.instances.end(), scene.instances.begin() + m.first_instance);
    for (size_t i = 0; i < m.objects.size(); ++i) {
        for (uint32_t k = m.objects[i].first; k < m.objects[i].first + m.objects[i].count; ++k) {
            scene.worlds[m.first_instance + k] = m.worlds[i];
            scene.shown[m.first_instance + k] = m.shown[i];
        }
    }
    std::copy(m.lamps.begin(), m.lamps.end(), scene.lights.lights.begin() + m.first_lamp);
    if (!scene.jobs.empty()) skin_on_cpu(scene.jobs, scene.rest, m.joints, scene.vertices.words, scene.ways, cut, mistake);
    place(scene);
}

// flames: lamps that no ray can hit (LightListData::unseen).
inline bool load(const char* file, Scene& scene, float animation = -1.0f, const std::vector<LightTriangle>& flames = {}, uint32_t mistake = 0)
{
    // What the GPU gets: compressed, and with mip levels that keep more than the mean.
    if (!model_load(file, scene.data, {.bake = true, .cache = VKPLAY_TEXTURE_CACHE}, animation >= 0.0f ? static_cast<uint32_t>(animation) : kAllAnimations)) return false;
    const ModelData& data = scene.data;
    std::vector<uint32_t> numbers;
    scene.texels.push_back({glm::vec4(1)});
    std::vector<glm::uvec4> sizes = {{1, 1, 1, 0}};
    for (const TextureData& t : data.textures) {
        std::vector<glm::vec4> texels;             // one mip level behind the other
        for (size_t level = 0; level < t.baked.levels.size(); ++level) {
            const std::vector<uint8_t> rgba = texture_decode(t.baked, level);
            for (size_t i = 0; i < rgba.size(); i += 4) {
                const uint8_t* p = &rgba[i];
                texels.push_back({linear(p[0], t.srgb), linear(p[1], t.srgb), linear(p[2], t.srgb), linear(p[3], false)});
            }
        }
        const auto mode = [](SamplerDesc::Wrap wrap) { return static_cast<uint32_t>(wrap); };
        numbers.push_back(static_cast<uint32_t>(sizes.size()));
        const TextureLevel& first = t.baked.levels[0];
        sizes.push_back({first.width, first.height, t.sampler.nearest ? 1 : 0, mode(t.sampler.u) + 4 * mode(t.sampler.v)});
        scene.texels.push_back(std::move(texels));
    }
    for (size_t i = 0; i < sizes.size(); ++i) scene.textures.push_back({scene.texels[i].data(), sizes[i]});

    if (!vertices_pack(data, scene.vertices)) return false;
    scene.materials = gpu_materials(data, numbers);
    const std::vector<uint32_t> flags = motion_flags(data);
    for (size_t i = 0; i < data.instances.size(); ++i) {
        scene.instances.push_back(gpu_instance(data, scene.vertices, data.instances[i], flags[i]));
        scene.worlds.push_back(data.instances[i].world);
        scene.shown.push_back(1);
    }
    const std::string problem = scene_data_problem(data, scene.vertices, scene.materials, scene.instances,
                                                   static_cast<uint32_t>(sizes.size()));
    if (!problem.empty()) std::printf("%s\n", problem.c_str());
    if (!problem.empty() || !compact_triangles(data, scene.compact, ShareTriangles::IfMany, mistake)) return false;
    if (const std::string wrong = compact_triangles_problem(data, scene.compact); !wrong.empty()) {
        std::printf("the triangles in one piece are wrong: %s\n", wrong.c_str());
        return false;
    }
    scene.moving = moving_scene(scene.data, {scene.instances.end() - data.moving_instances, scene.instances.end()}, model_draws(data));
    scene.lights = light_list_build(data, flames);
    if (const std::string wrong = light_list_problem(data, scene.lights); !wrong.empty()) {
        std::printf("the list of lights is wrong: %s\n", wrong.c_str());
        return false;
    }
    moving_lamps(scene.moving, data, scene.lights);
    scene.rest = skin_pack(data);
    scene.jobs = skin_jobs(data, scene.vertices);
    scene.first_way.resize(data.moving_instances - data.skinned.size(), kNoWay);
    for (const SkinnedPart& part : data.skinned) scene.first_way.push_back(part.first_rest);
    if (const std::string wrong = skin_problem(data, scene.vertices, scene.rest, scene.jobs, static_cast<uint32_t>(scene.moving.joints.size()), 65535);
        !data.skinned.empty() && !wrong.empty()) {
        std::printf("skins are wrong: %s\n", wrong.c_str());
        return false;
    }
    place(scene);
    move(scene, 0, true);
    return true;
}

template <typename T>
VkDeviceAddress address(const std::vector<T>& items)
{
    return reinterpret_cast<VkDeviceAddress>(items.data());
}
