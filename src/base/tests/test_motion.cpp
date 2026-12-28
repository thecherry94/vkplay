// Tests jitter and motion vectors against the same things worked out in
// double precision from the camera poses alone.
//   test_motion --cpu      without a GPU: the shader translated to C++
//   test_motion [gpu]      on the GPU, and drawn into a G-buffer as well
#include "base/buffer.h"
#include "base/camera.h"
#include "base/compute.h"
#include "base/motion.h"
#include "base/pipeline.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

struct CpuGroups {   // what slangc generates for an entry point
    uint32_t first[3], end[3];
};
extern "C" void motion_of_points(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr VkExtent2D kSize = {1920, 1080};
int g_failures = 0;

void expect(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

// ---- The reference, in double precision --------------------------------------
struct Camera {
    glm::dvec3 position, right, up, forward;
    double tan_x, tan_y;
};

Camera camera_of(const CameraPose& pose, VkExtent2D extent)
{
    const double yaw = double(pose.yaw) * kPi / 180, pitch = double(pose.pitch) * kPi / 180;
    Camera c;
    c.position = pose.position;
    c.right = {std::cos(yaw), 0, -std::sin(yaw)};
    c.forward = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    c.up = glm::cross(c.right, c.forward);
    c.tan_y = std::tan(double(pose.fov_y) * kPi / 360);
    c.tan_x = c.tan_y * extent.width / extent.height;
    return c;
}

// Where a direction from the camera lands, in pixels, y down.
glm::dvec2 pixel_of(const Camera& c, glm::dvec3 from_camera, VkExtent2D extent)
{
    const double z = glm::dot(c.forward, from_camera);
    return {(glm::dot(c.right, from_camera) / z / c.tan_x * 0.5 + 0.5) * extent.width,
            (0.5 - glm::dot(c.up, from_camera) / z / c.tan_y * 0.5) * extent.height};
}

glm::dvec3 ray_through(const Camera& c, glm::dvec2 pixel, VkExtent2D extent)
{
    return c.forward + c.right * ((pixel.x / extent.width * 2 - 1) * c.tan_x) +
           c.up * ((1 - pixel.y / extent.height * 2) * c.tan_y);
}

CameraState state_of(const CameraPose& pose, VkExtent2D extent)
{
    return {camera_view(pose), camera_projection(pose.fov_y, float(extent.width) / float(extent.height)), pose.position};
}

// ---- Running the shader --------------------------------------------------------
struct PointsPush {
    VkDeviceAddress camera, points, came, normals, seen_came, results;
    uint32_t count;
};

bool run(Gpu* gpu, const MotionCamera& camera, const std::vector<glm::vec4>& points, std::vector<glm::vec4>& results,
         std::vector<glm::vec4> came = {}, std::vector<glm::vec4> normals = {}, std::vector<glm::vec4> seen_came = {})
{
    const uint32_t count = static_cast<uint32_t>(points.size());
    for (std::vector<glm::vec4>* v : {&came, &normals, &seen_came}) v->resize(count);
    results.assign(count, glm::vec4(0));
    if (!gpu) {
        struct {
            const MotionCamera* camera;
            const glm::vec4 *points, *came, *normals, *seen_came;
            glm::vec4* results;
            uint32_t count;
        } push = {&camera, points.data(), came.data(), normals.data(), seen_came.data(), results.data(), count};
        void* globals[] = {&push};
        CpuGroups groups = {{0, 0, 0}, {(count + 63) / 64, 1, 1}};
        motion_of_points(&groups, nullptr, globals);
        return true;
    }
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PointsPush)};
    const VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    GpuBuffer a, b, b2, b3, b4, c;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    const bool ok = buffer_create_with_data(*gpu, usage, &camera, sizeof(camera), a) &&
                    buffer_create_with_data(*gpu, usage, points.data(), count * sizeof(glm::vec4), b) &&
                    buffer_create_with_data(*gpu, usage, came.data(), count * sizeof(glm::vec4), b2) &&
                    buffer_create_with_data(*gpu, usage, normals.data(), count * sizeof(glm::vec4), b3) &&
                    buffer_create_with_data(*gpu, usage, seen_came.data(), count * sizeof(glm::vec4), b4) &&
                    buffer_create(*gpu, count * sizeof(glm::vec4), usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, c) &&
                    vkCreatePipelineLayout(gpu->device, &info, nullptr, &layout) == VK_SUCCESS &&
                    compute_pipeline_create(*gpu, "test_motion_probe.spv", "motion_of_points", layout, pipeline) &&
                    gpu_run_commands(*gpu,
                                     [&](VkCommandBuffer cmd) {
                                         const PointsPush push = {a.address, b.address,
                                                                  b2.address, b3.address, b4.address,
                                                                  c.address, count};
                                         vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                                         vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                                         vkCmdDispatch(cmd, (count + 63) / 64, 1, 1);
                                     }) &&
                    buffer_read(*gpu, c, results.data(), count * sizeof(glm::vec4));
    vkDestroyPipeline(gpu->device, pipeline, nullptr);
    vkDestroyPipelineLayout(gpu->device, layout, nullptr);
    for (GpuBuffer* buffer : {&a, &b, &b2, &b3, &b4, &c}) buffer_destroy(*gpu, *buffer);
    return ok;
}

// ---- Jitter ---------------------------------------------------------------------
void jitter_covers_the_pixel()
{
    const float base2[] = {1 / 2.f, 1 / 4.f, 3 / 4.f, 1 / 8.f, 5 / 8.f, 3 / 8.f, 7 / 8.f, 1 / 16.f};
    const float base3[] = {1 / 3.f, 2 / 3.f, 1 / 9.f, 4 / 9.f, 7 / 9.f, 2 / 9.f, 5 / 9.f, 8 / 9.f};
    for (uint32_t i = 0; i < 8; ++i) {
        expect(std::abs(halton(i + 1, 2) - base2[i]) < 1e-6f && std::abs(halton(i + 1, 3) - base3[i]) < 1e-6f,
               "the Halton sequence, by hand");
    }
    expect(jitter_count(1.0f) == 8 && jitter_count(0.5f) == 32 && jitter_count(2 / 3.f) == 18, "8 shifts per output pixel");
    expect(jitter_count(0.0f) <= 128 && jitter_count(5.0f) == 8, "however silly the scale");

    for (float scale : {1.0f, 2 / 3.f, 0.5f}) {
        const uint32_t count = jitter_count(scale);
        // Seen from the output: the render pixel holds 1 / scale^2 output
        // pixels, each of which must get samples.
        const int cells = static_cast<int>(std::lround(std::ceil(1 / scale)));
        std::vector<int> hits(static_cast<size_t>(cells * cells));
        glm::dvec2 mean(0);
        for (uint32_t i = 0; i < count; ++i) {
            const glm::vec2 j = jitter_at(i, scale);
            expect(std::abs(j.x) < 0.5f && std::abs(j.y) < 0.5f, "a jitter stays inside the pixel");
            for (uint32_t k = 0; k < i; ++k) expect(jitter_at(k, scale) != j, "no shift comes twice");
            mean += glm::dvec2(j) / double(count);
            ++hits[static_cast<size_t>(int((j.y + 0.5f) * float(cells)) * cells + int((j.x + 0.5f) * float(cells)))];
        }
        std::printf("scale %.2f: %u shifts, mean (%.3f, %.3f), %d to %d in each of %zu cells\n", scale, count, mean.x, mean.y,
                    *std::min_element(hits.begin(), hits.end()), *std::max_element(hits.begin(), hits.end()), hits.size());
        expect(jitter_at(count, scale) == jitter_at(0, scale), "then the sequence starts again");
        expect(glm::length(mean) < 0.12, "the shifts are balanced");
        expect(*std::min_element(hits.begin(), hits.end()) >= 3, "every part of the pixel gets samples");
    }
    expect(upscaling_mip_bias(1920, 1920) == 0 && upscaling_mip_bias(960, 1920) == -1, "half the size needs one level more detail");
}

// The jittered picture shows everything moved by the jitter, and the rays
// used to find positions know about it.
void jitter_moves_picture_and_rays()
{
    const CameraPose pose = {.position = {3, 2, -4}, .yaw = 37, .pitch = -21};
    const Camera c = camera_of(pose, kSize);
    const CameraState state = state_of(pose, kSize);
    double worst_shift = 0, worst_ray = 0, worst_ahead = 0;
    for (glm::vec2 jitter : {glm::vec2(0, 0), glm::vec2(0.4f, 0), glm::vec2(0, 0.4f), glm::vec2(-0.31f, 0.17f)}) {
        const glm::mat4 proj = jittered_projection(state.proj, jitter, kSize);
        const ViewRays view = view_rays(state.view, proj, state.position, kSize);
        for (glm::dvec2 at : {glm::dvec2(960, 540), glm::dvec2(12, 1000), glm::dvec2(1800.25, 33.75)}) {
            for (double distance : {0.5, 40.0}) {
                const glm::dvec3 ray = ray_through(c, at, kSize) * distance;
                const glm::vec4 clip = proj * glm::mat4(glm::mat3(state.view)) * glm::vec4(glm::vec3(ray), 1);
                const glm::dvec2 seen = (glm::dvec2(clip) / double(clip.w) * 0.5 + 0.5) * glm::dvec2(kSize.width, kSize.height);
                worst_shift = std::max(worst_shift, glm::length(seen - at - glm::dvec2(jitter)));
                expect(std::abs(clip.z / clip.w * float(distance) - 0.1f) < 1e-6f, "depth does not change");
                // view_ray in gbuffer.slang, for the place it is seen at.
                const glm::vec2 ndc = glm::vec2(seen / glm::dvec2(kSize.width, kSize.height) * 2.0 - 1.0);
                const glm::vec3 back = glm::vec3(view.forward + ndc.x * view.right + ndc.y * view.down) * float(distance);
                worst_ray = std::max(worst_ray, glm::length(glm::dvec3(back) - ray) / distance);
            }
        }
        worst_ahead = std::max(worst_ahead, glm::length(glm::dvec3(view.ahead) - c.forward));
        if (jitter == glm::vec2(0)) expect(view.forward == view.ahead, "without jitter nothing changes, to the last bit");
    }
    std::printf("jitter: picture off by at most %.6f pixels, rays by %.2e of the distance\n", worst_shift, worst_ray);
    expect(worst_shift < 1e-3, "the picture moves by the jitter, right and down");
    expect(worst_ray < 1e-6, "the rays follow it");
    expect(worst_ahead < 1e-6, "the viewing direction does not");
}

// ---- Motion -----------------------------------------------------------------------
struct Step {
    const char* name;
    glm::vec3 moved;
    float yaw, pitch;
};
const Step kSteps[] = {
    {"moves 2 cm", {0.012f, 0.004f, -0.0155f}, 0, 0},
    {"turns 0.7 deg", {0, 0, 0}, 0.6f, -0.35f},
    {"moves 0.3 m and turns", {-0.2f, 0.05f, 0.22f}, -1.5f, 0.8f},
};

void motion_matches_double_precision(Gpu* gpu)
{
    std::printf("  from origin  camera                  worst error, pixels  largest motion  (from world coordinates)\n");
    for (const float from_origin : {0.0f, 1000.0f, 10000.0f}) {
        for (const Step& step : kSteps) {
            const CameraPose now = {.position = glm::vec3(0.77f, 0.02f, -0.64f) * from_origin + glm::vec3(0.3f, 1.7f, 0.2f),
                                    .yaw = 40, .pitch = -12};
            CameraPose before = now;
            before.position -= step.moved;   // rounded to what a float can hold there, as in the program
            before.yaw -= step.yaw;
            before.pitch -= step.pitch;
            const Camera c = camera_of(now, kSize), d = camera_of(before, kSize);
            const CameraState now_state = state_of(now, kSize), before_state = state_of(before, kSize);
            const MotionCamera camera = motion_camera(now_state, before_state, kSize);

            std::vector<glm::vec4> points, came, results;
            std::vector<glm::dvec2> want;
            std::vector<double> naive;
            for (double x = 60; x < kSize.width; x += 150) {
                for (double y = 40; y < kSize.height; y += 125) {
                    for (double distance : {0.7, 5.0, 60.0, 2000.0, 0.0}) {
                        const glm::dvec3 ray = ray_through(c, {x, y}, kSize);
                        if (distance == 0) {   // the sky
                            points.push_back(glm::vec4(glm::vec3(ray), 0));
                            came.push_back(glm::vec4(0));
                            const glm::dvec3 r = glm::vec3(ray);
                            want.push_back(pixel_of(d, r, kSize) - pixel_of(c, r, kSize));
                            continue;
                        }
                        // The point as the vertex shader has it, in floats.
                        const glm::vec3 world = glm::vec3(c.position + ray * distance);
                        points.push_back(glm::vec4(world - now.position, 1));
                        // Every other one has moved by itself, up to a tenth
                        // of its distance.
                        const double way = came.size() % 2 == 0 ? 0 : 0.06 * distance;
                        came.push_back(glm::vec4(glm::vec3(glm::dvec3(std::sin(x), std::cos(x + y), std::sin(y)) * way), 0));
                        want.push_back(pixel_of(d, glm::dvec3(world) - glm::dvec3(glm::vec3(came.back())) - d.position, kSize) -
                                       pixel_of(c, glm::dvec3(world) - c.position, kSize));
                        // For comparison: the usual way, with matrices that
                        // take world coordinates.
                        const auto pixel = [&](const CameraState& s) {
                            const glm::vec4 clip = (s.proj * s.view) * glm::vec4(world, 1);
                            return (glm::vec2(clip) / clip.w * 0.5f + 0.5f) * glm::vec2(kSize.width, kSize.height);
                        };
                        if (way == 0) naive.push_back(glm::length(glm::dvec2(pixel(before_state) - pixel(now_state)) - want.back()));
                    }
                }
            }
            if (!run(gpu, camera, points, results, came)) return expect(false, "the motion probe runs");
            double worst = 0, largest = 0;
            for (size_t i = 0; i < points.size(); ++i) {
                const double error = glm::length(glm::dvec2(results[i]) - want[i]);
                worst = std::max(worst, std::isfinite(error) ? error : 1e30);
                largest = std::max(largest, glm::length(want[i]));
            }
            std::printf("  %8.0f m  %-22s %12.5f %20.2f       %10.4f\n", from_origin, step.name, worst, largest,
                        *std::max_element(naive.begin(), naive.end()));
            expect(worst < 0.005, "motion is right to 0.005 pixels, however far from the origin");
        }
    }
}

// Somebody who flies may hang upside down, and the middle of the world may jump to where he is (Scene::drive): neither is a movement.
void any_way_up_and_shifted(Gpu* gpu)
{
    const glm::vec3 shift = {-2048, 1024, 512};
    double worst_ray = 0, worst_motion = 0;
    for (int i = 0; i < 10; ++i) {
        const float a = static_cast<float>(i);
        const glm::mat3 turned = glm::mat3(glm::rotate(glm::mat4(1), 0.7f * a + 0.2f, glm::normalize(glm::vec3(std::sin(a), std::cos(2 * a), std::sin(3 * a + 1)))));      // columns: right, up, back
        const auto state = [&](glm::mat3 axes, glm::vec3 place) {
            CameraState s = {glm::mat4(glm::transpose(axes)), camera_projection(60, 16 / 9.0f), place};
            s.view[3] = glm::vec4(-(glm::transpose(axes) * place), 1);
            return s;
        };
        const glm::vec3 old_place = -shift + glm::vec3(0.25f * a, 3, -7);
        const CameraState before = state(turned, old_place);
        // In the frame of the shift he has gone on by a step and turned a little; everything has another place.
        const glm::vec3 step = turned * glm::vec3(0.125f, 0, -2.5f);
        const glm::mat3 now_turned = turned * glm::mat3(glm::rotate(glm::mat4(1), 0.01f, glm::vec3(0, 0.6f, 0.8f)));
        const CameraState shifted = state(now_turned, old_place + step + shift), unshifted = state(now_turned, old_place + step);

        const ViewRays rays = view_rays(shifted.view, shifted.proj, shifted.position, kSize);
        const float tan_y = std::tan(glm::radians(30.0f));
        worst_ray = std::max({worst_ray, double(glm::length(glm::vec3(rays.right) - now_turned[0] * tan_y * (16 / 9.0f))), double(glm::length(glm::vec3(rays.down) + now_turned[1] * tan_y)),
                              double(glm::length(glm::vec3(rays.ahead) + now_turned[2]))});

        std::vector<glm::vec4> points, with, without;
        for (const float distance : {8.0f, 60.0f, 3000.0f}) points.push_back(glm::vec4(now_turned * glm::vec3(0.3f, -0.2f, -1) * distance, 1));
        if (!run(gpu, motion_camera(shifted, camera_shifted(before, shift), kSize), points, with) || !run(gpu, motion_camera(unshifted, before, kSize), points, without)) return expect(false, "the motion probe runs");
        for (size_t k = 0; k < points.size(); ++k) worst_motion = std::max(worst_motion, double(glm::length(glm::vec2(with[k]) - glm::vec2(without[k]))));
    }
    std::printf("any way up: rays off by at most %.2e; a shift of 2.3 km changes motion by at most %.5f pixels\n", worst_ray, worst_motion);
    expect(worst_ray < 1e-6, "rays go where the view looks, also upside down");
    expect(worst_motion < 0.05, "a shift is no movement");
}

void signs_are_right(Gpu* gpu)
{
    const CameraPose now = {.position = {0, 0, 0}};
    // Ahead, up to the right, and the sky straight ahead.
    const std::vector<glm::vec4> points = {{0, 0, -10, 1}, {3, 2, -10, 1}, {0, 0, -1, 0}};
    const auto motion = [&](CameraPose before) {
        std::vector<glm::vec4> results;
        expect(run(gpu, motion_camera(state_of(now, kSize), state_of(before, kSize), kSize), points, results), "the motion probe runs");
        return results;
    };
    // The camera moved right: things slide left, so they were further right.
    std::vector<glm::vec4> m = motion({.position = {-0.1f, 0, 0}});
    expect(m[0].x > 1 && std::abs(m[0].y) < 1e-3f, "camera to the right: motion to the right");
    expect(m[2].x == 0 && m[2].y == 0, "the sky does not care where the camera is");
    m = motion({.position = {0, -0.1f, 0}});
    expect(m[0].y < -1 && std::abs(m[0].x) < 1e-3f, "camera up: things were higher in the picture, y is smaller");
    m = motion({.position = {0, 0, 0.1f}});
    expect(m[1].x < -1 && m[1].y > 1, "camera forward: things were nearer to the middle");
    m = motion({.position = {0, 0, 0}, .yaw = -1});
    expect(m[0].x < -1 && m[2].x < -1, "camera turned left: things were further left, the sky as well");
    m = motion({.position = {0, 0, 0}, .pitch = -1});
    expect(m[0].y < -1 && m[2].y < -1, "camera turned up: things were higher");
    // A camera that stands still.
    for (glm::vec4 v : motion(now)) expect(std::abs(v.x) < 2e-4f && std::abs(v.y) < 2e-4f, "no movement, no motion");
    // Points that were behind the camera or beside it.
    m = motion({.position = {0, 0, -20}});
    expect(m[0].x > 10000 && std::isfinite(m[0].x), "what was behind the camera was nowhere in the picture");
}

void previous_depth_is_right()
{
    double worst = 0;
    for (const Step& step : kSteps) {
        const CameraPose now = {.position = {770.3f, 1.7f, -640.2f}, .yaw = 40, .pitch = -12};
        CameraPose before = now;
        before.position -= step.moved;
        before.yaw -= step.yaw;
        before.pitch -= step.pitch;
        const CameraState now_state = state_of(now, kSize), before_state = state_of(before, kSize);
        const glm::vec2 jitter = {0.3f, -0.45f};
        const ViewRays view = view_rays(now_state.view, jittered_projection(now_state.proj, jitter, kSize), now.position, kSize);
        const MotionCamera camera = motion_camera(now_state, before_state, kSize);
        const glm::vec4 terms = previous_depth_terms(camera, view);
        const glm::vec3 ahead = previous_depth_of_moved(camera, view);
        const Camera c = camera_of(now, kSize), d = camera_of(before, kSize);
        for (glm::dvec2 at : {glm::dvec2(5, 5), glm::dvec2(1500, 300), glm::dvec2(960, 1070)}) {
            for (double distance : {0.8, 10.0, 500.0}) {
                const glm::dvec3 point = ray_through(c, at - glm::dvec2(jitter), kSize) * distance;
                const float depth = 0.1f / float(distance);
                const glm::vec2 ndc = glm::vec2(at / glm::dvec2(kSize.width, kSize.height) * 2.0 - 1.0);
                const float divisor = terms.x + terms.y * ndc.x + terms.z * ndc.y + terms.w * depth;
                for (const float way : {0.0f, 0.2f * float(distance)}) {       // it has moved by itself
                    const glm::vec3 came = glm::vec3(0.4f, -0.3f, 0.8f) * way;
                    const double want = 0.1 / glm::dot(d.forward, point - glm::dvec3(came) + c.position - d.position);
                    const double got = depth / (divisor - glm::dot(ahead, came) * depth);
                    worst = std::max(worst, std::abs(got / want - 1));
                }
            }
        }
    }
    std::printf("depth in the previous picture: worst error %.2e of it\n", worst);
    expect(worst < 1e-5, "the depth a point had before");
}

// ---- Drawn on the GPU ---------------------------------------------------------------
struct DrawScene {   // Must match Scene in test_motion_draw.slang.
    glm::mat4 view_proj;
    ViewRays view;
    MotionCamera motion;
    glm::vec4 corners[3];
};

struct Drawer {
    Gpu& gpu;
    VkExtent2D extent;
    GBuffer gbuffer;
    GpuImage hdr;
    GpuBuffer scene, results;
    SkyMotion sky;
    VkDescriptorSetLayout set = VK_NULL_HANDLE;
    VkPipelineLayout draw_layout = VK_NULL_HANDLE, read_layout = VK_NULL_HANDLE;
    VkPipeline draw = VK_NULL_HANDLE, read = VK_NULL_HANDLE;

    uint32_t pixels() const { return extent.width * extent.height; }
    bool create();
    bool run(const DrawScene& data, std::vector<glm::vec4>& out);
    void destroy();
};

bool Drawer::create()
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    VkDescriptorSetLayoutBinding bindings[2];
    for (uint32_t i = 0; i < 2; ++i) {
        bindings[i] = {.binding = i, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1,
                       .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    }
    const VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT, .bindingCount = 2, .pBindings = bindings};
    VkPushConstantRange range = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 2 * sizeof(VkDeviceAddress)};
    VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    if (!gbuffer_create(gpu, extent, gbuffer) ||
        !image_create(gpu, {.extent = extent, .format = kHdrFormat, .usage = kGBufferHdrUsage}, hdr) ||
        !buffer_create(gpu, sizeof(DrawScene), usage, true, scene) ||
        !buffer_create(gpu, pixels() * sizeof(glm::vec4), usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, results) ||
        !sky_motion_create(gpu, sky) ||
        vkCreateDescriptorSetLayout(gpu.device, &set_info, nullptr, &set) != VK_SUCCESS ||
        vkCreatePipelineLayout(gpu.device, &info, nullptr, &draw_layout) != VK_SUCCESS) {
        return false;
    }
    range.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    info.setLayoutCount = 1;
    info.pSetLayouts = &set;
    return vkCreatePipelineLayout(gpu.device, &info, nullptr, &read_layout) == VK_SUCCESS &&
           graphics_pipeline_create(gpu,
                                    {.shader_file = "test_motion_draw.spv",
                                     .color_formats = gbuffer_color_formats(false),
                                     .depth_format = kGBufferDepthFormat,
                                     .cull = VK_CULL_MODE_NONE,
                                     .layout = draw_layout},
                                    draw) &&
           compute_pipeline_create(gpu, "test_motion_draw.spv", "cs_read", read_layout, read);
}

bool Drawer::run(const DrawScene& data, std::vector<glm::vec4>& out)
{
    const VkDeviceAddress address = scene.address, push[] = {address, results.address};
    out.resize(pixels());
    return buffer_write(gpu, scene, &data, sizeof(data)) && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        gbuffer_begin(cmd, gbuffer, hdr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, draw);
        vkCmdPushConstants(cmd, draw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), push);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        sky_motion_draw(sky, cmd, address + offsetof(DrawScene, view), address + offsetof(DrawScene, motion));
        gbuffer_end(cmd, gbuffer, hdr);
        const VkDescriptorImageInfo images[] = {
            {.imageView = gbuffer.motion.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {.imageView = gbuffer.depth.view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        };
        VkWriteDescriptorSet writes[2];
        for (uint32_t i = 0; i < 2; ++i) {
            writes[i] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = i, .descriptorCount = 1,
                         .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &images[i]};
        }
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, read);
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, read_layout, 0, 2, writes);
        vkCmdPushConstants(cmd, read_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), push);
        vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);
    }) && buffer_read(gpu, results, out.data(), pixels() * sizeof(glm::vec4));
}

void Drawer::destroy()
{
    for (VkPipeline pipeline : {draw, read}) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    for (VkPipelineLayout layout : {draw_layout, read_layout}) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    vkDestroyDescriptorSetLayout(gpu.device, set, nullptr);
    sky_motion_destroy(gpu, sky);
    for (GpuBuffer* buffer : {&scene, &results}) buffer_destroy(gpu, *buffer);
    image_destroy(gpu, hdr);
    gbuffer_destroy(gpu, gbuffer);
}

// A tilted triangle in front of the sky, drawn with jitter: every pixel's
// motion is that of the point its jittered ray meets.
void drawn_motion_is_right(Gpu& gpu)
{
    Drawer drawer = {.gpu = gpu, .extent = {321, 181}};
    if (!drawer.create()) {
        expect(false, "the drawing test can be set up");
        drawer.destroy();
        return;
    }
    for (const float from_origin : {0.0f, 1000.0f}) {
        for (const Step& step : kSteps) {
            const VkExtent2D size = drawer.extent;
            const CameraPose now = {.position = glm::vec3(0.77f, 0.02f, -0.64f) * from_origin, .yaw = 40, .pitch = -12};
            CameraPose before = now;
            before.position -= step.moved;
            before.yaw -= step.yaw;
            before.pitch -= step.pitch;
            const Camera c = camera_of(now, size), d = camera_of(before, size);
            const CameraState now_state = state_of(now, size), before_state = state_of(before, size);
            const glm::vec2 jitter = {0.375f, -0.3f};
            const glm::mat4 proj = jittered_projection(now_state.proj, jitter, size);
            DrawScene scene = {.view_proj = proj * now_state.view, .view = view_rays(now_state.view, proj, now.position, size),
                               .motion = motion_camera(now_state, before_state, size)};
            const glm::dvec2 corners[] = {{40, 30}, {290, 60}, {130, 170}};
            const double distances[] = {2, 9, 3.5};
            glm::dvec3 k[3];
            for (int i = 0; i < 3; ++i) {
                scene.corners[i] = glm::vec4(glm::vec3(c.position + ray_through(c, corners[i], size) * distances[i]), 1);
                k[i] = glm::dvec3(scene.corners[i]) - c.position;
            }
            const glm::dvec3 n = glm::cross(k[1] - k[0], k[2] - k[0]);
            std::vector<glm::vec4> out;
            if (!drawer.run(scene, out)) {
                expect(false, "the drawing test runs");
                break;
            }
            double worst[2] = {};
            uint32_t count[2] = {};
            for (uint32_t y = 0; y < size.height; ++y) {
                for (uint32_t x = 0; x < size.width; ++x) {
                    const glm::vec4 r = out[y * size.width + x];
                    const bool sky = r.z == 0;
                    const glm::dvec3 ray = ray_through(c, glm::dvec2(x + 0.5, y + 0.5) - glm::dvec2(jitter), size);
                    const glm::dvec3 point = sky ? ray : ray * (glm::dot(n, k[0]) / glm::dot(n, ray));
                    const glm::dvec2 want = pixel_of(d, sky ? point : point + c.position - d.position, size) - pixel_of(c, point, size);
                    const double error = glm::length(glm::dvec2(r) - want) / std::max(glm::length(want), 1.0);
                    worst[sky] = std::max(worst[sky], std::isfinite(error) ? error : 1e30);
                    ++count[sky];
                }
            }
            std::printf("  drawn, %5.0f m, %-22s triangle: %u pixels, off by %.5f; sky: %u, %.5f\n", from_origin, step.name, count[0],
                        worst[0], count[1], worst[1]);
            expect(count[0] > 5000 && count[1] > 5000, "triangle and sky are in view");
            // 16-bit floats: 0.05 % of the value. Corners move to a grid of 1/256 pixel.
            expect(worst[0] < 0.01 && worst[1] < 0.002, "drawn motion is right");
        }
    }
    drawer.destroy();
}

// What is seen in a flat mirror stands behind it, as far as it is in front:
// the point reflected at the plane. Mirror, thing and camera all move.
void motion_in_mirrors_is_right(Gpu* gpu)
{
    const CameraPose now = {.position = {0.3f, 1.7f, 0.2f}, .yaw = 40, .pitch = -12};
    CameraPose before = now;
    before.position -= glm::vec3(0.03f, 0.01f, -0.02f);
    before.yaw -= 0.7f;
    const Camera c = camera_of(now, kSize), d = camera_of(before, kSize);
    const MotionCamera camera = motion_camera(state_of(now, kSize), state_of(before, kSize), kSize);
    std::vector<glm::vec4> points, came, normals, seen_came, results;
    std::vector<glm::dvec2> want;
    for (double x = 60; x < kSize.width; x += 150) {
        for (double y = 40; y < kSize.height; y += 125) {
            for (const double way : {0.4, 6.0, 1e9}) {
                const glm::dvec3 ray = glm::normalize(ray_through(c, {x, y}, kSize));
                const glm::dvec3 n = glm::normalize(glm::dvec3(glm::vec3(-ray + 0.6 * glm::dvec3(std::sin(x), std::cos(y), std::sin(x + y)))));
                const glm::dvec3 mirror = ray * (1.5 + std::sin(y)), out = glm::reflect(ray, n);
                points.push_back(glm::vec4(glm::vec3(mirror), 2));
                normals.push_back(glm::vec4(glm::vec3(n), way > 1e6 ? 65504.0f : float(way)));
                came.push_back(glm::vec4(glm::vec3(0.02 * glm::dvec3(std::cos(x), std::sin(y), std::cos(x * y))), 0));
                seen_came.push_back(glm::vec4(way > 1e6 ? glm::vec3(0) : glm::vec3(0.05 * glm::dvec3(std::sin(x * y), std::cos(x), std::sin(y))), 0));
                if (way > 1e6) {       // the sky stays where it is, unless the camera turns
                    want.push_back(pixel_of(d, ray, kSize) - pixel_of(c, ray, kSize));
                    continue;
                }
                // Relative to the place of the camera now.
                const glm::dvec3 thing = mirror + out * way - glm::dvec3(glm::vec3(seen_came.back())), plane = mirror - glm::dvec3(glm::vec3(came.back()));
                const glm::dvec3 image = thing - 2 * glm::dot(thing - plane, n) * n;
                want.push_back(pixel_of(d, image + c.position - d.position, kSize) - glm::dvec2(x, y));
            }
        }
    }
    if (!run(gpu, camera, points, results, came, normals, seen_came)) return expect(false, "the motion probe runs");
    double worst = 0, largest = 0;
    for (size_t i = 0; i < want.size(); ++i) {
        const double error = glm::length(glm::dvec2(results[i]) - want[i]);
        worst = std::max(worst, std::isfinite(error) ? error : 1e30);
        largest = std::max(largest, glm::length(want[i]));
    }
    std::printf("  seen in mirrors: worst error %.5f pixels, largest motion %.1f\n", worst, largest);
    expect(worst < 0.01 && largest > 20, "motion of what is seen in a mirror");
}

void run_all(Gpu* gpu)
{
    jitter_covers_the_pixel();
    jitter_moves_picture_and_rays();
    motion_matches_double_precision(gpu);
    motion_in_mirrors_is_right(gpu);
    signs_are_right(gpu);
    any_way_up_and_shifted(gpu);
    previous_depth_is_right();
    if (gpu) drawn_motion_is_right(*gpu);
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc > 1 && std::strcmp(argv[1], "--cpu") == 0) {
        run_all(nullptr);
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) {
            return 1;
        }
        run_all(&gpu);
        gpu_destroy(gpu);
        if (validation_error_count() > 0) ++g_failures;
    }
    if (g_failures == 0) std::printf("all motion tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
