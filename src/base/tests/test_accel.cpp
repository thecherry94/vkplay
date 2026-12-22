// Shoots rays through acceleration structures (accel.h, raytrace.slang) and
// compares every answer with a search through all triangles on the CPU, in
// double precision, written without looking at how the GPU side does it.
//   test_accel [GPU name or number]
#include "base/accel.h"
#include "base/compute.h"
#include "base/gpu.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// Must match Ray, Result and Push in test_accel_probe.slang.
struct Ray {
    glm::vec3 origin;
    float t_min;
    glm::vec3 direction;
    float t_max;
};
struct Result {
    uint32_t found, instance, triangle, front;
    glm::vec2 bary;
    float t;
    uint32_t blocked;
};
struct Push {
    VkDeviceAddress vertices, indices, instances, materials, rays, results;
    uint32_t count;
};

// ---- The reference ---------------------------------------------------------

// A ray this close to an edge may be seen on either side of it.
constexpr double kEdge = 3e-5;        // metres
// Alpha this close to the cutoff may fall on either side: the GPU blends
// texels with weights of 8 bits.
constexpr double kAlpha = 0.01;
constexpr double kMaxSkipped = 0.03;  // of all rays
constexpr double kVanishing = 0.011;  // an object with a smaller radius is too small to be hit

// Plain structs: glm's operators are slow in a debug build.
struct V {
    double x, y, z;
};
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(V a) { return std::sqrt(dot(a, a)); }
V vec(glm::vec3 v) { return {v.x, v.y, v.z}; }

struct Triangle {
    V a, b, c, n;            // n = (b - a) x (c - a), in the world
    double uv[3][2];
};
struct Object {
    std::vector<Triangle> triangles;
    V center;
    double radius;
    bool mirrored = false;
    const MaterialData* material = nullptr;
};

std::vector<Object> reference_objects(const ModelData& data)
{
    std::vector<Object> objects;
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        const glm::dmat4 m(instance.world);
        const auto place = [&](glm::vec3 v) {
            return V{m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z + m[3][0],
                     m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z + m[3][1],
                     m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z + m[3][2]};
        };
        Object o;
        V lo = {1e300, 1e300, 1e300}, hi = {-1e300, -1e300, -1e300};
        for (uint32_t i = 0; i < p.index_count; i += 3) {
            Triangle t;
            V* corners[3] = {&t.a, &t.b, &t.c};
            for (int k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + i + k]];
                *corners[k] = place(v.position);
                t.uv[k][0] = v.u;
                t.uv[k][1] = v.v;
                lo = {std::min(lo.x, corners[k]->x), std::min(lo.y, corners[k]->y), std::min(lo.z, corners[k]->z)};
                hi = {std::max(hi.x, corners[k]->x), std::max(hi.y, corners[k]->y), std::max(hi.z, corners[k]->z)};
            }
            t.n = cross(t.b - t.a, t.c - t.a);
            o.triangles.push_back(t);
        }
        o.center = (lo + hi) * 0.5;
        o.radius = length(hi - lo) * 0.5 + 0.01;
        o.mirrored = glm::determinant(glm::dmat3(instance.world)) < 0;
        o.material = &data.materials[p.material];
        objects.push_back(std::move(o));
    }
    return objects;
}

int wrap(int i, int n, SamplerDesc::Wrap mode)
{
    if (mode == SamplerDesc::Wrap::Clamp) return std::clamp(i, 0, n - 1);
    if (mode == SamplerDesc::Wrap::Repeat) return ((i % n) + n) % n;
    const int j = ((i % (2 * n)) + 2 * n) % (2 * n);
    return j < n ? j : 2 * n - 1 - j;
}

double alpha_at(const ModelData& data, const MaterialData& m, double u, double v)
{
    if (m.tex_base_color < 0) return m.base_color.a;
    const TextureData& t = data.textures[m.tex_base_color];
    const double x = u * t.width - 0.5, y = v * t.height - 0.5;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const double fx = x - x0, fy = y - y0;
    double sum = 0;
    for (int k = 0; k < 4; ++k) {
        const int px = wrap(x0 + (k & 1), static_cast<int>(t.width), t.sampler.u);
        const int py = wrap(y0 + (k >> 1), static_cast<int>(t.height), t.sampler.v);
        const double weight = (k & 1 ? fx : 1 - fx) * (k >> 1 ? fy : 1 - fy);
        sum += weight * t.rgba[(static_cast<size_t>(py) * t.width + px) * 4 + 3] / 255.0;
    }
    return m.base_color.a * sum;
}

struct RefHit {
    uint32_t instance, triangle;
    double t, tolerance;
    double b1, b2;
    bool front;
    bool sure;               // false: too close to an edge or to the border of a hole
};
struct Expected {
    std::vector<RefHit> hits;     // every one within reach, nearest first
    bool through_hole = false;    // passed a hole before the first sure hit
};

Expected search(const ModelData& data, const std::vector<Object>& objects, const Ray& ray)
{
    const V o = vec(ray.origin), d = vec(ray.direction);
    const double dd = dot(d, d);
    Expected e;
    double hole = 1e300;
    for (uint32_t i = 0; i < objects.size(); ++i) {
        const Object& object = objects[i];
        if (length(cross(object.center - o, d)) > object.radius * std::sqrt(dd)) continue;
        for (uint32_t k = 0; k < object.triangles.size(); ++k) {
            const Triangle& t = object.triangles[k];
            const V corners[3] = {t.a - o, t.b - o, t.c - o};
            // On which side of each edge's line the ray passes, and how far.
            double side[3];
            for (int j = 0; j < 3; ++j) {
                const V from = corners[(j + 1) % 3], edge = corners[(j + 2) % 3] - from;
                const V across = cross(edge, d);
                const double l = length(across);
                side[j] = l > 0 ? dot(from, across) / l : 0;
            }
            const double lo = std::min({side[0], side[1], side[2]}), hi = std::max({side[0], side[1], side[2]});
            if (lo < -kEdge && hi > kEdge) continue;
            const double nd = dot(t.n, d), area = length(t.n);
            const double longest = std::max({dot(t.b - t.a, t.b - t.a), dot(t.c - t.a, t.c - t.a), dot(t.c - t.b, t.c - t.b)});
            if (area < 1e-9 * longest || longest == 0) continue;       // no area: nothing to hit
            const double cosine = std::abs(nd) / (area * std::sqrt(dd));
            if (cosine < 1e-9) continue;                                // along the surface
            RefHit h = {.instance = i, .triangle = k};
            h.t = dot(t.n, corners[0]) / nd;
            h.tolerance = 1e-5 / std::sqrt(dd) / cosine;
            if (h.t < ray.t_min - h.tolerance || h.t > ray.t_max + h.tolerance) continue;
            h.sure = !(lo < kEdge && hi > -kEdge) && h.t > ray.t_min + h.tolerance && h.t < ray.t_max - h.tolerance;
            const V p = d * h.t - corners[0];
            const double nn = dot(t.n, t.n);
            h.b1 = dot(cross(p, t.c - t.a), t.n) / nn;
            h.b2 = dot(cross(t.b - t.a, p), t.n) / nn;
            h.front = (nd < 0) != object.mirrored;
            if (object.material->alpha_mask) {
                const double b0 = 1 - h.b1 - h.b2;
                const double alpha = alpha_at(data, *object.material, b0 * t.uv[0][0] + h.b1 * t.uv[1][0] + h.b2 * t.uv[2][0],
                                              b0 * t.uv[0][1] + h.b1 * t.uv[1][1] + h.b2 * t.uv[2][1]);
                const double above = alpha - object.material->alpha_cutoff;
                if (above < -kAlpha) {
                    if (h.sure) hole = std::min(hole, h.t);
                    continue;
                }
                if (above < kAlpha) h.sure = false;
            }
            e.hits.push_back(h);
        }
    }
    std::sort(e.hits.begin(), e.hits.end(), [](const RefHit& a, const RefHit& b) { return a.t < b.t; });
    const auto first = std::find_if(e.hits.begin(), e.hits.end(), [](const RefHit& h) { return h.sure; });
    e.through_hole = hole < (first == e.hits.end() ? 1e299 : first->t);
    return e;
}

template <typename F>
void on_all_cores(size_t count, const F& work)
{
    std::atomic<size_t> next = 0;
    const auto loop = [&] {
        for (size_t i = next++; i < count; i = next++) work(i);
    };
    std::vector<std::thread> threads;
    for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); ++i) threads.emplace_back(loop);
    loop();
    for (std::thread& thread : threads) thread.join();
}

// ---- The GPU side ----------------------------------------------------------

struct Loaded {
    TextureTable table;
    GpuImage white;
    VkSampler sampler = VK_NULL_HANDLE;
    Model model;
    SceneAccel accel;
};

bool load(Gpu& gpu, const ModelData& data, Loaded& out)
{
    const uint8_t white[4] = {255, 255, 255, 255};
    return texture_table_create(gpu, out.table) && sampler_create(gpu, out.sampler) &&
           texture_create(gpu, white, 1, 1, out.white) &&
           texture_table_add(gpu, out.table, out.white.view, out.sampler) == 0 &&
           model_upload(gpu, data, out.table, out.model) && accel_build(gpu, data, out.model, out.accel);
}

void unload(Gpu& gpu, Loaded& l)
{
    accel_destroy(gpu, l.accel);
    model_destroy(gpu, l.model);
    image_destroy(gpu, l.white);
    vkDestroySampler(gpu.device, l.sampler, nullptr);
    texture_table_destroy(gpu, l.table);
}

bool shoot(Gpu& gpu, const Loaded& l, const std::vector<Ray>& rays, std::vector<Result>& results)
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDescriptorSetLayoutBinding binding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    };
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = 1,
        .pBindings = &binding,
    };
    VkDescriptorSetLayout scene_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    GpuBuffer in, out;
    results.resize(rays.size());
    const VkDeviceSize bytes = results.size() * sizeof(Result);
    bool ok = vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &scene_layout) == VK_SUCCESS;
    if (ok) {
        const VkDescriptorSetLayout sets[] = {l.table.layout, scene_layout};
        const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
        const VkPipelineLayoutCreateInfo layout_info = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .setLayoutCount = 2,
            .pSetLayouts = sets,
            .pushConstantRangeCount = 1,
            .pPushConstantRanges = &range,
        };
        ok = vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout) == VK_SUCCESS &&
             compute_pipeline_create(gpu, "test_accel_probe.spv", "shoot", layout, pipeline) &&
             buffer_create_with_data(gpu, usage, rays.data(), rays.size() * sizeof(Ray), in) &&
             buffer_create(gpu, bytes, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out) &&
             gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                 vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                 vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &l.table.set, 0, nullptr);
                 const VkWriteDescriptorSetAccelerationStructureKHR scene = {
                     .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
                     .accelerationStructureCount = 1,
                     .pAccelerationStructures = &l.accel.tlas,
                 };
                 const VkWriteDescriptorSet write = {
                     .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                     .pNext = &scene,
                     .dstBinding = 0,
                     .descriptorCount = 1,
                     .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
                 };
                 vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 1, 1, &write);
                 const Push push = {
                     .vertices = buffer_address(gpu, l.model.vertices),
                     .indices = buffer_address(gpu, l.model.indices),
                     .instances = buffer_address(gpu, l.model.instances),
                     .materials = buffer_address(gpu, l.model.materials),
                     .rays = buffer_address(gpu, in),
                     .results = buffer_address(gpu, out),
                     .count = static_cast<uint32_t>(rays.size()),
                 };
                 vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                 vkCmdDispatch(cmd, (push.count + 63) / 64, 1, 1);
             }) &&
             buffer_read(gpu, out, results.data(), bytes);
    }
    vkDestroyPipeline(gpu.device, pipeline, nullptr);
    vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    vkDestroyDescriptorSetLayout(gpu.device, scene_layout, nullptr);
    buffer_destroy(gpu, in);
    buffer_destroy(gpu, out);
    return ok;
}

// ---- Rays ------------------------------------------------------------------

struct Random {
    std::mt19937 engine{12345};
    // Not std::uniform_real_distribution: its results differ between libraries.
    double operator()(double lo, double hi) { return lo + (hi - lo) * (engine() / 4294967296.0); }
    V direction()
    {
        for (;;) {
            const V v = {(*this)(-1, 1), (*this)(-1, 1), (*this)(-1, 1)};
            const double l = length(v);
            if (l > 0.1 && l < 1) return v * (1 / l);
        }
    }
};

Ray make_ray(V origin, V direction, double t_min = 0, double t_max = 1e4)
{
    return {{float(origin.x), float(origin.y), float(origin.z)}, float(t_min),
            {float(direction.x), float(direction.y), float(direction.z)}, float(t_max)};
}

std::vector<Ray> make_rays(const std::vector<Object>& objects, size_t aimed, size_t random)
{
    Random r;
    std::vector<Ray> rays;
    for (size_t i = 0; i < random; ++i) {
        rays.push_back(make_ray({r(-6, 6), r(-1, 5), r(-6, 6)}, r.direction()));
    }
    // At a random point of a random triangle of each object in turn, from a
    // random side: small objects get as many as large ones. The length of
    // the direction varies, because distances are counted in lengths.
    for (size_t i = 0; i < aimed; ++i) {
        const Object& o = objects[i % objects.size()];
        if (o.radius < kVanishing) continue;
        const Triangle& t = o.triangles[static_cast<size_t>(r(0, static_cast<double>(o.triangles.size())))];
        double b1 = r(0, 1), b2 = r(0, 1);
        if (b1 + b2 > 1) {
            b1 = 1 - b1;
            b2 = 1 - b2;
        }
        const V target = t.a + (t.b - t.a) * b1 + (t.c - t.a) * b2;
        const V d = r.direction();
        rays.push_back(make_ray(target - d * r(0.05, 6), d * r(0.5, 2)));
    }
    return rays;
}

// The same rays, ending just before or beginning just behind what they hit.
std::vector<Ray> shortened(const std::vector<Ray>& rays, const std::vector<Expected>& expected)
{
    std::vector<Ray> out;
    for (size_t i = 0; i < rays.size(); ++i) {
        if (expected[i].hits.empty()) continue;
        const float t = static_cast<float>(expected[i].hits[0].t);
        Ray ray = rays[i];
        const float gap = 2e-3f;
        if (i % 3 == 0) ray.t_max = t - gap;
        else if (i % 3 == 1) ray.t_max = t + gap;
        else ray.t_min = t + gap;
        if (ray.t_max > ray.t_min) out.push_back(ray);
    }
    return out;
}

// ---- Comparing -------------------------------------------------------------

struct Tally {
    size_t rays = 0, skipped = 0, wrong = 0, holes = 0, ties = 0, misses = 0;
    std::vector<std::array<size_t, 2>> seen;   // per instance: from the back, from the front
};

void complain(Tally& tally, const char* what, const Ray& r, const Result& got, const RefHit* want)
{
    if (tally.wrong++ >= 8) return;
    std::printf("FAIL %s: ray (%g %g %g) -> (%g %g %g), t %g to %g\n", what, r.origin.x, r.origin.y, r.origin.z,
                r.direction.x, r.direction.y, r.direction.z, r.t_min, r.t_max);
    std::printf("     got  %s instance %u triangle %u t %.7g front %u\n", got.found ? "hit " : "miss", got.instance,
                got.triangle, got.t, got.front);
    if (want) std::printf("     want hit  instance %u triangle %u t %.7g front %d\n", want->instance, want->triangle, want->t, want->front);
    else std::printf("     want miss\n");
}

void compare(const std::vector<Ray>& rays, const std::vector<Expected>& expected, const std::vector<Result>& results,
             const std::vector<Object>& objects, Tally& tally)
{
    for (size_t i = 0; i < rays.size(); ++i) {
        const std::vector<RefHit>& hits = expected[i].hits;
        const Result& got = results[i];
        ++tally.rays;
        const auto sure = std::find_if(hits.begin(), hits.end(), [](const RefHit& h) { return h.sure; });

        // Blocked: one sure hit settles it, wherever the unsure ones are.
        bool skipped = false;
        if (sure != hits.end() || hits.empty()) {
            if ((got.blocked != 0) != (sure != hits.end())) {
                complain(tally, "ray_blocked", rays[i], got, hits.empty() ? nullptr : &*sure);
            }
        } else {
            skipped = true;
        }

        // Closest: every unsure hit not behind the first sure one counts.
        const double end = sure == hits.end() ? 1e300 : sure->t + sure->tolerance;
        if (std::any_of(hits.begin(), hits.end(), [&](const RefHit& h) { return !h.sure && h.t - h.tolerance <= end; })) {
            skipped = true;
        } else if (sure == hits.end()) {
            ++tally.misses;
            if (got.found) complain(tally, "trace_closest", rays[i], got, nullptr);
        } else {
            // Surfaces lying in one another: any of them will do.
            const RefHit* match = nullptr;
            size_t candidates = 0;
            for (const RefHit& h : hits) {
                if (h.t > end + h.tolerance) continue;
                ++candidates;
                if (got.found && h.instance == got.instance && h.triangle == got.triangle) match = &h;
            }
            if (candidates > 1) ++tally.ties;
            if (!match || std::abs(match->t - got.t) > match->tolerance) {
                complain(tally, "trace_closest", rays[i], got, &*sure);
            } else if (match->front != (got.front != 0)) {
                complain(tally, "front or back", rays[i], got, match);
            } else {
                const Triangle& t = objects[match->instance].triangles[match->triangle];
                const V off = (t.b - t.a) * (got.bary.x - match->b1) + (t.c - t.a) * (got.bary.y - match->b2);
                if (length(off) > 2 * match->tolerance * length(vec(rays[i].direction)) + 1e-5) {
                    complain(tally, "place within the triangle", rays[i], got, match);
                }
                ++tally.seen[match->instance][match->front ? 1 : 0];
                if (expected[i].through_hole) ++tally.holes;
            }
        }
        if (skipped) ++tally.skipped;
    }
}

void check_model(Gpu& gpu, const char* name, const ModelData& data, size_t aimed, size_t random,
                 size_t too_thin_inside = SIZE_MAX)
{
    Loaded loaded;
    if (!load(gpu, data, loaded)) {
        std::printf("FAIL %s: cannot build the acceleration structures\n", name);
        ++g_failures;
        unload(gpu, loaded);
        return;
    }
    const std::vector<Object> objects = reference_objects(data);
    Tally tally;
    tally.seen.resize(objects.size());
    std::vector<Ray> rays = make_rays(objects, aimed, random);
    for (int round = 0; round < 2; ++round) {
        std::vector<Expected> expected(rays.size());
        on_all_cores(rays.size(), [&](size_t i) { expected[i] = search(data, objects, rays[i]); });
        std::vector<Result> results;
        if (!shoot(gpu, loaded, rays, results)) {
            std::printf("FAIL %s: cannot trace\n", name);
            ++g_failures;
            break;
        }
        compare(rays, expected, results, objects, tally);
        rays = shortened(rays, expected);
    }
    unload(gpu, loaded);

    std::printf("%s: %zu rays, %zu wrong, %zu skipped (%.2f %%), %zu misses, %zu through a hole, %zu on surfaces lying in one another\n",
                name, tally.rays, tally.wrong, tally.skipped, 100.0 * tally.skipped / tally.rays, tally.misses, tally.holes,
                tally.ties);
    if (tally.wrong > 0) ++g_failures;
    CHECK(tally.rays >= 20000);
    CHECK(static_cast<double>(tally.skipped) < kMaxSkipped * static_cast<double>(tally.rays));
    CHECK(tally.holes >= 100);
    CHECK(tally.misses >= 100);
    // Every object was seen, and from both sides: closed ones from the
    // inside too, except one with no room for a ray to start there.
    for (size_t i = 0; i < objects.size(); ++i) {
        const auto [back, front] = tally.seen[i];
        if (objects[i].radius < kVanishing) continue;
        if (front < 50 || (back < 50 && i != too_thin_inside)) {
            std::printf("FAIL %s: object %zu was only seen %zu times from the front and %zu from the back\n", name, i,
                        front, back);
            ++g_failures;
        }
    }
}

// ---- A harder scene --------------------------------------------------------

// The test scene has one part per mesh and one masked material. This has a
// mesh of five parts, two of them masked with different pictures, placed in
// every awkward way. The parts do not overlap seen along z, so that all of
// them can be seen when flattened.
ModelData awkward_scene(const ModelData& from)
{
    ModelData m;
    m.vertices = from.vertices;
    m.indices = from.indices;
    m.materials = from.materials;
    m.textures = from.textures;

    MaterialData stripes;
    stripes.alpha_mask = true;
    stripes.alpha_cutoff = 0.3f;
    stripes.base_color.a = 0.6f;
    stripes.tex_base_color = static_cast<int>(m.textures.size());
    TextureData picture = {.width = 16, .height = 8};
    picture.sampler.v = SamplerDesc::Wrap::Mirror;
    for (int i = 0; i < 16 * 8; ++i) {
        for (int c = 0; c < 3; ++c) picture.rgba.push_back(200);
        picture.rgba.push_back((i % 16 < 6 || i / 16 < 2) ? 255 : 0);
    }
    m.textures.push_back(picture);
    m.materials.push_back(stripes);
    const uint32_t stripes_material = static_cast<uint32_t>(m.materials.size() - 1);

    const auto add = [&](uint32_t source, glm::vec3 offset, float uv_scale, uint32_t material) {
        Primitive p = from.primitives[source];
        const uint32_t first = p.first_vertex;
        p.first_vertex = static_cast<uint32_t>(m.vertices.size());
        p.material = material;
        for (uint32_t i = 0; i < p.vertex_count; ++i) {
            ModelVertex v = from.vertices[first + i];
            v.position += offset;
            v.u *= uv_scale;
            v.v *= uv_scale;
            m.vertices.push_back(v);
        }
        const uint32_t first_index = static_cast<uint32_t>(m.indices.size());
        for (uint32_t i = 0; i < p.index_count; ++i) m.indices.push_back(from.indices[p.first_index + i]);
        p.first_index = first_index;
        p.min += offset;
        p.max += offset;
        m.primitives.push_back(p);
    };
    add(6, {0, 0, 0.3f}, 1.0f, 5);                          // holes
    add(4, {0.2f, 1.1f, 0}, 1.0f, 2);                       // sphere
    add(7, {-1.1f, 0, -0.3f}, 1.0f, 6);                     // square
    add(6, {1.1f, 0.1f, 0.1f}, 3.0f, stripes_material);
    add(5, {1.3f, 1.2f, -0.2f}, 1.0f, 4);
    m.meshes = {{0, 0}, {0, 5}, {1, 2}, {2, 2}};            // one empty, one never placed

    const auto place = [&](uint32_t mesh, const glm::mat4& world) {
        m.nodes.push_back({mesh, static_cast<uint32_t>(m.instances.size()), world});
        for (uint32_t i = 0; i < m.meshes[mesh].primitive_count; ++i) {
            m.instances.push_back({m.meshes[mesh].first_primitive + i, world});
        }
    };
    // Columns: where the object's x, y and z go, and its position.
    const auto matrix = [](glm::vec3 x, glm::vec3 y, glm::vec3 z, glm::vec3 at) {
        return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(at, 1));
    };
    const glm::vec3 a = {0.36f, 0.48f, -0.8f}, b = {-0.8f, 0.6f, 0.0f}, c = {0.48f, 0.64f, 0.6f};   // a rotation
    place(1, matrix(a, b, c, {-4, 1, 0}));
    place(1, matrix(a * -1.0f, b, c, {-1, 1, 0}));                       // mirrored
    place(1, matrix(a * 1.5f, b * 0.3f, c * -0.7f, {2, 1, 0}));          // mirrored and squashed
    place(1, matrix(a, b + a * 0.8f, c, {-4, 1, -4}));                   // sheared
    place(1, matrix(a, b, glm::vec3(0), {-1, 1, -4}));                   // flattened along its own z
    place(1, matrix({0.36f, 0, -0.8f}, {-0.8f, 0, 0}, {0.48f, 0, 0.6f}, {2, 2, -4}));   // flattened onto the ground
    place(1, matrix(a, b * -1.0f, c * 1e-6f, {-4, 1, 4}));               // nearly flat, mirrored
    place(1, matrix(a, b, c * 1e-3f, {-1, 1, 4}));                       // thin, but not baked; its sphere is object 36
    place(1, matrix(a * 1e-13f, b * 1e-13f, c * 1e-13f, {5, 3, 5}));     // vanishing
    place(3, matrix({0, 0, -1}, {0, 1, 0}, {1, 0, 0}, {3, 1, 4}));       // another mesh, sharing parts
    return m;
}

// Meshes and nodes must describe the same instances as the flat list.
void check_nodes(const ModelData& m)
{
    size_t instance = 0;
    CHECK(m.meshes.size() == 16 && m.nodes.size() == 17);
    for (const NodeData& node : m.nodes) {
        CHECK(node.mesh < m.meshes.size() && node.first_instance == instance);
        if (node.mesh >= m.meshes.size()) return;
        const MeshRange& mesh = m.meshes[node.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i, ++instance) {
            CHECK(instance < m.instances.size() && m.instances[instance].primitive == mesh.first_primitive + i &&
                  m.instances[instance].world == node.world);
        }
    }
    CHECK(instance == m.instances.size());
}

}   // namespace

int main(int argc, char** argv)
{
    ModelData data;
    if (!model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data)) return 1;
    check_nodes(data);

    Gpu gpu;
    const GpuDesc desc = {.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""};
    if (!gpu_create(desc, gpu)) return 1;
    check_model(gpu, "test scene", data, 20000, 10000);
    check_model(gpu, "awkward scene", awkward_scene(data), 30000, 10000, 36);
    gpu_destroy(gpu);
    CHECK(validation_error_count() == 0);
    if (g_failures == 0) std::printf("all acceleration structure tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
