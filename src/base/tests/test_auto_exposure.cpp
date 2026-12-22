// Tests the automatic exposure (base/auto_exposure.h): the right answer in the
// first frame, for pictures whose answer can be worked out here; what is very
// dark or very bright does not count; and the way from one answer to the next
// takes the promised time, whatever the frame rate.
//   test_auto_exposure --cpu    the shader translated to C++
//   test_auto_exposure          on the GPU, against the CPU
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/auto_exposure.h"
#include "base/tests/auto_exposure_on_cpu.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <cstdio>
#include <limits>
#include <random>
#include <string>

namespace {

int g_failures = 0;

void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

std::string text(const char* format, auto... values)
{
    char line[256];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

const double kGrey = std::log2(0.18);

CpuImage even(VkExtent2D size, float light)
{
    CpuImage picture(size);
    for (glm::vec4& p : picture.pixels) p = {light, light, light, 1};
    return picture;
}

// Half dark, half of it 16 times as bright, a black corner, a lamp.
CpuImage scene(VkExtent2D size, float light)
{
    CpuImage picture(size);
    for (uint32_t y = 0; y < size.height; ++y) {
        for (uint32_t x = 0; x < size.width; ++x) {
            float v = x * 2 < size.width ? light : 16 * light;
            if (x * 10 < size.width) v = 0;
            if (x * 50 >= size.width * 49) v = 5000;
            picture.pixels[size_t{y} * size.width + x] = {v, v, v, 1};
        }
    }
    return picture;
}

void settings()
{
    std::printf("settings\n");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const ExposureSettings s = exposure_settings_checked({.strength = nan, .darkest = 2, .brightest = 2, .least = 3, .most = -3, .lighter = -1, .darker = 1e9f});
    expect(s.strength == 0.8f && s.darkest + s.brightest < 0.96f && s.least <= s.most && s.lighter == 0 && s.darker <= 1000, "impossible settings are brought within their limits");
    const ExposurePush p = exposure_push({1920, 1080}, {}, 1.0f / 60, false), again = exposure_push({1920, 1080}, {}, 1.0f / 30, false);
    // Two steps of a sixtieth of a second are one of a thirtieth.
    expect(std::abs((1 - p.to_darker) * (1 - p.to_darker) - (1 - again.to_darker)) < 1e-6f, "the way does not depend on the frame rate");
    expect(exposure_push({1, 1}, {}, 0, true).to_lighter == 1 && exposure_push({1, 1}, {}, 0, false).to_lighter == 0, "at once, or not at all without time");
}

void first_answer(uint32_t mistake = 0)
{
    std::printf("right from the first frame\n");
    const ExposureSettings full = {.strength = 1, .least = -16, .most = 16, .mistake = mistake};
    // Every light level and every size. The bins are a quarter of a stop
    // apart; between two of them the darker share is left out first.
    double worst = 0;
    for (float stops = -14; stops < 13; stops += 0.37f) {
        CpuImage picture = even({64, 40}, std::exp2(stops));
        worst = std::max(worst, std::abs(double(CpuExposure().frame(picture, full, 0, true).stops) - (kGrey - stops)));
    }
    expect(worst < 0.09, text("evenly lit pictures: at most %.3f stops off", worst));
    for (const VkExtent2D size : {VkExtent2D{1, 1}, {3, 2}, {5, 500}, {33, 17}, {1920, 1080}}) {
        CpuImage picture = even(size, 2);
        const float stops = CpuExposure().frame(picture, full, 0, true).stops;
        expect(std::abs(stops - (kGrey - 1)) < 0.03, text("%ux%u: %.3f stops", size.width, size.height, double(stops)));
    }
    // Half strength: half the way.
    CpuImage dim = even({64, 40}, std::exp2(-6.0f));
    const float half = CpuExposure().frame(dim, {.strength = 0.5f, .mistake = mistake}, 0, true).stops;
    expect(std::abs(half - 0.5 * (kGrey + 6)) < 0.02, text("half strength: %.3f stops", double(half)));
    const float most = CpuExposure().frame(dim, {.strength = 1, .most = 2, .mistake = mistake}, 0, true).stops;
    expect(most == 2, "never more than allowed");
}

// Of the scene above, 10 % are black, 2 % are a lamp. Without the darkest 20
// and the brightest 10 % there are 30 % of one light and 40 of the other.
void extremes_do_not_count(uint32_t mistake = 0)
{
    std::printf("the darkest and the brightest do not count\n");
    CpuImage picture = scene({400, 200}, 0.5f);
    const ExposureSettings s = {.strength = 1, .darkest = 0.2f, .brightest = 0.1f, .least = -16, .most = 16, .mistake = mistake};
    const float brightness = CpuExposure().frame(picture, s, 0, true).brightness;
    const double want = (30 * -1.0 + 40 * 3.0) / 70;
    expect(std::abs(brightness - want) < 0.05, text("mean of the logarithm %.3f, by hand %.3f", double(brightness), want));
}

void takes_its_time(uint32_t mistake = 0)
{
    std::printf("the way to a new answer\n");
    CpuImage day = even({64, 40}, 4), night = even({64, 40}, 0.004f);
    const ExposureSettings s = {.strength = 1, .least = -16, .most = 16, .lighter = 3, .darker = 1, .mistake = mistake};
    for (const float rate : {30.0f, 144.0f}) {
        CpuExposure eye;
        const double at_day = eye.frame(day, s, 0, true).stops;
        double after_1s = 0;
        for (int i = 0; i < int(rate); ++i) after_1s = eye.frame(night, s, 1 / rate, false).stops;
        const double at_night = CpuExposure().frame(night, s, 0, true).stops, gone = (after_1s - at_day) / (at_night - at_day);
        expect(std::abs(gone - (1 - std::exp(-1.0))) < 0.01, text("into the dark at %.0f frames per second: %.3f of the way after a second", double(rate), gone));
        CpuExposure other;
        other.frame(night, s, 0, true);
        for (int i = 0; i < int(rate); ++i) after_1s = other.frame(day, s, 1 / rate, false).stops;
        const double lit = (after_1s - at_night) / (at_day - at_night);
        expect(std::abs(lit - (1 - std::exp(-3.0))) < 0.01, text("into the light: %.3f", lit));
    }
    // A cut is another place, not a walk.
    CpuExposure eye;
    eye.frame(day, s, 0, true);
    const float cut = eye.frame(night, s, 1.0f / 60, true).stops, fresh = CpuExposure().frame(night, s, 0, true).stops;
    expect(cut == fresh, text("after a cut at once: %.3f, afresh %.3f", double(cut), double(fresh)));
}

void broken_pictures()
{
    std::printf("broken pictures\n");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (const float value : {nan, -nan, inf, -inf, -1.0f, 0.0f, 3e38f, 1e-45f}) {
        CpuImage picture = even({64, 40}, value);
        CpuExposure eye;
        const CpuExposure::Answer a = eye.frame(picture, {}, 0, true);
        CpuImage good = even({64, 40}, 1);
        const CpuExposure::Answer b = eye.frame(good, {}, 0, true);
        expect(std::isfinite(a.stops) && std::isfinite(a.factor) && a.factor > 0 && std::isfinite(a.brightness) && std::abs(b.stops - 0.8 * kGrey) < 0.03,
               text("a picture of %g: %.2f stops, and right again in the next frame", double(value), double(a.stops)));
    }
    CpuImage spots = even({200, 120}, 0.18f);
    for (size_t i = 0; i < spots.pixels.size(); i += 401) spots.pixels[i] = glm::vec4(i % 2 ? nan : inf);
    const float stops = CpuExposure().frame(spots, {.strength = 1}, 0, true).stops;
    expect(std::abs(stops) < 0.1, text("a few broken pixels change nothing: %.3f stops", double(stops)));
}

// A sequence of frames through base/auto_exposure.h, compared with the CPU.
void on_gpu(Gpu& gpu)
{
    constexpr VkExtent2D kSize = {333, 141};
    AutoExposure exposure;
    GpuImage hdr;
    bool ok = auto_exposure_create(gpu, exposure) &&
              image_create(gpu, {.extent = kSize, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, hdr);
    CpuExposure eye;
    for (uint32_t frame = 0; ok && frame < 8; ++frame) {
        CpuImage picture = scene(kSize, frame < 3 ? 0.02f : 3.0f);
        picture.pixels[5] = glm::vec4(std::numeric_limits<float>::quiet_NaN());
        picture.store();     // first, so that both work with the same numbers
        std::vector<uint64_t> halves;
        for (const glm::vec4& p : picture.pixels) halves.push_back(glm::packHalf4x16(p));
        GpuBuffer staging;
        const bool cut = frame == 6;
        ok = buffer_create_with_data(gpu, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, halves.data(), halves.size() * 8, staging) &&
             gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
                 const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {kSize.width, kSize.height, 1}};
                 vkCmdCopyBufferToImage(cmd, staging.buffer, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
                 auto_exposure_draw(gpu, exposure, cmd, frame % kFramesInFlight, hdr, {}, 0.1f, cut);
             });
        buffer_destroy(gpu, staging);
        const CpuExposure::Answer want = eye.frame(picture, {}, 0.1f, cut || frame == 0);
        ExposureMemory got = {};
        ok = ok && buffer_read(gpu, exposure.memory, &got, sizeof(got));
        if (ok) expect(std::abs(got.stops - want.stops) < 0.01 && std::abs(got.factor / want.factor - 1) < 0.01f,
                       text("GPU, frame %u: %.4f stops, on the CPU %.4f", frame, double(got.stops), double(want.stops)));
    }
    expect(ok, "the passes run");
    image_destroy(gpu, hdr);
    auto_exposure_destroy(gpu, exposure);
}

void must_notice(uint32_t mistake, const char* name, void (*test)(uint32_t))
{
    const int before = g_failures;
    std::printf("mistake %u, %s; the next FAIL is wanted\n", mistake, name);
    test(mistake);
    const bool noticed = g_failures > before;
    g_failures = before;
    expect(noticed, text("mistake %u is noticed", mistake));
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--cpu") {
        settings();
        first_answer();
        extremes_do_not_count();
        takes_its_time();
        broken_pictures();
        must_notice(kBreakSlowCut, "no jump at a cut", takes_its_time);
        must_notice(116, "all pixels count", extremes_do_not_count);
        must_notice(117, "speeds swapped", takes_its_time);
        expect(CpuImage::faults == 0, "no access outside a picture");
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
        on_gpu(gpu);
        vkDeviceWaitIdle(gpu.device);
        gpu_destroy(gpu);
        expect(validation_error_count() == 0, "validation has nothing to say");
    }
    std::printf(g_failures == 0 ? "automatic exposure ok\n" : "automatic exposure WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
