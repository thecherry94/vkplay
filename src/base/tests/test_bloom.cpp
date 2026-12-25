// Tests the bloom (base/bloom.h): no light may be made or lost, the glow of a
// light is the same on all sides and does not pulse while the light moves,
// and broken pixels stay harmless.
//   test_bloom --cpu    the shader translated to C++
//   test_bloom          on the GPU, against the CPU
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/bloom.h"
#include "base/buffer.h"
#include "base/hdr_readback.h"
#include "base/tests/bloom_on_cpu.h"
#include "base/tests/picture_error.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <cstdio>
#include <limits>
#include <random>
#include <string>
#include <tuple>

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

double brightness(glm::vec4 c) { return double(c.r) + c.g + c.b; }

double sum(const CpuImage& image)
{
    double all = 0;
    for (const glm::vec4& p : image.pixels) all += brightness(p);
    return all;
}

// All light of the picture once the glow is mixed into it, over that before.
double light_kept(CpuImage& picture, const BloomSettings& s, Keep how = Keep::Exact)
{
    CpuImage glow = bloom_on_cpu(picture, s, how);
    double all = 0;
    for (uint32_t y = 0; y < picture.height; ++y) {
        for (uint32_t x = 0; x < picture.width; ++x) all += brightness(glm::vec4(with_glow(picture, glow, s.share, x, y, s.mistake), 0));
    }
    return all / sum(picture);
}

CpuImage point(VkExtent2D size, uint32_t x, uint32_t y, float light = 1000)
{
    CpuImage picture(size);
    picture.pixels[size_t{y} * size.width + x] = {light, light, light, 1};
    return picture;
}

// Night: a dark wall that gets a little lighter to one side, rows of glowing
// tubes, thin bright lines and single sparks.
CpuImage night_street(VkExtent2D size)
{
    CpuImage picture(size);
    std::mt19937 random(3);
    for (uint32_t y = 0; y < size.height; ++y) {
        for (uint32_t x = 0; x < size.width; ++x) {
            const float u = float(x) / float(size.width), v = float(y) / float(size.height);
            glm::vec3 c = glm::vec3(0.004f, 0.006f, 0.012f) * (1 + 3 * u) * (1.2f - v);
            if (std::abs(v - 0.3f) < 0.012f && u > 0.2f && u < 0.45f) c = {40, 3, 12};
            if (std::abs(u - 0.7f) < 0.006f && v > 0.15f && v < 0.6f) c = {2, 18, 30};
            if (std::abs(v - 0.8f) < 0.02f && std::abs(u - 0.5f) < 0.04f) c = {9, 6, 2.5f};
            if (random() % 20000 == 0) c = glm::vec3(300);
            picture.pixels[size_t{y} * size.width + x] = glm::vec4(c, 1);
        }
    }
    return picture;
}

// ---- The plan --------------------------------------------------------------------
void plan()
{
    std::printf("the plan\n");
    const std::vector<VkExtent2D> hd = bloom_sizes({1920, 1080});
    expect(hd.size() == 7 && hd[0].width == 960 && hd[0].height == 540 && hd[6].width == 15 && hd[6].height == 9, "1920x1080: 7 images, from 960x540 to 15x9");
    double reads = 0, written = 0;
    for (const BloomPass& pass : bloom_passes({1920, 1080}, {})) {
        const double pixels = double(pass.push.to_size.x) * pass.push.to_size.y;
        reads += pixels * (pass.up ? 5 : 4);
        written += pixels;
    }
    const double pixels = 1920.0 * 1080;
    std::printf("       %zu passes, per pixel of the output %.2f reads and %.2f pixels written, and one read when mixed\n", 2 * hd.size() - 1, reads / pixels, written / pixels);
    expect(reads / pixels < 3.1, "at most 3.1 reads per pixel");
    for (const VkExtent2D size : {VkExtent2D{1, 1}, {3, 2}, {1, 500}, {500, 1}, {7680, 4320}, {16384, 16384}}) {
        const std::vector<VkExtent2D> sizes = bloom_sizes(size);
        bool ok = !sizes.empty() && sizes.size() <= kMaxBloomLevels;
        VkExtent2D before = size;
        for (const VkExtent2D s : sizes) {
            ok = ok && s.width >= 1 && s.height >= 1 && s.width == (before.width + 1) / 2 && s.height == (before.height + 1) / 2;
            before = s;
        }
        ok = ok && bloom_passes(size, {}).size() == 2 * sizes.size() - 1;
        expect(ok, text("%ux%u: %zu images, each half of the one before", size.width, size.height, sizes.size()));
    }
    expect(bloom_sizes({0, 0}).empty() && bloom_passes({0, 0}, {}).empty(), "no picture, no passes");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const BloomSettings odd = bloom_settings_checked({.share = nan, .width = 7});
    expect(odd.share == 0 && odd.width == 1, "impossible settings are brought within their limits");
}

// ---- Energy ------------------------------------------------------------------------
void light_is_kept(uint32_t mistake = 0)
{
    std::printf("no light is made or lost\n");
    const BloomSettings all = {.share = 1, .width = 0.8f, .mistake = mistake};     // nothing but glow: the hardest case
    // Sizes whose halves are all even: exact up to rounding, for every pixel.
    double least = 1e9, most = 0;
    for (const uint32_t at : {0u, 1u, 5u, 37u, 126u, 127u}) {
        CpuImage picture = point({128, 128}, at, 127 - at / 2);
        const double kept = light_kept(picture, all);
        least = std::min(least, kept);
        most = std::max(most, kept);
    }
    expect(least > 1 - 2e-5 && most < 1 + 2e-5, text("128x128, single pixels: %.6f to %.6f of their light", least, most));
    // Odd halves: exact inside, close at the right and lower edge.
    least = 1e9, most = 0;
    for (uint32_t i = 0; i < 24; ++i) {
        CpuImage picture = i < 12 ? point({160, 143}, 80, 131 + i) : point({143, 160}, 119 + i, 80);
        const double kept = light_kept(picture, all);
        least = std::min(least, kept);
        most = std::max(most, kept);
    }
    expect(least > 0.9 && most < 1.25, text("160x143, single pixels at the odd edge: %.3f to %.3f of their light", least, most));
    CpuImage inside = point({160, 143}, 61, 40);
    const double kept_inside = light_kept(inside, all);
    expect(std::abs(kept_inside - 1) < 1e-4, text("and further inside: %.6f", kept_inside));

    // Whole pictures, with a share as in a lens.
    const BloomSettings lens = {.share = 0.05f, .width = 0.8f, .mistake = mistake};
    for (const VkExtent2D size : {VkExtent2D{320, 180}, {321, 179}, {37, 23}, {5, 3}, {2, 1}, {1, 1}, {200, 1}}) {
        CpuImage picture = night_street(size);
        const double kept = light_kept(picture, lens);
        expect(std::abs(kept - 1) < 5e-4, text("%ux%u, a street at night: %.6f", size.width, size.height, kept));
    }
    // The same light everywhere stays the same light everywhere.
    CpuImage even({117, 61});
    for (glm::vec4& p : even.pixels) p = {0.5f, 2, 7, 1};
    double off = 0;
    for (const glm::vec4& p : bloom_on_cpu(even, all, Keep::Exact).pixels) off = std::max({off, std::abs(p.r / 0.5 - 1), std::abs(p.g / 2.0 - 1), std::abs(p.b / 7.0 - 1)});
    expect(off < 1e-5, text("an even picture stays even: at most %.1e off", off));
}

// ---- Shape ---------------------------------------------------------------------------
void alike_on_all_sides(uint32_t mistake = 0)
{
    std::printf("the glow is alike on all sides\n");
    // A light of 2x2 pixels in the middle of the picture.
    constexpr uint32_t n = 256;
    CpuImage picture({n, n});
    for (const uint32_t i : {n / 2 - 1, n / 2}) picture.pixels[i * n + n / 2 - 1] = picture.pixels[i * n + n / 2] = glm::vec4(1000);
    CpuImage glow = bloom_on_cpu(picture, {.share = 1, .width = 0.8f, .mistake = mistake}, Keep::Exact);
    const uint32_t half = n / 2;
    const auto at = [&](uint32_t x, uint32_t y) { return double(glow.pixels[y * half + x].g); };
    double worst = 0;
    for (uint32_t y = 0; y < half; ++y) {
        for (uint32_t x = 0; x < half; ++x) {
            for (const double other : {at(half - 1 - x, y), at(x, half - 1 - y), at(y, x)}) worst = std::max(worst, std::abs(at(x, y) / other - 1));
        }
    }
    expect(worst < 1e-4, text("mirrored and turned it differs by at most %.1e", worst));
    // Round, although every step works on squares: along the axis and along
    // the diagonal, 40 pixels away.
    const double axis = at(half / 2 + 20, half / 2), diagonal = at(half / 2 + 14, half / 2 + 14);
    expect(std::abs(axis / diagonal - 1) < 0.1, text("40 pixels away the axis has %.3f of the diagonal's light", axis / diagonal));

    // How it falls: straight on double logarithmic paper.
    CpuImage wide({1024, 1024});
    for (const uint32_t i : {511u, 512u}) wide.pixels[i * 1024 + 511] = wide.pixels[i * 1024 + 512] = glm::vec4(1000);
    CpuImage far_glow = bloom_on_cpu(wide, {.share = 1, .width = 0.8f, .mistake = mistake}, Keep::Exact);
    const auto ring = [&](double radius) {
        double light = 0;
        int count = 0;
        for (uint32_t y = 0; y < 512; ++y) {
            for (uint32_t x = 0; x < 512; ++x) {
                if (std::abs(std::hypot(x - 255.5, y - 255.5) / radius - 1) < 0.1) light += far_glow.pixels[size_t{y} * 512 + x].g, ++count;
            }
        }
        return light / count;
    };
    // Further out it falls less: the last image holds all light that would
    // have gone on to wider ones.
    const double slope = std::log2(ring(16) / ring(4)) / 2;
    std::printf("       light at 8, 16, 32, 64, 128 pixels: %.3g %.3g %.3g %.3g %.3g\n", ring(4), ring(8), ring(16), ring(32), ring(64));
    expect(std::abs(slope + 2.2) < 0.1, text("from 8 to 32 pixels it falls with distance^%.2f", slope));
}

// ---- Moving lights ---------------------------------------------------------------------
// A light of one pixel in steps of a quarter pixel, as an upscaler would draw
// it: spread over the pixels it covers. The glow around it must move along
// and not pulse. How much it varies at places that move with the light, at
// this distance in all directions, as a share of its mean:
struct Wobble {
    double at_distance[3] = {};     // 4, 8 and 16 pixels
    double total = 0;               // of all its light
};
Wobble moving_light(uint32_t mistake)
{
    constexpr VkExtent2D size = {128, 128};
    constexpr float kDistances[] = {4, 8, 16};
    std::vector<double> seen[3][8], totals;
    for (int i = 0; i < 64; ++i) {
        const float x = 50 + 0.25f * float(i), y = 60 + 0.125f * float(i);
        CpuImage picture(size);
        const float left = std::floor(x), top = std::floor(y), fx = x - left, fy = y - top;
        for (const auto& [dx, dy, share] : {std::tuple{0, 0, (1 - fx) * (1 - fy)}, {1, 0, fx * (1 - fy)}, {0, 1, (1 - fx) * fy}, {1, 1, fx * fy}}) {
            picture.pixels[(size_t(top) + size_t(dy)) * size.width + size_t(left) + size_t(dx)] = glm::vec4(1000 * share);
        }
        CpuImage glow = bloom_on_cpu(picture, {.share = 1, .width = 0.8f, .mistake = mistake}, Keep::Exact);
        totals.push_back(sum(glow));
        for (int d = 0; d < 3; ++d) {
            for (int side = 0; side < 8; ++side) {
                const float angle = float(side) * 0.785398f;
                const float at[2] = {(x + 0.5f + kDistances[d] * std::cos(angle)) / size.width, (y + 0.5f + kDistances[d] * std::sin(angle)) / size.height};
                glm::vec4 there;
                glow.sample_level(nullptr, at, 0, &there, sizeof(there));
                seen[d][side].push_back(there.g);
            }
        }
    }
    const auto spread = [](const std::vector<double>& v) {
        double all = 0;
        for (const double x : v) all += x;
        return (*std::max_element(v.begin(), v.end()) - *std::min_element(v.begin(), v.end())) / (all / double(v.size()));
    };
    Wobble w;
    w.total = spread(totals);
    for (int d = 0; d < 3; ++d) {
        for (const std::vector<double>& side : seen[d]) w.at_distance[d] = std::max(w.at_distance[d], spread(side));
    }
    return w;
}

void lights_do_not_pulse(uint32_t mistake = 0)
{
    std::printf("the glow of a moving light does not pulse\n");
    const Wobble w = moving_light(mistake);
    expect(w.at_distance[0] < 0.35 && w.at_distance[1] < 0.25 && w.at_distance[2] < 0.12,
           text("4, 8 and 16 pixels from the light it varies by %.1f, %.1f and %.1f %%", 100 * w.at_distance[0], 100 * w.at_distance[1], 100 * w.at_distance[2]));
    expect(w.total < 1e-4, text("all of its light varies by %.1e", w.total));
}

// ---- Broken pixels ------------------------------------------------------------------------
void broken_pixels_are_harmless(uint32_t mistake = 0)
{
    std::printf("broken pixels\n");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    CpuImage clean = night_street({160, 90});
    clean.pixels[45 * 160 + 80] = glm::vec4(0);
    const BloomSettings s = {.share = 0.05f, .width = 0.8f, .mistake = mistake};
    CpuImage want = bloom_on_cpu(clean, s, Keep::Exact);
    for (const float value : {nan, -nan, -1.0f, -inf, inf, 3e38f, 65504.0f}) {
        CpuImage picture = clean;
        picture.pixels[45 * 160 + 80] = glm::vec4(value);
        CpuImage glow = bloom_on_cpu(picture, s, Keep::Exact);
        bool finite = true;
        double off = 0;
        for (size_t i = 0; i < glow.pixels.size(); ++i) {
            for (int c = 0; c < 3; ++c) {
                const float x = glow.pixels[i][c];
                finite = finite && std::isfinite(x) && x >= 0;
                off = std::max(off, std::abs(double(x) - want.pixels[i][c]) / (double(want.pixels[i][c]) + 0.01));
            }
        }
        expect(finite, text("a pixel of %g: the glow is finite", double(value)));
        if (!(value > 0)) expect(off < 0.6, text("  and elsewhere as before: at most %.2f of the light there missing", off));
    }
}

// ---- The small format --------------------------------------------------------------------
void small_format_is_enough()
{
    std::printf("11, 11 and 10 bits against 16 each, as stored in the final 8 bits\n");
    CpuImage picture = night_street({640, 360});
    for (const float share : {0.05f, 0.2f}) {
        const BloomSettings s = {.share = share, .width = 0.8f};
        CpuImage exact = bloom_on_cpu(picture, s, Keep::Exact);
        for (const auto& [name, how, limit] : {std::tuple{"half floats", Keep::Half, 0.1}, {"small, to the nearest", Keep::Small, 3.0}, {"small, cut off", Keep::SmallCutOff, 3.0}}) {
            CpuImage glow = bloom_on_cpu(picture, s, how);
            double worst = 0, squares = 0;
            glm::dvec3 all(0), all_exact(0);
            for (uint32_t y = 0; y < picture.height; ++y) {
                for (uint32_t x = 0; x < picture.width; ++x) {
                    const glm::vec3 a = with_glow(picture, glow, share, x, y), b = with_glow(picture, exact, share, x, y);
                    for (int c = 0; c < 3; ++c) {
                        const double d = stored(a[c] * 8.0) - stored(b[c] * 8.0);     // 3 stops of exposure
                        worst = std::max(worst, std::abs(d));
                        squares += d * d;
                    }
                }
            }
            for (const glm::vec4& p : glow.pixels) all += glm::dvec3(p);
            for (const glm::vec4& p : exact.pixels) all_exact += glm::dvec3(p);
            const glm::dvec3 lost = 100.0 * (all / all_exact - 1.0);
            expect(worst < limit && std::abs(lost.b) < 0.3, text("share %.2f, %-22s worst %.2f, rms %.3f of 255; glow %+.2f %+.2f %+.2f %%", double(share), name, worst,
                                       std::sqrt(squares / (3.0 * double(picture.pixels.size()))), lost.r, lost.g, lost.b));
        }
    }
}

// ---- On the GPU ------------------------------------------------------------------------------
// The same picture through base/bloom.h, compared with the CPU, twice in a
// row: the second frame must not see anything of the first.
void on_gpu(Gpu& gpu)
{
    Bloom bloom;
    bool ok = bloom_create(gpu, bloom);
    for (const VkExtent2D size : {VkExtent2D{64, 64}, {5, 3}, {1, 1}, {641, 359}, {1920, 1080}}) {
        if (!ok) break;
        CpuImage picture = night_street(size);
        picture.pixels[0] = glm::vec4(std::numeric_limits<float>::quiet_NaN());
        picture.store();     // first, so that both work with the same numbers
        std::vector<uint64_t> halves;
        for (const glm::vec4& p : picture.pixels) halves.push_back(glm::packHalf4x16(p));
        GpuBuffer staging;
        GpuImage hdr;
        const BloomSettings settings = {.share = 0.05f, .width = 0.8f};
        ok = bloom_resize(gpu, size, bloom) &&
             buffer_create_with_data(gpu, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, halves.data(), halves.size() * 8, staging) &&
             image_create(gpu, {.extent = size, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, hdr) &&
             gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
                 const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {size.width, size.height, 1}};
                 vkCmdCopyBufferToImage(cmd, staging.buffer, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
             });
        CpuImage want = bloom_on_cpu(picture, settings);
        for (int frame = 0; ok && frame < 2; ++frame) {
            FloatImage got;
            ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) { bloom_draw(bloom, cmd, hdr, settings, nullptr); }) &&
                 hdr_read_back(gpu, bloom.levels.front(), VK_IMAGE_LAYOUT_GENERAL, got);
            double worst = 0;
            for (size_t i = 0; ok && i < got.rgb.size(); ++i) {
                // 6 and 5 bits, rounded in 13 passes, perhaps always downwards.
                const double right = want.pixels[i / 3][static_cast<int>(i % 3)];
                worst = std::max(worst, std::abs(double(got.rgb[i]) - right) / (right + 1e-4));
            }
            if (ok) expect(worst < 0.12, text("GPU, %ux%u, frame %d: at most %.1f %% from the CPU", size.width, size.height, frame, 100 * worst));
        }
        image_destroy(gpu, hdr);
        buffer_destroy(gpu, staging);
    }
    expect(ok, "the passes run");
    bloom_destroy(gpu, bloom);
}

// A mistake is noticed when its test fails; that is no failure of ours.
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
        plan();
        light_is_kept();
        alike_on_all_sides();
        lights_do_not_pulse();
        broken_pixels_are_harmless();
        small_format_is_enough();
        must_notice(kBreakBloomAdds, "the share is added, not moved", light_is_kept);
        must_notice(111, "read half a pixel off", alike_on_all_sides);
        must_notice(112, "one read per pixel on the way down", lights_do_not_pulse);
        must_notice(113, "no mirror at the edge", light_is_kept);
        must_notice(114, "broken pixels are passed on", broken_pixels_are_harmless);
        expect(CpuImage::faults == 0, "no access outside a picture");
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
        on_gpu(gpu);
        vkDeviceWaitIdle(gpu.device);
        gpu_destroy(gpu);
        expect(validation_error_count() == 0, "validation has nothing to say");
    }
    std::printf(g_failures == 0 ? "bloom ok\n" : "bloom WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
