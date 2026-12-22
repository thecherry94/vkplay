// What the shaders of the model scene need to run on the CPU, translated to
// C++ by slangc: a scene in memory, a tree for finding what a ray hits
// (raytrace.slang), images. Used by path_on_cpu and realtime_on_cpu.
#pragma once

#include "base/compact_triangles.h"
#include "base/environment.h"
#include "base/model.h"

#include <glm/glm.hpp>
#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

// What slangc generates for an entry point, see base/tests/probe.h.
struct CpuGroups {
    uint32_t first[3], end[3];
};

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
};

// Any image of a shader; of a format with fewer numbers the first ones count.
// Generated code reaches it through this table of functions, in this order
// (IRWTexture in slangc's C++ prelude).
struct CpuImage {
    CpuImage() = default;
    explicit CpuImage(VkExtent2D extent, bool half_floats = false)
        : width(extent.width), height(extent.height), half(half_floats), pixels(size_t{extent.width} * extent.height) {}
    CpuImage(const CpuImage&) = default;
    CpuImage& operator=(const CpuImage&) = default;

    virtual void get_dimensions() {}
    virtual void load(const int32_t* at, void* out, size_t size)
    {
        const bool inside = at[0] >= 0 && at[1] >= 0 && at[0] < static_cast<int32_t>(width) && at[1] < static_cast<int32_t>(height);
        const glm::vec4 value = inside ? pixels[static_cast<size_t>(at[1]) * width + static_cast<size_t>(at[0])] : glm::vec4(0);
        if (!inside) ++faults;
        std::memcpy(out, &value, size);
    }
    virtual void sample() {}
    virtual void sample_level() {}
    virtual void* ref_at(const uint32_t* at)
    {
        if (at[0] < width && at[1] < height) return &pixels[static_cast<size_t>(at[1]) * width + at[0]];
        ++faults;
        static thread_local glm::vec4 nowhere;
        return &nowhere;
    }
    virtual ~CpuImage() = default;

    // What the image's format keeps of what a shader has written.
    void store()
    {
        if (!half) return;
        for (glm::vec4& p : pixels) p = glm::unpackHalf4x16(glm::packHalf4x16(p));
    }

    uint32_t width = 0, height = 0;
    bool half = false;                              // 16-bit floats
    std::vector<glm::vec4> pixels;
    static inline std::atomic<uint32_t> faults = 0; // accesses outside a picture, of all images together
};

struct Scene {
    ModelData data;
    std::vector<GpuMaterial> materials;
    std::vector<GpuInstance> instances;
    std::vector<CpuTriangle> triangles;
    std::vector<CpuNode> nodes;
    std::vector<std::vector<glm::vec4>> texels;
    std::vector<CpuTexture> textures;
    CompactTriangles compact;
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

// Each mip level behind the one before, every texel the mean of four.
inline void add_mip_levels(std::vector<glm::vec4>& texels, uint32_t width, uint32_t height)
{
    size_t from = 0;
    while (width > 1 || height > 1) {
        const uint32_t w = std::max(width / 2, 1u), h = std::max(height / 2, 1u);
        const size_t to = texels.size();
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                const auto at = [&](uint32_t i, uint32_t k) {
                    return texels[from + size_t{std::min(2 * y + k, height - 1)} * width + std::min(2 * x + i, width - 1)];
                };
                texels.push_back((at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1)) * 0.25f);
            }
        }
        from = to;
        width = w;
        height = h;
    }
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

inline bool load(const char* file, Scene& scene)
{
    if (!model_load(file, scene.data)) return false;
    const ModelData& data = scene.data;
    std::vector<uint32_t> numbers;
    scene.texels.push_back({glm::vec4(1)});
    std::vector<glm::uvec4> sizes = {{1, 1, 1, 0}};
    for (const TextureData& t : data.textures) {
        std::vector<glm::vec4> texels(static_cast<size_t>(t.width) * t.height);
        for (size_t i = 0; i < texels.size(); ++i) {
            const uint8_t* p = &t.rgba[4 * i];
            texels[i] = {linear(p[0], t.srgb), linear(p[1], t.srgb), linear(p[2], t.srgb), linear(p[3], false)};
        }
        const auto mode = [](SamplerDesc::Wrap wrap) { return static_cast<uint32_t>(wrap); };
        numbers.push_back(static_cast<uint32_t>(sizes.size()));
        sizes.push_back({t.width, t.height, t.sampler.nearest ? 1 : 0, mode(t.sampler.u) + 4 * mode(t.sampler.v)});
        add_mip_levels(texels, t.width, t.height);
        scene.texels.push_back(std::move(texels));
    }
    for (size_t i = 0; i < sizes.size(); ++i) scene.textures.push_back({scene.texels[i].data(), sizes[i]});

    scene.materials = gpu_materials(data, numbers);
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        const uint32_t number = static_cast<uint32_t>(scene.instances.size());
        scene.instances.push_back(gpu_instance(data, instance));
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            glm::vec3 c[3];
            for (uint32_t k = 0; k < 3; ++k) {
                c[k] = instance.world * glm::vec4(data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]].position, 1.0f);
            }
            scene.triangles.push_back({glm::vec4(c[0], 0), glm::vec4(c[1] - c[0], 0), glm::vec4(c[2] - c[0], 0),
                                       {number, i, scene.instances.back().geometry.w, 0}});
        }
    }
    if (scene.triangles.empty() || !compact_triangles(data, scene.compact)) return false;
    build(scene, 0, static_cast<uint32_t>(scene.triangles.size()));
    return true;
}

template <typename T>
VkDeviceAddress address(const std::vector<T>& items)
{
    return reinterpret_cast<VkDeviceAddress>(items.data());
}
