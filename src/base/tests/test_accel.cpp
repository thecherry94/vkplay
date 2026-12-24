// Shoots rays through acceleration structures (accel.h, raytrace.slang) and
// compares every answer with a search through all triangles on the CPU, in
// double precision, written without looking at how the GPU side does it.
//   test_accel [GPU name or number]
//   test_accel moving [GPU name or number]   things that move: the top level built anew for each moment
//   test_accel skins [GPU name or number]    meshes that bend: vertices, refits and builds as well
// One GPU per run. Anything suspicious ends it before the next piece of work
// is submitted: a GPU sent to the wrong memory can take the desktop down.
#include "base/accel.h"
#include "base/compute.h"
#include "base/gpu.h"
#include "base/moving.h"
#include "base/skinning.h"
#include "base/tests/test_accel_scenes.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace {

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

constexpr size_t kPortion = 1024;       // rays per submission
constexpr uint32_t kWaitSeconds = 3;    // for one submission
constexpr double kSlowMs = 250;         // GPU time of one portion that makes us stop

double seconds_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

struct Loaded {
    TextureTable table;
    GpuImage white;
    VkSampler sampler = VK_NULL_HANDLE;
    Model model;
    SceneAccel accel;
    VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;      // what rays are shot at
};

bool load(Gpu& gpu, const ModelData& data, Loaded& out)
{
    const uint8_t white[4] = {255, 255, 255, 255};
    return texture_table_create(gpu, out.table) && sampler_create(gpu, out.sampler) &&
           texture_create(gpu, white, 1, 1, out.white) &&
           texture_table_add(gpu, out.table, out.white.view, out.sampler) == 0 &&
           model_upload(gpu, data, out.table, out.model) && validation_error_count() == 0 &&
           accel_build(gpu, data, out.model, out.accel) && validation_error_count() == 0;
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
    const VkQueryPoolCreateInfo query_info = {
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP,
        .queryCount = 2,
    };
    VkPhysicalDeviceProperties props = {};
    vkGetPhysicalDeviceProperties(gpu.physical, &props);
    VkDescriptorSetLayout scene_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkQueryPool queries = VK_NULL_HANDLE;
    GpuBuffer in, out;
    results.resize(rays.size());
    const VkDeviceSize bytes = results.size() * sizeof(Result);
    const auto start = std::chrono::steady_clock::now();
    bool ok = vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &scene_layout) == VK_SUCCESS &&
              vkCreateQueryPool(gpu.device, &query_info, nullptr, &queries) == VK_SUCCESS;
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
             buffer_create(gpu, bytes, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out);
    }
    const double setup = seconds_since(start);
    std::vector<double> times;
    // book-begin: portions
    for (size_t first = 0; ok && first < rays.size(); first += kPortion) {
        if (validation_error_count() > 0) {
            std::printf("FAIL validation errors; nothing more is submitted\n");
            ok = false;
            break;
        }
        const size_t count = std::min(kPortion, rays.size() - first);
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            vkCmdResetQueryPool(cmd, queries, 0, 2);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &l.table.set, 0, nullptr);
            const VkWriteDescriptorSetAccelerationStructureKHR scene = {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
                .accelerationStructureCount = 1,
                .pAccelerationStructures = &l.tlas,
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
                .rays = buffer_address(gpu, in) + first * sizeof(Ray),
                .results = buffer_address(gpu, out) + first * sizeof(Result),
                .count = static_cast<uint32_t>(count),
            };
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
            vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, queries, 0);
            vkCmdDispatch(cmd, (push.count + 63) / 64, 1, 1);
            vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, queries, 1);
        });
        uint64_t ticks[2] = {};
        ok = ok && vkGetQueryPoolResults(gpu.device, queries, 0, 2, sizeof(ticks), ticks, sizeof(ticks[0]),
                                         VK_QUERY_RESULT_64_BIT) == VK_SUCCESS;
        if (!ok) break;
        times.push_back(static_cast<double>(ticks[1] - ticks[0]) * props.limits.timestampPeriod * 1e-6);
        if (times.back() > kSlowMs) {
            std::printf("FAIL %zu rays kept the GPU busy for %.0f ms; nothing more is submitted\n", count, times.back());
            ok = false;
        }
    }
    // book-end: portions
    ok = ok && buffer_read(gpu, out, results.data(), bytes);
    std::printf("  %.2f s of preparation; GPU ms for each %zu rays:", setup, kPortion);
    for (double ms : times) std::printf(" %.2f", ms);
    std::printf("\n");
    std::fflush(stdout);
    vkDestroyQueryPool(gpu.device, queries, nullptr);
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
    size_t rays = 0, skipped = 0, wrong = 0, holes = 0, ties = 0, misses = 0, gave_up = 0;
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
        if (got.blocked >> 1) ++tally.gave_up;
        const auto sure = std::find_if(hits.begin(), hits.end(), [](const RefHit& h) { return h.sure; });

        // Blocked: one sure hit settles it, wherever the unsure ones are.
        bool skipped = false;
        if (sure != hits.end() || hits.empty()) {
            if (((got.blocked & 1) != 0) != (sure != hits.end())) {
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
    loaded.tlas = loaded.accel.tlas;
    const std::vector<Object> objects = reference_objects(data);
    Tally tally;
    tally.seen.resize(objects.size());
    std::vector<Ray> rays = make_rays(objects, aimed, random);
    for (int round = 0; round < 2; ++round) {
        std::vector<Expected> expected(rays.size());
        const auto start = std::chrono::steady_clock::now();
        on_all_cores(rays.size(), [&](size_t i) { expected[i] = search(data, objects, rays[i]); });
        std::printf("%s: %zu rays searched on the CPU in %.1f s\n", name, rays.size(), seconds_since(start));
        std::vector<Result> results;
        if (!shoot(gpu, loaded, rays, results)) {
            std::printf("FAIL %s: cannot trace\n", name);
            ++g_failures;
            break;
        }
        compare(rays, expected, results, objects, tally);
        if (tally.wrong > 0) break;
        rays = shortened(rays, expected);
    }
    unload(gpu, loaded);

    std::printf("%s: %zu rays, %zu wrong, %zu skipped (%.2f %%), %zu misses, %zu through a hole, %zu on surfaces lying in one another\n",
                name, tally.rays, tally.wrong, tally.skipped, 100.0 * tally.skipped / tally.rays, tally.misses, tally.holes,
                tally.ties);
    if (tally.wrong > 0) ++g_failures;
    CHECK(tally.gave_up == 0);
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

// book-begin: moving
// Things at one moment after another, in both frame slots in turn: what rays
// find must be where the animation puts it, in its new size, mirrored if it is
// now, and nowhere if it has shrunk to nothing.
void check_moving(Gpu& gpu, const ModelData& data)
{
    ModelData own = data;
    Loaded loaded;
    MovingBuffers buffers;
    if (!load(gpu, own, loaded)) {
        std::printf("FAIL moving scene: cannot build the acceleration structures\n");
        ++g_failures;
        unload(gpu, loaded);
        return;
    }
    MovingScene scene = moving_scene(own, loaded.model.moving, loaded.model.draws);
    CHECK(loaded.accel.tlas == VK_NULL_HANDLE && !scene.objects.empty() && moving_create(gpu, scene, loaded.model, buffers));
    // 1 s: the flipper has no width; from then on it is its own mirror image.
    // The slots take turns. Built anew are both at first, the one that sees the
    // flipper go and come, and the other after two refits.
    const double moments[] = {0, 0.37, 1, 1.7, 2.9, 2.9, 3.5, 3.9};
    const uint32_t ages[] = {0, 0, 0, 1, 0, 2, 1, 0};
    uint32_t frame = 0;
    size_t hidden = 0, mirrored = 0;
    for (const double time : moments) {
        if (g_failures > 0 || validation_error_count() > 0) break;     // nothing more is submitted
        moving_step(scene, time, false);
        const uint32_t slot = frame++ % kFramesInFlight;
        const bool ran = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            loaded.tlas = accel_move(gpu, loaded.accel, cmd, slot, scene.worlds, scene.shown, 2);
            if (loaded.tlas && !moving_upload(gpu, buffers, cmd, slot, scene, loaded.model, {})) loaded.tlas = VK_NULL_HANDLE;
        });
        CHECK(loaded.accel.turns[slot].age == ages[frame - 1]);
        if (!ran || !loaded.tlas) {
            std::printf("FAIL moving scene: cannot move things to %.2f s\n", time);
            ++g_failures;
            break;
        }
        ModelData placed = data;
        for (size_t i = 0; i < scene.objects.size(); ++i) {
            const MovingObject& o = scene.objects[i];
            for (uint32_t k = o.first; k < o.first + o.count; ++k) {
                placed.instances[scene.first_instance + k].world = scene.shown[i] ? scene.worlds[i] : glm::mat4(0.0f);
            }
            hidden += !scene.shown[i];
            mirrored += is_mirrored(scene.worlds[i]);
        }
        const std::vector<Object> objects = reference_objects(placed);
        const std::vector<Ray> rays = make_rays(objects, 4000, 2000);
        std::vector<Expected> expected(rays.size());
        on_all_cores(rays.size(), [&](size_t i) { expected[i] = search(placed, objects, rays[i]); });
        std::vector<Result> results;
        if (!shoot(gpu, loaded, rays, results)) {
            std::printf("FAIL moving scene: cannot trace\n");
            ++g_failures;
            break;
        }
        Tally tally;
        tally.seen.resize(objects.size());
        compare(rays, expected, results, objects, tally);
        std::printf("moving scene at %.2f s: %zu rays, %zu wrong, %zu skipped, %zu misses\n", time, tally.rays, tally.wrong, tally.skipped, tally.misses);
        CHECK(tally.wrong == 0 && tally.gave_up == 0 && tally.misses >= 100);
        CHECK(static_cast<double>(tally.skipped) < kMaxSkipped * static_cast<double>(tally.rays));
        for (size_t i = 0; i < objects.size(); ++i) CHECK(objects[i].radius < kVanishing || tally.seen[i][1] >= 50);
    }
    CHECK(hidden == 1 && mirrored >= 3);
    moving_destroy(gpu, buffers);
    unload(gpu, loaded);
}
// book-end: moving

// book-begin: skins
// Meshes bent by joints, at one moment after another: vertices written, their
// structures built, refitted and built anew, and the top level around them. What
// rays find must be where plain arithmetic puts the vertices.
void check_skins(Gpu& gpu, const ModelData& data)
{
    ModelData own = data;
    Loaded loaded;
    MovingBuffers buffers;
    Skinning skinning;
    const bool ready = load(gpu, own, loaded);
    MovingScene scene = ready ? moving_scene(own, loaded.model.moving, loaded.model.draws) : MovingScene{};
    if (!ready || !moving_create(gpu, scene, loaded.model, buffers) || !skinning_create(gpu, scene, loaded.model, skinning)) {
        std::printf("FAIL skins: cannot build what they need\n");
        ++g_failures;
        skinning_destroy(gpu, skinning);
        moving_destroy(gpu, buffers);
        unload(gpu, loaded);
        return;
    }
    CHECK(loaded.accel.bent.blas.size() == 4 && loaded.accel.bent.ages == std::vector<uint32_t>(4, kNeverBuilt));
    // Built, refitted three times (once without any change, so not at all),
    // built anew after two refits, refitted again.
    const double moments[] = {0, 0.37, 1.3, 1.3, 1.9, 2.9, 3.5};
    uint32_t frame = 0;
    for (const double time : moments) {
        if (g_failures > 0 || validation_error_count() > 0) break;     // nothing more is submitted
        moving_step(scene, time, false);
        const uint32_t slot = frame++ % kFramesInFlight;
        const bool ran = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            bool changed = false;
            bool ok = skinning_record(gpu, skinning, cmd, slot, scene, loaded.model, frame == 1, 0, changed);
            if (ok && changed) ok = accel_bend(gpu, loaded.accel, cmd, 2);
            loaded.tlas = ok ? accel_move(gpu, loaded.accel, cmd, slot, scene.worlds, scene.shown) : VK_NULL_HANDLE;
            if (loaded.tlas && !moving_upload(gpu, buffers, cmd, slot, scene, loaded.model, {})) loaded.tlas = VK_NULL_HANDLE;
        });
        if (!ran || !loaded.tlas) {
            std::printf("FAIL skins: cannot bend them as at %.2f s\n", time);
            ++g_failures;
            break;
        }
        ModelData placed = data;
        uint32_t first_joint = 0;
        for (const SkinnedPart& part : data.skinned) {
            first_joint = 0;
            for (uint32_t i = 0; i < part.skin; ++i) first_joint += static_cast<uint32_t>(data.skins[i].joints.size());
            const Primitive& p = data.primitives[part.primitive];
            for (uint32_t v = 0; v < p.vertex_count; ++v) {
                placed.vertices[p.first_vertex + v] = skin_vertex(data.rest[part.first_rest + v], data.weights[part.first_rest + v],
                                                                  std::span(scene.joints).subspan(first_joint), part.side);
            }
        }
        const std::vector<Object> objects = reference_objects(placed);
        const std::vector<Ray> rays = make_rays(objects, 4000, 2000);
        std::vector<Expected> expected(rays.size());
        on_all_cores(rays.size(), [&](size_t i) { expected[i] = search(placed, objects, rays[i]); });
        std::vector<Result> results;
        if (!shoot(gpu, loaded, rays, results)) {
            std::printf("FAIL skins: cannot trace\n");
            ++g_failures;
            break;
        }
        Tally tally;
        tally.seen.resize(objects.size());
        compare(rays, expected, results, objects, tally);
        std::printf("skins at %.2f s, %u frames after a build: %zu rays, %zu wrong, %zu skipped, %zu misses, %zu through a hole\n", time,
                    loaded.accel.bent.ages[0], tally.rays, tally.wrong, tally.skipped, tally.misses, tally.holes);
        CHECK(tally.wrong == 0 && tally.gave_up == 0 && tally.misses >= 100 && tally.holes > 0);
        CHECK(static_cast<double>(tally.skipped) < kMaxSkipped * static_cast<double>(tally.rays));
        for (size_t i = 0; i < objects.size(); ++i) CHECK(tally.seen[i][1] >= 50);
    }
    CHECK(loaded.accel.bent.ages == std::vector<uint32_t>(4, 2));
    skinning_destroy(gpu, skinning);
    moving_destroy(gpu, buffers);
    unload(gpu, loaded);
}
// book-end: skins

}   // namespace

int main(int argc, char** argv)
{
    ModelData data;
    if (!model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data)) return 1;
    const bool skins = argc > 1 && std::string(argv[1]) == "skins";
    const bool moving = skins || (argc > 1 && std::string(argv[1]) == "moving");
    const std::string selector = argc > (moving ? 2 : 1) ? argv[moving ? 2 : 1] : "";
    if (moving) {
        data = {};
        if (!model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / (skins ? "skin_scene.gltf" : "moving_scene.gltf"), data)) return 1;
        check_plan(skins ? "skins" : "moving scene", data);
        if (g_failures > 0) return 1;      // not fit to be shown to a GPU
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = selector}, gpu)) return 1;
        gpu.wait_limit_seconds = kWaitSeconds;
        if (skins) check_skins(gpu, data);
        else check_moving(gpu, data);
        gpu_destroy(gpu);
        CHECK(validation_error_count() == 0);
        if (g_failures == 0) std::printf("rays find moving things where they are\n");
        return g_failures == 0 ? 0 : 1;
    }
    const ModelData awkward = awkward_scene(data);
    check_nodes(data);
    check_plan("test scene", data);
    check_plan("awkward scene", awkward);
    if (g_failures > 0) return 1;          // not fit to be shown to a GPU

    Gpu gpu;
    const GpuDesc desc = {.validate = true, .validate_required = true, .present = false, .selector = selector};
    if (!gpu_create(desc, gpu)) return 1;
    gpu.wait_limit_seconds = kWaitSeconds;
    check_model(gpu, "test scene", data, 20000, 10000);
    if (g_failures == 0 && validation_error_count() == 0) check_model(gpu, "awkward scene", awkward, 30000, 10000, 36);
    gpu_destroy(gpu);
    CHECK(validation_error_count() == 0);
    if (g_failures == 0) std::printf("all acceleration structure tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
