// The waves that wind makes on a lake: whether they are as steep and as high as those that people have measured, run with the wind at the speed their length has, and
// begin again without a jump (--cpu). Without a word: whether the shader makes the same of them as the processor does.
//   test_wind_waves [--cpu]
#include "base/buffer.h"
#include "base/gpu.h"
#include "base/log.h"
#include "base/vk_util.h"
#include "base/water.h"
#include "base/wind_waves.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <string>
#include <vector>

namespace {

constexpr double kTurn = 2 * std::numbers::pi;
constexpr size_t kCells = size_t{kWaveCells} * kWaveCells;
int g_failures = 0;

std::string text(const char* format, ...)
{
    char line[400];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof(line), format, values);
    va_end(values);
    return line;
}
void expect(bool ok, const std::string& what)
{
    std::printf("  %s %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

glm::dvec2 variances(const std::vector<glm::vec2>& slopes, uint32_t map)
{
    glm::dvec2 sum(0);
    for (size_t i = 0; i < kCells; ++i) sum += glm::dvec2(slopes[map * kCells + i]) * glm::dvec2(slopes[map * kCells + i]);
    return sum / static_cast<double>(kCells);
}

void as_measured()
{
    std::printf("as steep and as high as measured\n");
    for (const float speed : {2.0f, 4.0f, 8.0f}) {
        const LakeWind wind = {speed, 0, 400};
        const WaveSpectrum s = wave_spectrum(wind);
        // Of one sea chance makes more or less; the mean of three moments of it is close enough.
        glm::dvec2 all(0);
        for (const double clock : {0.0, 7.0, 31.0}) {
            const std::vector<glm::vec2> slopes = wave_slopes(s, clock);
            all += (variances(slopes, 0) + variances(slopes, 1)) / 3.0;
        }
        const double got = all.x + all.y + 2 * s.rest, wanted = 0.003 + 0.00512 * speed;
        expect(std::abs(got / wanted - 1) < 0.08, text("wind %.0f m/s: slopes vary by %.4f, by Cox and Munk %.4f; along the wind %.2f times as much as across", speed, got, wanted, all.x / all.y));
        expect(all.x > all.y, "more of it along the wind than across");
        // The height from crest to trough of the highest third is four times how much the surface varies.
        double height = 0;
        const double step = 0.001;
        for (double x = std::log(0.1); x < std::log(kTurn / 0.05); x += step) {
            const double k = std::exp(x);
            height += wave_steepness(wind, k) / (k * k) * step;
        }
        const double g = 9.81, jonswap = 0.0016 * std::sqrt(g * wind.fetch / (speed * speed)) * speed * speed / g;
        expect(std::abs(4 * std::sqrt(height) / jonswap - 1) < 0.25, text("waves %.1f cm high, by JONSWAP's own rule %.1f cm", 400 * std::sqrt(height), 100 * jonswap));
    }
}

// The transform against the plain sum of all waves, at a few places.
void adds_up_right()
{
    std::printf("the transform is the sum of all waves\n");
    const WaveSpectrum s = wave_spectrum({5, 20, 700});
    const double clock = 12.34;
    const std::vector<glm::vec2> slopes = wave_slopes(s, clock);
    double worst = 0;
    for (uint32_t map = 0; map < kWaveMaps; ++map) {
        const double cell = kTurn / kWaveMapSize[map];
        for (const glm::uvec2 at : {glm::uvec2(0, 0), {17, 200}, {255, 3}, {128, 128}}) {
            std::complex<double> sum = 0;
            for (uint32_t z = 0; z < kWaveCells; ++z) {
                for (uint32_t x = 0; x < kWaveCells; ++x) {
                    const size_t i = map * kCells + size_t{z} * kWaveCells + x;
                    const double kx = (x < 128 ? int(x) : int(x) - 256) * cell, kz = (z < 128 ? int(z) : int(z) - 256) * cell;
                    const glm::vec4 h = s.start[i].height;
                    const std::complex<double> turn = std::polar(1.0, double{s.turns[i]} * clock), height = std::complex<double>(h.x, h.y) * std::conj(turn) + std::complex<double>(h.z, h.w) * turn;
                    sum += std::complex<double>(-kz, kx) * height * std::polar(1.0, kTurn * (x * at.x + z * at.y) / 256.0);
                }
            }
            worst = std::max(worst, std::abs(sum - std::complex<double>(slopes[map * kCells + at.y * kWaveCells + at.x].x, slopes[map * kCells + at.y * kWaveCells + at.x].y)));
        }
    }
    expect(worst < 1e-5, text("at most %.1e apart", worst));
}

void runs_with_the_wind()
{
    std::printf("each wave runs at its own speed, and with the wind\n");
    const WaveSpectrum s = wave_spectrum({4, 0, 400});
    // The wave with four crests along the wind in the large map: 2.75 m long. Its crest is where the map, multiplied by it, says.
    const auto crest = [&](double clock, int crests) {
        const std::vector<glm::vec2> slopes = wave_slopes(s, clock);
        std::complex<double> sum = 0;
        for (uint32_t z = 0; z < kWaveCells; ++z) {
            for (uint32_t x = 0; x < kWaveCells; ++x) sum += double{slopes[size_t{z} * kWaveCells + x].x} * std::polar(1.0, -kTurn * crests * x / 256.0);
        }
        return std::arg(sum);
    };
    for (const int crests : {10, 20}) {
        const double length = double{kWaveMapSize[0]} / crests, dt = 0.02, turned = std::remainder(crest(1.0 + dt, crests) - crest(1.0, crests), kTurn), speed = -turned / kTurn * length / dt, wanted = std::sqrt(9.81 * length / kTurn);
        expect(std::abs(speed / wanted - 1) < 0.05, text("%.2f m long: %.2f m/s with the wind, wanted %.2f", length, speed, wanted));
    }
    const std::vector<glm::vec2> now = wave_slopes(s, 3.5), later = wave_slopes(s, 3.5 + kWavesRepeat), just = wave_slopes(s, kWavesRepeat - 1e-4), begin = wave_slopes(s, 0);
    double apart = 0, jump = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        apart = std::max(apart, double{glm::length(now[i] - later[i])});
        jump = std::max(jump, double{glm::length(just[i] - begin[i])});
    }
    expect(apart < 1e-3 && jump < 0.05, text("after %.0f s all is as it was (%.1e apart), without a jump (%.3f)", kWavesRepeat, apart, jump));
    const glm::vec2 north = blows_to({4, 0, 400}), east = blows_to({4, 90, 400});
    expect(north.y > 0.999f && east.x < -0.999f, "a wind from the north blows to the south, one from the east to the west");
}

// One level of a picture of four half floats that shaders may read.
bool image_level_read(Gpu& gpu, const GpuImage& image, uint32_t level, std::vector<glm::vec4>& out)
{
    const uint32_t side = kWaveCells >> level;
    GpuBuffer buffer;
    std::vector<uint64_t> halves(size_t{side} * side);
    const bool ok = buffer_create(gpu, halves.size() * 8, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, buffer) && gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, 1}, .imageExtent = {side, side, 1}};
        vkCmdCopyImageToBuffer(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer.buffer, 1, &region);
        image_barrier(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, 0, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }) && buffer_read(gpu, buffer, halves.data(), halves.size() * 8);
    buffer_destroy(gpu, buffer);
    out.clear();
    for (const uint64_t h : halves) out.push_back(glm::unpackHalf4x16(h));
    return ok;
}

void on_gpu(Gpu& gpu)
{
    std::printf("the shader against the processor\n");
    const LakeWind wind = {4, 330, 400};
    const WaveSpectrum s = wave_spectrum(wind);
    WindWaves waves;
    bool ok = wind_waves_create(gpu, wind, waves);
    for (const double clock : {0.0, 2.5, 400.0}) {
        if (!ok) break;
        const std::vector<glm::vec2> want = wave_slopes(s, clock);
        std::vector<glm::vec2> got(want.size());
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) { wind_waves_draw(waves, cmd, nullptr, clock); }) && buffer_read(gpu, waves.slopes, got.data(), got.size() * sizeof(glm::vec2));
        double worst = 0;
        for (size_t i = 0; i < want.size(); ++i) worst = std::max(worst, double{glm::length(got[i] - want[i])});
        expect(ok && worst < 0.02, text("after %.1f s at most %.4f apart, where slopes vary by %.3f", clock, worst, std::sqrt(variances(want, 0).x)));
        // The pictures: the finest level is those numbers, the coarsest their mean and that of their squares.
        for (uint32_t map = 0; ok && map < kWaveMaps; ++map) {
            std::vector<glm::vec4> finest, coarsest, middle;
            ok = image_level_read(gpu, waves.maps[map], 0, finest) && image_level_read(gpu, waves.maps[map], 3, middle) && image_level_read(gpu, waves.maps[map], kWaveLevels - 1, coarsest);
            if (!ok) break;
            double off = 0, off_middle = 0;
            glm::dvec4 mean(0);
            std::vector<glm::dvec4> blocks(32 * 32);
            for (size_t i = 0; i < kCells; ++i) {
                const glm::dvec2 slope(got[map * kCells + i]);
                const glm::dvec4 both(slope, slope * slope);
                off = std::max(off, glm::length(glm::dvec4(finest[i]) - both));
                mean += both / double(kCells);
                blocks[(i / kWaveCells / 8) * 32 + i % kWaveCells / 8] += both / 64.0;
            }
            for (size_t i = 0; i < blocks.size(); ++i) off_middle = std::max(off_middle, glm::length(glm::dvec4(middle[i]) - blocks[i]));
            expect(off < 1e-3 && off_middle < 1e-3 && glm::length(glm::dvec4(coarsest[0]) - mean) < 1e-3,
                   text("map %u: finest level %.1e, a middle one %.1e and the last %.1e from what they should be", map, off, off_middle, glm::length(glm::dvec4(coarsest[0]) - mean)));
        }
    }
    expect(ok, "the passes run");
    wind_waves_destroy(gpu, waves);
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--cpu") {
        as_measured();
        adds_up_right();
        runs_with_the_wind();
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
        on_gpu(gpu);
        vkDeviceWaitIdle(gpu.device);
        gpu_destroy(gpu);
        expect(validation_error_count() == 0, "validation has nothing to say");
    }
    std::printf("%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
