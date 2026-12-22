// DLSS Ray Reconstruction on the real GPU: the moving picture of test_dlss,
// this time lit with one random sample per pixel, goes in at 640x360 with
// its guide images and must come out at 1280x720 much closer to the truth
// than plain enlarging, and further from it when it is told the wrong motion
// or jitter. Then a mirror, to measure how reflections want to be described.
//
//     test_dlss_rr [part of the GPU's name]
//
// Exit codes: 0 passed, 1 failed, 77 no Ray Reconstruction here (the reason
// is printed). Stops at the first error; no wait is longer than 10 seconds.
#include "base/camera.h"
#include "base/dlss_rr.h"
#include "base/log.h"
#include "base/tests/upscaler_rig.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kSkipped = 77;
constexpr VkExtent2D kRender = {640, 360}, kOutput = {1280, 720};
constexpr int kFrames = 32;      // as many as there are jitters at half size
constexpr float kWall = 5.0f;    // metres to the surface all pixels show
constexpr VkFormat kGuideFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

struct Rig {
    InputImage color, depth, motion, diffuse, specular, normal_roughness, distance;
    OutputImage output;

    std::vector<InputImage*> inputs()
    {
        return {&color, &depth, &motion, &diffuse, &specular, &normal_roughness, &distance};
    }
    bool create(Gpu& gpu, VkExtent2D render, VkExtent2D out)
    {
        return color.create<uint64_t>(gpu, render, kHdrFormat) &&
               motion.create<uint32_t>(gpu, render, VK_FORMAT_R16G16_SFLOAT) &&
               depth.create<float>(gpu, render, VK_FORMAT_D32_SFLOAT) &&
               diffuse.create<uint64_t>(gpu, render, kGuideFormat) &&
               specular.create<uint64_t>(gpu, render, kGuideFormat) &&
               normal_roughness.create<uint64_t>(gpu, render, kGuideFormat) &&
               distance.create<float>(gpu, render, VK_FORMAT_R32_SFLOAT) && output.create(gpu, out);
    }
    void destroy(Gpu& gpu)
    {
        for (InputImage* image : inputs()) image->destroy(gpu);
        output.destroy(gpu);
    }
};

// The camera slides along a wall that is painted with the pattern or, as a
// mirror, shows a second wall `mirrored` metres away. All velocities are how
// far the picture moves, in output pixels per frame, x right, y down.
struct Case {
    const char* name;
    glm::vec2 velocity = {5.0f, -3.0f};   // of the wall
    glm::vec2 motion_sign = {1, 1}, jitter_sign = {1, 1};
    float mirrored = 0.0f;                // 0: painted
    bool tell_distance = false;           // of what is mirrored
    bool y_over = false;                  // the projection's y turned over
};

glm::vec2 content_velocity(const Case& c)
{
    return pattern::mirrored_velocity(c.velocity, kWall, c.mirrored);
}

bool run(Gpu& gpu, RayReconstruction& rr, Rig& rig, int frames, const Case& c, pattern::Image& out)
{
    const VkExtent2D render = rig.color.image.extent;
    const int width = static_cast<int>(render.width), height = static_cast<int>(render.height);
    const size_t pixels = size_t{render.width} * render.height;
    const bool mirror = c.mirrored > 0.0f;

    CameraPose pose;   // looks along -z, at a wall whose normal is +z
    const glm::mat4 proj = camera_projection(pose.fov_y, static_cast<float>(width) / static_cast<float>(height));
    const float focal = -proj[1][1] * 0.5f * static_cast<float>(height);   // render pixels per (metre / metre)
    const glm::vec3 step = pattern::camera_step(c.velocity, kWall, proj, height);

    const uint32_t motion = glm::packHalf2x16(pattern::motion(c.velocity) * c.motion_sign);
    const glm::vec4 albedo = mirror ? glm::vec4(1.0f) : glm::vec4(0.0f);
    if (!rig.motion.write(gpu, std::vector<uint32_t>(pixels, motion)) ||
        !rig.depth.write(gpu, std::vector<float>(pixels, proj[3][2] / kWall)) ||
        !rig.specular.write(gpu, std::vector<uint64_t>(pixels, glm::packHalf4x16(albedo))) ||
        !rig.normal_roughness.write(gpu, std::vector<uint64_t>(pixels, glm::packHalf4x16({0, 0, 1, mirror ? 0.0f : 1.0f})))) {
        return false;
    }
    for (int frame = 0; frame < frames; ++frame) {
        const glm::vec2 jitter = pattern::jitter(frame);
        const pattern::Image image = pattern::render(width, height, frame, content_velocity(c), jitter);
        pattern::Image diffuse = image;
        std::vector<float> distance(pixels, kNoReflection);
        for (size_t i = 0; mirror && i < pixels; ++i) {
            diffuse.pixels[i] = glm::vec3(1e-4f);
            const glm::vec2 pixel = glm::vec2(i % render.width, i / render.width) + 0.5f - jitter;
            const glm::vec2 slope = (pixel - 0.5f * glm::vec2(width, height)) / focal;
            distance[i] = c.mirrored * std::sqrt(1.0f + glm::dot(slope, slope));
        }
        if (!rig.color.write(gpu, as_halves(pattern::noisy(image, frame))) || !rig.diffuse.write(gpu, as_halves(diffuse)) ||
            !rig.distance.write(gpu, distance)) {
            return false;
        }
        pose.position = step * static_cast<float>(frame);
        glm::mat4 told = proj;
        if (c.y_over) told[1][1] = -told[1][1];

        bool evaluated = false;
        const bool submitted = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            for (const InputImage* input : rig.inputs()) input->upload(cmd);
            rig.output.begin(cmd);
            evaluated = rr.evaluate({
                .frame = {.cmd = cmd,
                          .color = &rig.color.image,
                          .depth = &rig.depth.image,
                          .motion = &rig.motion.image,
                          .output = &rig.output.image,
                          .jitter = jitter * c.jitter_sign,
                          .reset = frame == 0,
                          .dt = 1.0f / 60.0f},
                .diffuse_albedo = &rig.diffuse.image,
                .specular_albedo = &rig.specular.image,
                .normal_roughness = &rig.normal_roughness.image,
                .specular_distance = c.tell_distance ? &rig.distance.image : nullptr,
                .view = camera_view(pose),
                .proj = told,
            });
            if (frame + 1 == frames) rig.output.copy(cmd);
        });
        if (!evaluated || !submitted || validation_error_count() > 0) {
            std::printf("FAIL frame %d (see the messages above)\n", frame);
            return false;
        }
    }
    return rig.output.read(gpu, out);
}

bool pictures(Gpu& gpu, RayReconstruction& rr)
{
    for (uint32_t q = 0; q < kUpscalerQualityCount; ++q) {
        const UpscalerQuality quality = static_cast<UpscalerQuality>(q);
        const VkExtent2D size = rr.render_size(kOutput, quality);
        std::printf("  %-18s %4ux%u\n", upscaler_quality_name(quality), size.width, size.height);
    }
    const VkExtent2D offered = rr.render_size(kOutput, UpscalerQuality::Performance);
    if (offered.width != kRender.width || offered.height != kRender.height) {
        std::printf("FAIL performance mode should want half the size\n");
        return false;
    }

    const int width = static_cast<int>(kOutput.width), height = static_cast<int>(kOutput.height), last = kFrames - 1;
    constexpr int kBorder = 64;
    const auto truth = [&](const Case& c) { return pattern::truth(width, height, last, content_velocity(c)); };
    const auto enlarged = [&](const Case& c) {
        const pattern::Image small = pattern::render(static_cast<int>(kRender.width), static_cast<int>(kRender.height), last,
                                                     content_velocity(c), pattern::jitter(last));
        return pattern::bilinear(pattern::noisy(small, last), width, height, pattern::jitter(last));
    };

    Rig rig;
    bool ok = rig.create(gpu, kRender, kOutput) && rr.resize(kRender, kOutput, UpscalerQuality::Performance);
    if (ok) std::printf("  GPU memory according to NGX: %.1f MB\n", static_cast<double>(rr.memory()) / 1e6);
    pattern::Image got(width, height);
    int failures = 0;

    const Case painted[] = {
        {.name = "Ray Reconstruction"},
        {.name = "motion x wrong", .motion_sign = {-1, 1}},
        {.name = "motion y wrong", .motion_sign = {1, -1}},
        {.name = "motion both wrong", .motion_sign = {-1, -1}},
        {.name = "jitter x wrong", .jitter_sign = {-1, 1}},
        {.name = "jitter y wrong", .jitter_sign = {1, -1}},
        {.name = "jitter both wrong", .jitter_sign = {-1, -1}},
    };
    const pattern::Image painted_truth = truth(painted[0]);
    const double plain = pattern::error(enlarged(painted[0]), painted_truth, kBorder);
    std::printf("painted wall, error against the true picture (0 = the same):\n  %-32s %.4f\n", "bilinear", plain);
    double right = 0.0;
    for (const Case& c : painted) {
        ok = ok && run(gpu, rr, rig, kFrames, c, got);
        if (!ok) break;
        const double error = pattern::error(got, painted_truth, kBorder);
        std::printf("  %-32s %.4f\n", c.name, error);
        if (&c == painted) {
            right = error;
            if (!(error < 0.5 * plain)) {
                std::printf("FAIL it should be much closer to the truth than bilinear\n");
                ++failures;
            }
        } else if (!(error > 1.02 * right)) {
            std::printf("FAIL a wrong sign should make it worse: is the right one really right?\n");
            ++failures;
        }
    }

    // The guide leaves open which way y has to point in the projection; this
    // settles it: only with y up is the distance of any use.
    const glm::vec2 fast = {16.0f, -12.0f};
    const Case mirrors[] = {
        {.name = "distance", .velocity = fast, .mirrored = 15.0f, .tell_distance = true},
        {.name = "distance, y turned over", .velocity = fast, .mirrored = 15.0f, .tell_distance = true, .y_over = true},
        {.name = "no distance", .velocity = fast, .mirrored = 15.0f},
    };
    const pattern::Image mirror_truth = truth(mirrors[0]);
    if (ok) {
        std::printf("mirror:\n  %-32s %.4f\n", "bilinear",
                    pattern::error(enlarged(mirrors[0]), mirror_truth, kBorder));
    }
    for (const Case& c : mirrors) {
        ok = ok && run(gpu, rr, rig, kFrames, c, got);
        if (!ok) break;
        const double error = pattern::error(got, mirror_truth, kBorder);
        std::printf("  %-32s %.4f\n", c.name, error);
        if (&c == mirrors) {
            right = error;
        } else if (!(right < 0.7 * error)) {
            std::printf("FAIL the distance of what is mirrored should help much more\n");
            ++failures;
        }
    }
    rig.destroy(gpu);
    if (!ok || failures > 0) return false;

    // The feature made anew: another mode, another size, one frame.
    Rig small;
    pattern::Image small_got(static_cast<int>(kRender.width), static_cast<int>(kRender.height));
    ok = small.create(gpu, kRender, kRender) && rr.resize(kRender, kRender, UpscalerQuality::Dlaa) &&
         run(gpu, rr, small, 1, {.name = "", .velocity = {0, 0}}, small_got);
    small.destroy(gpu);
    if (ok) std::printf("  set up again at full size: fine\n");
    return ok;
}

}   // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // keep what was said if the driver ends the program
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false,
                     .selector = argc > 1 ? argv[1] : "", .dlss = true}, gpu)) {
        return 1;
    }
    gpu.wait_limit_seconds = 10;

    int code = 1;
    std::string why_not;
    if (validation_error_count() > 0) {
        std::printf("FAIL validation errors while creating the device with DLSS's extensions\n");
    } else if (std::unique_ptr<RayReconstruction> rr = dlss_rr_create(gpu, why_not, true); !rr) {
        std::printf("Ray Reconstruction is not available: %s\n", why_not.c_str());
        code = kSkipped;
    } else if (validation_error_count() > 0) {
        std::printf("FAIL validation errors while starting NGX\n");
    } else if (pictures(gpu, *rr)) {
        code = 0;
    }
    // (Ray Reconstruction is gone here, before the device.)
    gpu_destroy(gpu);
    if (validation_error_count() > 0) code = 1;
    if (code == 0) std::printf("all Ray Reconstruction tests passed\n");
    return code;
}
