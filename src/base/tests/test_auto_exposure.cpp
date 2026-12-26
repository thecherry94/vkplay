// Tests the automatic exposure (base/auto_exposure.h): the right answer in the
// first frame, for pictures whose answer can be worked out here; what is very
// dark or very bright does not count; and the way from one answer to the next
// takes the promised time, whatever the frame rate. The same for the white balance.
//   test_auto_exposure --cpu    the shader translated to C++
//   test_auto_exposure          on the GPU, against the CPU
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/auto_exposure.h"
#include "base/tests/auto_exposure_on_cpu.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <span>
#include <string>
#include <vector>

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

// ---- White balance -----------------------------------------------------------

// Light that is so many stops warmer than white. The line of lamps, as in auto_exposure.slang.
const glm::dvec2 kLamps = {0.507, -0.862};
glm::dvec3 lamp_light(double warm) { return {std::exp2(warm * kLamps.x), 1, std::exp2(warm * kLamps.y)}; }
double brightness_of(const glm::dvec3& c) { return glm::dot(c, glm::dvec3(0.2126, 0.7152, 0.0722)); }

// A room of nearly grey tiles in that light. `colourful`: a share of them is painted red, or green.
CpuImage room(double warm, double colourful = 0, double black = 0)
{
    CpuImage picture({160, 96});
    std::mt19937 random(7);
    const auto chance = [&] { return static_cast<double>(random()) / 4294967296.0; };
    std::vector<glm::vec4> tiles(20 * 12);              // of 8 x 8 pixels
    for (glm::vec4& tile : tiles) {
        const double light = std::exp2(4 * chance() - 4), tint = 0.2 * chance() - 0.1, what = chance();
        glm::dvec3 paint = glm::exp2(glm::dvec3(tint, 0, -tint));
        if (what < colourful) paint = what < 0.7 * colourful ? glm::dvec3(1, 0.05, 0.04) : glm::dvec3(0.05, 0.6, 0.1);
        tile = glm::vec4(glm::vec3(what > 1 - black ? glm::dvec3(0) : light * paint * lamp_light(warm)), 1);
    }
    for (size_t i = 0; i < picture.pixels.size(); ++i) picture.pixels[i] = tiles[i / picture.width / 8 * 20 + i % picture.width / 8];
    return picture;
}

double warm_of(CpuImage picture, uint32_t mistake = 0)
{
    CpuExposure eye;
    eye.frame(picture, {.white = 0.4f, .mistake = mistake}, 0, true);
    return eye.memory.warm;
}

void lamps_get_whiter(uint32_t mistake = 0)
{
    std::printf("the light of lamps gets whiter\n");
    for (const double warm : {0.0, 0.3, 0.64, 0.92}) {
        CpuImage picture = room(warm);
        CpuExposure eye;
        eye.frame(picture, {.white = 0.4f, .mistake = mistake}, 0, true);
        const ExposureMemory& m = eye.memory;
        const glm::dvec3 before = lamp_light(warm), after = before * glm::dvec3(m.red, m.green, m.blue);
        const double left_red = std::log2(after.r / after.g) / kLamps.x, left_blue = std::log2(after.b / after.g) / kLamps.y;
        expect(std::abs(m.warm - warm) < 0.02 && std::abs(left_red - 0.6 * warm) < 0.02 && std::abs(left_blue - 0.6 * warm) < 0.02,
               text("light %.2f stops warmer than white: found %.3f, left of it %.3f in red and %.3f in blue", warm, double(m.warm), left_red, left_blue));
        const double brighter = std::log2(brightness_of(after) / brightness_of(before));
        expect(std::abs(brighter) < 0.003, text("  and as bright as before: %+.4f stops", brighter));
    }
}

void paint_is_not_light(uint32_t mistake = 0)
{
    std::printf("what is painted says little about the light\n");
    const double plain = warm_of(room(0.6), mistake), signs = warm_of(room(0.6, 0.3), mistake);
    expect(std::abs(signs - plain) < 0.05, text("with red and green signs on a third of the walls: %.3f, without %.3f", signs, plain));
    expect(std::abs(warm_of(room(0.6, 0, 0.6), mistake) - plain) < 0.02, "black corners say nothing");
}

void an_evening_stays_blue(uint32_t mistake = 0)
{
    std::printf("an evening stays blue\n");
    CpuImage picture = room(-0.8);
    CpuExposure eye;
    eye.frame(picture, {.white = 0.4f, .mistake = mistake}, 0, true);
    expect(eye.memory.warm == 0 && eye.memory.red == 1 && eye.memory.green == 1 && eye.memory.blue == 1, text("blue light: factors %.3f %.3f %.3f",
           double(eye.memory.red), double(eye.memory.green), double(eye.memory.blue)));
}

void a_fire_stays_a_fire(uint32_t mistake = 0)
{
    std::printf("a fire stays a fire\n");
    const double warm = warm_of(room(1.64), mistake);
    expect(warm == 1, text("light 1.64 stops warmer than white is taken for %.3f", warm));
}

void colour_takes_its_time(uint32_t mistake = 0)
{
    std::printf("the way to another colour of light\n");
    CpuImage day = room(0), lamps = room(0.9);
    const ExposureSettings s = {.lighter = 3, .darker = 1, .white = 0.4f, .mistake = mistake};
    const double there = warm_of(lamps);
    for (const float rate : {30.0f, 144.0f}) {
        for (const bool in : {true, false}) {
            CpuExposure eye;
            const double from = in ? 0 : there, to = in ? there : 0;
            eye.frame(in ? day : lamps, s, 0, true);
            for (int i = 0; i < int(rate); ++i) eye.frame(in ? lamps : day, s, 1 / rate, false);
            const double gone = (eye.memory.warm - from) / (to - from);
            expect(std::abs(gone - (1 - std::exp(-1.0))) < 0.01, text("%s at %.0f frames per second: %.3f of the way after a second", in ? "into the lamps" : "out of them", double(rate), gone));
        }
    }
    CpuExposure eye;
    eye.frame(day, s, 0, true);
    eye.frame(lamps, s, 1.0f / 60, true);
    expect(eye.memory.warm == static_cast<float>(there), "after a cut at once");
    eye.frame(lamps, {}, 1.0f / 60, false);
    expect(eye.memory.warm == 0, "forgotten when nobody asks any more");
}

void colour_changes_nothing_else()
{
    std::printf("with or without a white balance\n");
    CpuImage picture = room(0.7, 0.2);
    CpuExposure with, without;
    with.frame(picture, {.white = 0.4f}, 0, true);
    without.frame(picture, {}, 0, true);
    expect(with.memory.stops == without.memory.stops && with.memory.seen == without.memory.seen && with.memory.low == without.memory.low, "the exposure is the same");
    const auto empty = [](std::span<const int32_t> list) { return std::ranges::all_of(list, [](int32_t n) { return n == 0; }); };
    expect(empty(without.memory.greyness) && empty(without.memory.grey) && empty(with.memory.greyness) && empty(with.memory.warmth) && !empty(with.memory.grey), "nothing is counted twice, or for nobody");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (size_t i = 0; i < picture.pixels.size(); i += 37) picture.pixels[i] = glm::vec4(i % 2 ? nan : inf, i % 3 ? -1.0f : 1e-30f, i % 5 ? 3e38f : 0.0f, 1);
    CpuExposure eye;
    eye.frame(picture, {.white = 1}, 0, true);
    expect(std::isfinite(eye.memory.red) && eye.memory.red > 0.3f && eye.memory.blue < 4 && std::abs(eye.memory.warm - with.memory.warm) < 0.1f, text("broken pixels: %.3f instead of %.3f", double(eye.memory.warm), double(with.memory.warm)));
}

// A sequence of frames through base/auto_exposure.h, compared with the CPU.
void on_gpu(Gpu& gpu)
{
    constexpr VkExtent2D kSize = {333, 141};
    const ExposureSettings settings = {.white = 0.4f};
    AutoExposure exposure;
    GpuImage hdr;
    bool ok = auto_exposure_create(gpu, exposure) &&
              image_create(gpu, {.extent = kSize, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, hdr);
    CpuExposure eye;
    for (uint32_t frame = 0; ok && frame < 8; ++frame) {
        CpuImage picture = scene(kSize, frame < 3 ? 0.02f : 3.0f);
        const glm::vec4 lamps = glm::vec4(glm::vec3(lamp_light(frame < 5 ? 0.7 : 0.2)), 1);
        for (glm::vec4& p : picture.pixels) p *= lamps;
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
                 auto_exposure_draw(gpu, exposure, cmd, frame % kFramesInFlight, hdr, settings, 0.1f, cut);
             });
        buffer_destroy(gpu, staging);
        const CpuExposure::Answer want = eye.frame(picture, settings, 0.1f, cut || frame == 0);
        ExposureMemory got = {};
        ok = ok && buffer_read(gpu, exposure.memory, &got, sizeof(got));
        if (ok) expect(std::abs(got.stops - want.stops) < 0.01 && std::abs(got.factor / want.factor - 1) < 0.01f,
                       text("GPU, frame %u: %.4f stops, on the CPU %.4f", frame, double(got.stops), double(want.stops)));
        const ExposureMemory& on_cpu = eye.memory;
        if (ok) expect(on_cpu.warm > 0.1f && std::abs(got.warm - on_cpu.warm) < 0.002f && std::abs(got.red - on_cpu.red) < 0.002f && std::abs(got.green - on_cpu.green) < 0.002f && std::abs(got.blue - on_cpu.blue) < 0.002f,
                       text("  and light %.4f stops warm, on the CPU %.4f", double(got.warm), double(on_cpu.warm)));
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
        lamps_get_whiter();
        paint_is_not_light();
        an_evening_stays_blue();
        a_fire_stays_a_fire();
        colour_takes_its_time();
        colour_changes_nothing_else();
        must_notice(674, "paint counts as light", paint_is_not_light);
        must_notice(675, "another colour at once", colour_takes_its_time);
        must_notice(676, "blue light is made whiter as well", an_evening_stays_blue);
        must_notice(677, "and that of a fire like that of a lamp", a_fire_stays_a_fire);
        must_notice(679, "the picture gets darker", lamps_get_whiter);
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
