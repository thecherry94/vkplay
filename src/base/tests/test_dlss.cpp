// NVIDIA DLSS on the real GPU: a moving picture known at every point goes in
// at 640x360 and must come out at 1280x720 close to the truth, better than
// plain enlarging, and worse when it is told the wrong motion or jitter.
//
//     test_dlss [part of the GPU's name]
//
// Exit codes: 0 passed, 1 failed, 77 no DLSS here (the reason is printed).
// Stops at the first error; no wait is longer than 10 seconds.
#include "base/dlss.h"
#include "base/log.h"
#include "base/tests/upscaler_rig.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr int kSkipped = 77;
constexpr VkExtent2D kRender = {640, 360}, kOutput = {1280, 720};
constexpr VkFormat kMotionFormat = VK_FORMAT_R16G16_SFLOAT;
const glm::vec2 kVelocity = {5.0f, -3.0f};   // output pixels per frame, to the right and up

// The images of one upscaler setting.
struct Rig {
    InputImage color, depth, motion;
    OutputImage output;

    bool create(Gpu& gpu, VkExtent2D render, VkExtent2D out)
    {
        return color.create<uint64_t>(gpu, render, kHdrFormat) && motion.create<uint32_t>(gpu, render, kMotionFormat) &&
               depth.create<float>(gpu, render, VK_FORMAT_D32_SFLOAT) && output.create(gpu, out);
    }

    void destroy(Gpu& gpu)
    {
        for (InputImage* image : {&color, &depth, &motion}) image->destroy(gpu);
        output.destroy(gpu);
    }
};

// Shows `frames` frames to the upscaler and reads back the last result.
// False = give up: something failed or validation complained.
bool run(Gpu& gpu, Upscaler& upscaler, Rig& rig, int frames, glm::vec2 velocity, glm::vec2 motion_sign,
         glm::vec2 jitter_sign, pattern::Image& out)
{
    const VkExtent2D render = rig.color.image.extent;
    const size_t pixels = size_t{render.width} * render.height;
    const uint32_t motion = glm::packHalf2x16(pattern::motion(velocity) * motion_sign);
    if (!rig.motion.write(gpu, std::vector<uint32_t>(pixels, motion)) ||
        !rig.depth.write(gpu, std::vector<float>(pixels, 0.1f / 5.0f))) {   // a wall, 5 m away
        return false;
    }
    for (int frame = 0; frame < frames; ++frame) {
        const pattern::Image image =
            pattern::render(static_cast<int>(render.width), static_cast<int>(render.height), frame, velocity, pattern::jitter(frame));
        if (!rig.color.write(gpu, as_halves(image))) return false;

        bool evaluated = false;
        const bool submitted = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
            for (const InputImage* input : {&rig.color, &rig.motion, &rig.depth}) input->upload(cmd);
            rig.output.begin(cmd);
            evaluated = upscaler.evaluate({
                .cmd = cmd,
                .color = &rig.color.image,
                .depth = &rig.depth.image,
                .motion = &rig.motion.image,
                .output = &rig.output.image,
                .jitter = pattern::jitter(frame) * jitter_sign,
                .reset = frame == 0,
                .dt = 1.0f / 60.0f,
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

bool pictures(Gpu& gpu, Upscaler& upscaler)
{
    const VkExtent2D offered = upscaler.render_size(kOutput, UpscalerQuality::Performance);
    for (uint32_t q = 0; q < kUpscalerQualityCount; ++q) {
        const UpscalerQuality quality = static_cast<UpscalerQuality>(q);
        const VkExtent2D size = upscaler.render_size(kOutput, quality);
        std::printf("  %-18s %4ux%u\n", upscaler_quality_name(quality), size.width, size.height);
    }
    if (offered.width != kRender.width || offered.height != kRender.height) {
        std::printf("FAIL performance mode wants %ux%u for %ux%u, expected half the size\n", offered.width,
                    offered.height, kOutput.width, kOutput.height);
        return false;
    }

    const int width = static_cast<int>(kOutput.width), height = static_cast<int>(kOutput.height), last = pattern::kFrames - 1;
    constexpr int kBorder = 64;
    const pattern::Image truth = pattern::truth(width, height, last, kVelocity);
    const double plain = pattern::error(
        pattern::bilinear(pattern::render(static_cast<int>(kRender.width), static_cast<int>(kRender.height), last, kVelocity,
                                          pattern::jitter(last)), width, height, pattern::jitter(last)), truth, kBorder);
    std::printf("error against the true picture (0 = the same):\n  %-24s %.4f\n", "bilinear", plain);

    struct Case {
        const char* name;
        glm::vec2 motion_sign, jitter_sign;
    };
    const Case cases[] = {
        {"DLSS", {1, 1}, {1, 1}},
        {"DLSS, motion x wrong", {-1, 1}, {1, 1}},
        {"DLSS, motion y wrong", {1, -1}, {1, 1}},
        {"DLSS, motion both wrong", {-1, -1}, {1, 1}},
        {"DLSS, jitter x wrong", {1, 1}, {-1, 1}},
        {"DLSS, jitter y wrong", {1, 1}, {1, -1}},
        {"DLSS, jitter both wrong", {1, 1}, {-1, -1}},
    };
    Rig rig;
    bool ok = rig.create(gpu, kRender, kOutput) && upscaler.resize(kRender, kOutput, UpscalerQuality::Performance);
    double right = 0.0;
    int failures = 0;
    for (const Case& test : cases) {
        pattern::Image got(width, height);
        ok = ok && run(gpu, upscaler, rig, pattern::kFrames, kVelocity, test.motion_sign, test.jitter_sign, got);
        if (!ok) break;
        const double error = pattern::error(got, truth, kBorder);
        std::printf("  %-24s %.4f\n", test.name, error);
        if (&test == cases) {
            right = error;
            if (!(error < 0.15 && error < 0.9 * plain)) {
                std::printf("FAIL DLSS should be close to the truth and clearly better than bilinear\n");
                ++failures;
            }
        } else if (!(error > 1.05 * right)) {
            std::printf("FAIL a wrong sign should make it worse: is the right one really right?\n");
            ++failures;
        }
    }
    rig.destroy(gpu);
    if (!ok || failures > 0) return false;

    // The feature made anew: another mode, another size, one frame.
    Rig small;
    pattern::Image got(static_cast<int>(kRender.width), static_cast<int>(kRender.height));
    ok = small.create(gpu, kRender, kRender) && upscaler.resize(kRender, kRender, UpscalerQuality::Dlaa) &&
         run(gpu, upscaler, small, 1, {0, 0}, {1, 1}, {1, 1}, got);
    small.destroy(gpu);
    if (ok) std::printf("  set up again as DLAA: fine\n");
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
    } else if (std::unique_ptr<Upscaler> dlss = dlss_create(gpu, why_not, true); !dlss) {
        std::printf("DLSS is not available: %s\n", why_not.c_str());
        code = kSkipped;
    } else if (validation_error_count() > 0) {
        std::printf("FAIL validation errors while starting NGX\n");
    } else if (pictures(gpu, *dlss)) {
        code = 0;
    }
    // (DLSS is gone here, before the device.)
    gpu_destroy(gpu);
    if (validation_error_count() > 0) code = 1;
    if (code == 0) std::printf("all DLSS tests passed\n");
    return code;
}
