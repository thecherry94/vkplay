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
    std::vector<uint32_t> first_way;    // per deformed instance
    uint32_t bent = 0;
};

struct CpuBox {
    glm::vec3 lo = glm::vec3(1e30f), hi = glm::vec3(-1e30f);
    void add(glm::vec3 p)
    {
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
    }
    void add(const CpuTriangle& t)
    {
        for (const glm::vec4& edge : {glm::vec4(0), t.edge1, t.edge2}) add(glm::vec3(t.corner + edge));
    }
};

// Some triangles: how many, and what is around them.
struct CpuGroup {
    CpuBox box;
    uint32_t count = 0;
    void add(const CpuGroup& more)
    {
        box.lo = glm::min(box.lo, more.box.lo);
        box.hi = glm::max(box.hi, more.box.hi);
        count += more.count;
    }
    // The larger the surface of a box, the more rays meet it, and each has to
    // be tried on what is inside.
    float cost() const
    {
        if (count == 0) return 0;
        const glm::vec3 d = box.hi - box.lo;
        return (d.x * d.y + d.y * d.z + d.z * d.x) * static_cast<float>(count);
    }
};

// Where to cut a group in two: before slice `plane` of 16 along an axis.
struct CpuCut {
    static constexpr int kSlices = 16;
    CpuBox centres;
    int axis = 0, plane = 0;                // plane 0: nowhere
    static glm::vec3 centre(const CpuTriangle& t) { return glm::vec3(t.corner) + (glm::vec3(t.edge1) + glm::vec3(t.edge2)) / 3.0f; }
    int slice(const CpuTriangle& t, int along) const
    {
        const float size = centres.hi[along] - centres.lo[along];
        if (!(size > 0)) return 0;
        return std::min(static_cast<int>((centre(t)[along] - centres.lo[along]) / size * kSlices), kSlices - 1);
    }
};

// The cut whose two halves cost the least together (the surface area
// heuristic, with slices as in Wald, "On fast Construction of SAH-based
// Bounding Volume Hierarchies", 2007). Rays through Sponza take a sixth of the
// time they need in a tree whose cuts halve the number of triangles.
inline CpuCut best_cut(const CpuTriangle* triangles, uint32_t count)
{
    CpuCut cut;
    for (uint32_t i = 0; i < count; ++i) cut.centres.add(CpuCut::centre(triangles[i]));
    float least = 1e38f;
    for (int axis = 0; axis < 3; ++axis) {
        CpuGroup slices[CpuCut::kSlices];
        for (uint32_t i = 0; i < count; ++i) {
            CpuGroup& slice = slices[cut.slice(triangles[i], axis)];
            slice.box.add(triangles[i]);
            ++slice.count;
        }
        CpuGroup before[CpuCut::kSlices];   // [i]: all slices up to i
        before[0] = slices[0];
        for (int i = 1; i < CpuCut::kSlices; ++i) {
            before[i] = before[i - 1];
            before[i].add(slices[i]);
        }
        CpuGroup behind;
        for (int plane = CpuCut::kSlices - 1; plane > 0; --plane) {
            behind.add(slices[plane]);
            const CpuGroup& rest = before[plane - 1];
            if (behind.count == 0 || rest.count == 0) continue;
            const float cost = behind.cost() + rest.cost();
            if (cost < least) {
                least = cost;
                cut.axis = axis;
                cut.plane = plane;
            }
        }
    }
    return cut;
}

// A tree of boxes. raytrace.slang remembers at most 64 of them on its way, so
// from a depth of 40 on every cut halves the number.
inline uint32_t build(Scene& scene, uint32_t first, uint32_t count, int depth = 0)
{
    CpuBox box;
    for (uint32_t i = first; i < first + count; ++i) box.add(scene.triangles[i]);
    const glm::vec3 furthest = glm::max(glm::abs(box.lo), glm::abs(box.hi));
    const float margin = 1e-5f * std::max({furthest.x, furthest.y, furthest.z, 1.0f});
    const uint32_t number = static_cast<uint32_t>(scene.nodes.size());
    scene.nodes.push_back({glm::vec4(box.lo - margin, 0), glm::vec4(box.hi + margin, 0), {first, count, 0, 0}});
    if (count <= 4) return number;

    const auto begin = scene.triangles.begin() + first;
    const CpuCut cut = depth < 40 ? best_cut(&*begin, count) : CpuCut{};
    uint32_t half = count / 2;
    if (cut.plane > 0) {
        const auto in_front = [&](const CpuTriangle& t) { return cut.slice(t, cut.axis) < cut.plane; };
        half = static_cast<uint32_t>(std::partition(begin, begin + count, in_front) - begin);
    }
    const uint32_t left = build(scene, first, half, depth + 1), right = build(scene, first + half, count - half, depth + 1);
    scene.nodes[number].content = {left, 0, right, static_cast<uint32_t>(cut.axis)};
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

inline bool load(const char* file, Scene& scene, float animation = -1.0f)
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
    for (size_t i = 0; i < data.instances.size(); ++i) {
        scene.instances.push_back(gpu_instance(data, scene.vertices, data.instances[i], motion_flags(data, i)));
        scene.worlds.push_back(data.instances[i].world);
        scene.shown.push_back(1);
    }
    const std::string problem = scene_data_problem(data, scene.vertices, scene.materials, scene.instances,
                                                   static_cast<uint32_t>(sizes.size()));
    if (!problem.empty()) std::printf("%s\n", problem.c_str());
    if (!problem.empty() || !compact_triangles(data, scene.compact) || scene.compact.triangles.empty()) return false;
    scene.moving = moving_scene(scene.data, {scene.instances.end() - data.moving_instances, scene.instances.end()}, model_draws(data));
    scene.lights = light_list_build(data);
    if (const std::string wrong = light_list_problem(data, scene.lights); !wrong.empty()) {
        std::printf("the list of lights is wrong: %s\n", wrong.c_str());
        return false;
    }
    moving_lamps(scene.moving, data, scene.lights);
    scene.rest = skin_pack(data);
    scene.jobs = skin_jobs(data, scene.vertices);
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
