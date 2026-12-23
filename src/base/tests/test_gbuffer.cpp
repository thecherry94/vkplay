// Draws known values and known triangles into the G-buffer and reads them
// back through load_surface, the way every later pass does. What should come
// out is worked out here in double precision from the camera pose alone.
//   test_gbuffer [gpu]
#include "base/buffer.h"
#include "base/camera.h"
#include "base/compute.h"
#include "base/gbuffer.h"
#include "base/pipeline.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

// These must match test_gbuffer_probe.slang.
struct Params {
    glm::mat4 view_proj;
    ViewRays view;
};
struct Texel {
    glm::vec4 normal_roughness, geometric_occlusion, base_metal, emission;
};
struct Result {
    Texel texel;
    glm::vec4 position;
};
struct Push {
    VkDeviceAddress params, corners, texels, results;
};

void expect(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

struct Probe {
    Gpu& gpu;
    VkExtent2D extent;
    GBuffer gbuffer;
    GpuImage hdr;
    GpuBuffer params, corners, texels, results;
    VkDescriptorSetLayout empty_set = VK_NULL_HANDLE, set = VK_NULL_HANDLE;
    VkPipelineLayout draw_layout = VK_NULL_HANDLE, read_layout = VK_NULL_HANDLE;
    VkPipeline fill = VK_NULL_HANDLE, triangle = VK_NULL_HANDLE, read = VK_NULL_HANDLE;

    uint32_t pixels() const { return extent.width * extent.height; }
    bool create();
    void destroy();
    bool run(VkPipeline pipeline, const CameraPose& pose, std::vector<Result>& out);
};

bool Probe::create()
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDescriptorSetLayoutCreateInfo empty_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    if (!gbuffer_create(gpu, extent, gbuffer) ||
        !image_create(gpu, {.extent = extent, .format = kHdrFormat, .usage = kGBufferHdrUsage}, hdr) ||
        !buffer_create(gpu, sizeof(Params), usage, true, params) ||
        !buffer_create(gpu, 3 * sizeof(glm::vec4), usage, true, corners) ||
        !buffer_create(gpu, pixels() * sizeof(Texel), usage, true, texels) ||
        !buffer_create(gpu, pixels() * sizeof(Result), usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, results) ||
        !gbuffer_set_layout_create(gpu, set) ||
        vkCreateDescriptorSetLayout(gpu.device, &empty_info, nullptr, &empty_set) != VK_SUCCESS) {
        return false;
    }
    const VkDescriptorSetLayout sets[] = {empty_set, set};
    VkPushConstantRange range = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &info, nullptr, &draw_layout) != VK_SUCCESS) return false;
    range.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    info.setLayoutCount = 2;
    info.pSetLayouts = sets;
    if (vkCreatePipelineLayout(gpu.device, &info, nullptr, &read_layout) != VK_SUCCESS) return false;

    GraphicsPipelineDesc desc = {
        .shader_file = "test_gbuffer_probe.spv",
        .vertex_entry = "vs_fill",
        .fragment_entry = "fs_fill",
        .color_formats = gbuffer_color_formats(false),
        .depth_format = kGBufferDepthFormat,
        .cull = VK_CULL_MODE_NONE,
        .layout = draw_layout,
    };
    if (!graphics_pipeline_create(gpu, desc, fill)) return false;
    desc.vertex_entry = "vs_triangle";
    desc.fragment_entry = "fs_triangle";
    return graphics_pipeline_create(gpu, desc, triangle) &&
           compute_pipeline_create(gpu, "test_gbuffer_probe.spv", "cs_read", read_layout, read);
}

void Probe::destroy()
{
    for (VkPipeline pipeline : {fill, triangle, read}) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    for (VkPipelineLayout layout : {draw_layout, read_layout}) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    for (VkDescriptorSetLayout layout : {empty_set, set}) vkDestroyDescriptorSetLayout(gpu.device, layout, nullptr);
    for (GpuBuffer* buffer : {&params, &corners, &texels, &results}) buffer_destroy(gpu, *buffer);
    image_destroy(gpu, hdr);
    gbuffer_destroy(gpu, gbuffer);
}

bool Probe::run(VkPipeline pipeline, const CameraPose& pose, std::vector<Result>& out)
{
    const glm::mat4 view = camera_view(pose);
    const glm::mat4 proj =
        camera_projection(pose.fov_y, static_cast<float>(extent.width) / static_cast<float>(extent.height));
    const Params p = {proj * view, view_rays(view, proj, pose.position, extent)};
    const Push push = {buffer_address(gpu, params), buffer_address(gpu, corners), buffer_address(gpu, texels),
                       buffer_address(gpu, results)};
    out.resize(pixels());
    return buffer_write(gpu, params, &p, sizeof(p)) && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        gbuffer_begin(cmd, gbuffer, hdr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdPushConstants(cmd, draw_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push), &push);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        gbuffer_end(cmd, gbuffer, hdr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, read);
        gbuffer_push(cmd, read_layout, 1, gbuffer, hdr);
        vkCmdPushConstants(cmd, read_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, (extent.width + 7) / 8, (extent.height + 7) / 8, 1);
    }) && buffer_read(gpu, results, out.data(), pixels() * sizeof(Result));
}

// Exact for small angles too, unlike acos of the dot product.
double degrees_between(glm::dvec3 a, glm::dvec3 b)
{
    return std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)) * 180 / kPi;
}

double srgb(double linear)
{
    return linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1 / 2.4) - 0.055;
}

// Everything written comes back, to the precision of its format.
void round_trip(Gpu& gpu)
{
    Probe probe = {.gpu = gpu, .extent = {512, 512}};
    const uint32_t count = probe.pixels();
    // The directions where octahedral mapping has its folds first (axes,
    // edges, corners), then the whole sphere evenly.
    std::vector<glm::vec3> directions;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            for (int z = -1; z <= 1; ++z) {
                if (x || y || z) directions.push_back(glm::vec3(glm::normalize(glm::dvec3(x, y, z))));
            }
        }
    }
    for (uint32_t i = static_cast<uint32_t>(directions.size()); i < count; ++i) {
        const double z = 1 - 2 * (i + 0.5) / count, r = std::sqrt(1 - z * z), phi = i * 2.399963229728653;
        directions.push_back(glm::vec3(r * std::cos(phi), r * std::sin(phi), z));
    }
    std::vector<Texel> in(count);
    for (uint32_t i = 0; i < count; ++i) {
        const auto ramp = [&](uint32_t steps) { return static_cast<float>(i % steps) / static_cast<float>(steps - 1); };
        in[i] = {{directions[i], ramp(701)},
                 {directions[count - 1 - i], ramp(499)},
                 {ramp(1009), ramp(307), ramp(211), ramp(401)},
                 {ramp(97) * 20, ramp(89), ramp(83) * 1000, 1}};
    }
    std::vector<Result> out;
    if (!probe.create() || !buffer_write(gpu, probe.texels, in.data(), in.size() * sizeof(Texel)) ||
        !probe.run(probe.fill, {}, out)) {
        expect(false, "the round trip runs");
        probe.destroy();
        return;
    }
    double normal = 0, geometric = 0, color = 0, linear = 0, emission = 0;
    uint32_t missing = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const Texel &a = in[i], &b = out[i].texel;
        if (out[i].position.w != 1) ++missing;
        normal = std::max(normal, degrees_between(glm::vec3(a.normal_roughness), glm::vec3(b.normal_roughness)));
        geometric = std::max(geometric, degrees_between(glm::vec3(a.geometric_occlusion), glm::vec3(b.geometric_occlusion)));
        for (int c = 0; c < 3; ++c) {
            color = std::max(color, std::abs(srgb(a.base_metal[c]) - srgb(b.base_metal[c])) * 255);
            emission = std::max(emission, std::abs(double(a.emission[c]) - b.emission[c]) / std::max(double(a.emission[c]), 1e-3));
        }
        for (double d : {a.base_metal.a - b.base_metal.a, a.normal_roughness.w - b.normal_roughness.w,
                         a.geometric_occlusion.w - b.geometric_occlusion.w}) {
            linear = std::max(linear, std::abs(d) * 255);
        }
    }
    std::printf("round trip of %u pixels, worst: normal %.5f deg, geometric normal %.5f deg, colour %.2f / 255,\n"
                "  metalness, roughness, occlusion %.2f / 255, emission %.4f %%\n",
                count, normal, geometric, color, linear, emission * 100);
    // Written so that NaN fails, too.
    expect(missing == 0, "every pixel has a surface");
    expect(normal < 0.004 && geometric < 0.004, "both normals come back to within 0.004 degrees");
    expect(color < 1, "the base colour comes back to within one of its 256 steps");
    expect(linear < 0.6, "metalness, roughness and occlusion to about half a step");
    expect(emission < 0.001, "emission to the precision of 16-bit floats");
    probe.destroy();
}

struct Camera {   // in double precision, straight from the pose
    glm::dvec3 position, right, up, forward;
    double tan_y, aspect;
};

Camera camera_of(const CameraPose& pose, VkExtent2D extent)
{
    const double yaw = pose.yaw * kPi / 180, pitch = pose.pitch * kPi / 180;
    Camera c;
    c.position = pose.position;
    c.right = {std::cos(yaw), 0, -std::sin(yaw)};
    c.forward = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    c.up = glm::cross(c.right, c.forward);
    c.tan_y = std::tan(pose.fov_y * kPi / 360);
    c.aspect = double(extent.width) / extent.height;
    return c;
}

// A triangle standing across the view at a known distance, leaning by `tilt`
// away from facing the camera: position and normal of every pixel in it.
void triangles(Gpu& gpu)
{
    // An odd size, not a multiple of the 8x8 groups: the middle pixel looks
    // straight ahead, and the last groups are cut off.
    Probe probe = {.gpu = gpu, .extent = {257, 193}};
    if (!probe.create()) {
        expect(false, "the triangle probe can be created");
        probe.destroy();
        return;
    }
    std::printf("  from origin  distance  tilt  winding   pixels   position error   normal error\n");
    for (const float from_origin : {3.0f, 1000.0f}) {
        for (const double distance : {1.0, 30.0, 1000.0}) {
            for (const double tilt : {35.0, 80.0}) {
                double worst_position[2] = {}, worst_normal[2] = {};
                uint32_t hits[2] = {};
                for (const int winding : {0, 1}) {
                    const CameraPose pose = {.position = glm::vec3(0.6f, 0.2f, -0.7f) * from_origin,
                                             .yaw = 40.0f + 180.0f * static_cast<float>(winding), .pitch = -25.0f};
                    const Camera c = camera_of(pose, probe.extent);
                    const glm::dvec3 centre = c.position + c.forward * distance;
                    // Leaning about an axis that is neither level nor upright.
                    const glm::dvec3 axis = glm::normalize(c.right * 0.8 + c.up * 0.6);
                    const glm::dvec3 across = glm::cross(axis, c.forward);
                    const double t = tilt * kPi / 180;
                    const glm::dvec3 along = across * std::cos(t) + c.forward * std::sin(t);
                    const double size = distance * 0.4;
                    glm::vec4 corners[3] = {glm::vec4(centre + axis * size, 1),
                                            glm::vec4(centre - axis * (size * 0.7) + along * size, 1),
                                            glm::vec4(centre - axis * (size * 0.6) - along * (size * 0.9), 1)};
                    // Turned around, as a mirrored object's triangles are.
                    if (winding) std::swap(corners[1], corners[2]);
                    std::vector<Result> out;
                    if (!buffer_write(gpu, probe.corners, corners, sizeof(corners)) || !probe.run(probe.triangle, pose, out)) {
                        expect(false, "the triangle probe runs");
                        continue;
                    }
                    // Relative to the camera, as rounded to float for the GPU.
                    glm::dvec3 k[3];
                    for (int i = 0; i < 3; ++i) k[i] = glm::dvec3(corners[i]) - c.position;
                    glm::dvec3 n = glm::normalize(glm::cross(k[1] - k[0], k[2] - k[0]));
                    if (glm::dot(n, k[0]) > 0) n = -n;

                    uint32_t wrong_coverage = 0;
                    for (uint32_t y = 0; y < probe.extent.height; ++y) {
                        for (uint32_t x = 0; x < probe.extent.width; ++x) {
                            const Result& r = out[y * probe.extent.width + x];
                            const double sx = (x + 0.5) / probe.extent.width * 2 - 1;
                            const double sy = 1 - (y + 0.5) / probe.extent.height * 2;
                            const glm::dvec3 ray = c.forward + c.right * (sx * c.tan_y * c.aspect) + c.up * (sy * c.tan_y);
                            const glm::dvec3 hit = ray * (glm::dot(n, k[0]) / glm::dot(n, ray));
                            // Inside: on the same side of all three edges.
                            double inside = 1e30;
                            for (int i = 0; i < 3; ++i) {
                                const glm::dvec3 edge = k[(i + 1) % 3] - k[i], opposite = k[(i + 2) % 3] - k[i];
                                const glm::dvec3 inward = glm::normalize(glm::cross(glm::cross(edge, opposite), edge));
                                inside = std::min(inside, glm::dot(hit - k[i], inward) / distance);
                            }
                            const bool exists = r.position.w == 1;
                            if (std::abs(inside) > 0.03 && exists != (inside > 0)) ++wrong_coverage;
                            if (!exists) continue;
                            ++hits[winding];
                            const double error = glm::length(glm::dvec3(r.position) - c.position - hit);
                            const double angle = degrees_between(glm::vec3(r.texel.geometric_occlusion), n);
                            worst_position[winding] = std::max(worst_position[winding], std::isfinite(error) ? error : 1e30);
                            worst_normal[winding] = std::max(worst_normal[winding], std::isfinite(angle) ? angle : 180);
                        }
                    }
                    expect(wrong_coverage == 0, "the triangle covers the pixels it should, and only those");
                    expect(hits[winding] > 500, "the triangle is in view");
                }
                for (int w = 0; w < 2; ++w) {
                    std::printf("  %8.0f m  %6.0f m  %4.0f  %-8s %6u  %12.7f m   %9.5f deg\n", from_origin, distance, tilt,
                                w ? "mirrored" : "front", hits[w], worst_position[w], worst_normal[w]);
                    // Limits set at about twice the errors measured. One
                    // part grows with the distance (GPUs move corners to a
                    // grid of typically 1/256 pixel before drawing, here
                    // about 1e-5 of the distance), one with how coarse
                    // 32-bit floats are that far from the origin.
                    expect(worst_position[w] < distance * 2e-5 + from_origin * 4e-7, "the position is right");
                    expect(worst_normal[w] < 0.006, "the triangle's normal is right and points to the viewer");
                }
            }
        }
    }
    probe.destroy();
}

}   // namespace

int main(int argc, char** argv)
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) {
        return 1;
    }
    round_trip(gpu);
    triangles(gpu);
    gpu_destroy(gpu);
    if (validation_error_count() > 0) ++g_failures;
    if (g_failures == 0) std::printf("all G-buffer tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
