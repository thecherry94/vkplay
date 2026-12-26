// Tests the tone by area (base/local_tone.h): it does what a slow version in double precision does, areas come closer to each
// other without a halo at their edge, contrast inside them stays, and pictures that need nothing stay as they are.
//   test_local_tone --cpu    the shader translated to C++
//   test_local_tone          on the GPU, against the CPU
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/buffer.h"
#include "base/hdr_readback.h"
#include "base/local_tone.h"
#include "base/tests/auto_exposure_on_cpu.h"
#include "base/tests/local_tone_on_cpu.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <utility>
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

// Everything here is counted in stops above middle grey.
float light_of(double stops) { return static_cast<float>(0.18 * std::exp2(stops)); }

// A picture out of a function of the place, 0 to 1 both ways.
using Scene = std::function<double(double u, double v)>;
CpuImage picture_of(VkExtent2D size, const Scene& scene)
{
    CpuImage picture(size);
    for (uint32_t y = 0; y < size.height; ++y) {
        for (uint32_t x = 0; x < size.width; ++x) {
            const float light = light_of(scene((x + 0.5) / size.width, (y + 0.5) / size.height));
            picture.pixels[size_t{y} * size.width + x] = {light, light, light, 1};
        }
    }
    return picture;
}

// An evening: clouds of some shape three stops above a meadow with blades, hills between them, a tree with holes, a lamp.
double evening(double u, double v)
{
    if (std::hypot((u - 0.86) * 1.78, v - 0.72) < 0.012) return 6;
    const double hill = 0.52 + 0.04 * std::sin(7 * u) + 0.02 * std::sin(17 * u + 1);
    const double tree = std::hypot((u - 0.4) * 1.78, v - 0.42);
    if (tree < 0.17 && std::sin(90 * u * 1.78) + std::sin(83 * v + 2) > -0.7) return -2.6 + 0.4 * std::sin(240 * u) * std::sin(200 * v);
    if (v < hill) return 2.2 + 0.7 * v + 0.45 * std::sin(9 * u + 3 * std::sin(6 * v)) * std::cos(14 * v) + 0.15 * std::sin(31 * u + 17 * v);
    if (v < hill + 0.06) return -1.6;
    return -0.9 - 0.8 * (v - 0.6) + 0.5 * std::sin(330 * u + 3 * std::sin(90 * v));
}

// The picture as the renderer would show it, but for the curve.
struct Shown {
    CpuLocalTone tone;
    std::vector<double> before, after;     // of each pixel, stops
    double change(size_t i) const { return after[i] - before[i]; }
};
struct Wish {
    float strength = 0.5f;
    uint32_t mistake = 0;
    float stops = 0;                       // an exposure set by hand
    float automatic = 0;                   // strength of the automatic one
    CpuFormat kept = CpuFormat::Half;
};
ExposureMemory seen_in(CpuImage& picture, float automatic, uint32_t mistake)
{
    CpuExposure eye;
    eye.frame(picture, {.strength = automatic, .least = -16, .most = 16, .mistake = mistake}, 0, true);
    return eye.memory;
}
Shown shown(CpuImage& picture, const ExposureMemory& eye, const Wish& wish = {})
{
    Shown s = {local_tone_on_cpu(picture, eye, {.strength = wish.strength, .mistake = wish.mistake}, {.stops = wish.stops, .automatic = wish.automatic > 0}, nullptr, wish.kept), {}, {}};
    const double exposure = std::exp2(double(wish.stops) + (wish.automatic > 0 ? double(eye.stops) : 0));
    for (uint32_t y = 0; y < picture.height; ++y) {
        for (uint32_t x = 0; x < picture.width; ++x) {
            const glm::dvec3 c = glm::dvec3(picture.pixels[size_t{y} * picture.width + x]) * exposure;
            const double stops = std::log2(std::max(c.g, 1e-10) / 0.18);
            s.before.push_back(stops);
            s.after.push_back(stops + stops_by_area(s.tone.lines, c, x, y));
        }
    }
    return s;
}
Shown shown(CpuImage& picture, const Wish& wish = {}) { return shown(picture, seen_in(picture, wish.automatic, wish.mistake), wish); }

// ---- The slow version --------------------------------------------------------------
// Written from the description of the method, not from the shader: for every brightness a whole picture and its whole chain, in
// double precision, at whatever size it is given.
struct Plane {
    uint32_t width = 0, height = 0;
    std::vector<double> v;
    Plane(uint32_t w, uint32_t h) : width(w), height(h), v(size_t{w} * h) {}
    double& at(uint32_t x, uint32_t y) { return v[size_t{y} * width + x]; }
    double held(int64_t x, int64_t y) const { return v[static_cast<size_t>(std::clamp<int64_t>(y, 0, height - 1)) * width + static_cast<size_t>(std::clamp<int64_t>(x, 0, width - 1))]; }
};
Plane half_of(const Plane& p)
{
    constexpr double kWeights[] = {1 / 8.0, 3 / 8.0, 3 / 8.0, 1 / 8.0};
    Plane out((p.width + 1) / 2, (p.height + 1) / 2);
    for (uint32_t y = 0; y < out.height; ++y) {
        for (uint32_t x = 0; x < out.width; ++x) {
            for (int j = 0; j < 4; ++j) {
                for (int i = 0; i < 4; ++i) out.at(x, y) += kWeights[i] * kWeights[j] * p.held(int64_t{2} * x + i - 1, int64_t{2} * y + j - 1);
            }
        }
    }
    return out;
}
Plane blown_up(const Plane& p, uint32_t width, uint32_t height)
{
    Plane out(width, height);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const int64_t cx = x / 2, cy = y / 2, dx = x % 2 ? 1 : -1, dy = y % 2 ? 1 : -1;
            out.at(x, y) = 0.5625 * p.held(cx, cy) + 0.1875 * (p.held(cx + dx, cy) + p.held(cx, cy + dy)) + 0.0625 * p.held(cx + dx, cy + dy);
        }
    }
    return out;
}
struct Slow {
    double strength, below, above, first = -4.5, step = 1.5;
    int count = 7;
    double areas(double x) const
    {
        const auto bent = [](double d) { return d <= 0 ? 0 : d < 1.5 ? d * d / 3 : d - 0.75; };
        const auto moved = [&](double d) { return bent(d) - bent(d - 4.5); };
        return x - strength * moved(x - above) + 0.6 * strength * moved(below - x);
    }
    // What becomes of the picture; `sizes`: of images in the chain.
    Plane operator()(const Plane& x, size_t sizes) const
    {
        std::vector<Plane> own = {x};
        while (own.size() < sizes) own.push_back(half_of(own.back()));
        std::vector<Plane> differences;                       // what the answer has of each size
        for (size_t i = 0; i + 1 < sizes; ++i) differences.emplace_back(own[i].width, own[i].height);
        // The smallest image has nothing below it. It is taken itself, blown up first.
        const Plane smallest = blown_up(own[sizes - 1], own[sizes - 2].width, own[sizes - 2].height);
        const auto share_of = [&](double brightness, int k) { return std::max(1 - std::abs(std::clamp((brightness - first) / step, 0.0, count - 1.0) - k), 0.0); };
        for (int k = 0; k < count; ++k) {
            const double g = first + k * step;
            const auto bent = [&](double brightness) {
                const double d = brightness - g, area = areas(brightness) - areas(g);
                return area + (d - area) * std::exp(-d * d / 4.5);
            };
            std::vector<Plane> chain = {x};
            for (double& p : chain[0].v) p = bent(p);
            while (chain.size() < sizes) chain.push_back(half_of(chain.back()));
            for (size_t i = 0; i + 1 < sizes; ++i) {
                const Plane blurred = blown_up(chain[i + 1], chain[i].width, chain[i].height);
                for (size_t p = 0; p < chain[i].v.size(); ++p) {
                    differences[i].v[p] += share_of(own[i].v[p], k) * (chain[i].v[p] - blurred.v[p]);
                    if (i + 2 == sizes) differences[i].v[p] += share_of(smallest.v[p], k) * (areas(smallest.v[p]) + blurred.v[p] - bent(smallest.v[p]));
                }
            }
        }
        Plane answer = differences[sizes - 2];
        for (size_t i = sizes - 2; i-- > 0;) {
            answer = blown_up(answer, own[i].width, own[i].height);
            for (size_t p = 0; p < answer.v.size(); ++p) answer.v[p] += differences[i].v[p];
        }
        return answer;
    }
};
Slow slow_for(const ExposureMemory& eye, double strength, double stops)
{
    const double to_grey = stops - std::log2(0.18);
    return {.strength = strength, .below = std::min(double(eye.seen) + to_grey, 0.75), .above = std::max(double(eye.low) + to_grey, -0.75)};
}

struct Spread {
    double mean = 0, most = 0, of_99 = 0;    // 99 of 100 are smaller than the last
};
Spread spread(std::vector<double> off)
{
    Spread s;
    for (double& d : off) d = std::abs(d), s.mean += d / double(off.size()), s.most = std::max(s.most, d);
    std::nth_element(off.begin(), off.begin() + static_cast<ptrdiff_t>(off.size() * 99 / 100), off.end());
    s.of_99 = off[off.size() * 99 / 100];
    return s;
}

// ---- The plan --------------------------------------------------------------------
void plan()
{
    std::printf("the plan\n");
    const std::vector<VkExtent2D> hd = local_tone_sizes({1920, 1080});
    expect(hd.size() == 6 && hd[0].width == 480 && hd[0].height == 270 && hd[5].width == 15 && hd[5].height == 9, "1920x1080: 6 images, from 480x270 to 15x9");
    expect(local_tone_passes({1920, 1080}, {.strength = 0.5f}, {}).size() == 12, "12 passes");
    for (const VkExtent2D size : {VkExtent2D{1, 1}, {3, 2}, {1, 500}, {500, 1}, {2560, 1440}, {7680, 4320}, {16384, 16384}}) {
        const std::vector<VkExtent2D> sizes = local_tone_sizes(size);
        bool ok = sizes.size() >= 2 && sizes.size() <= kMaxToneLevels && sizes[0].width == (size.width + 3) / 4 && sizes[0].height == (size.height + 3) / 4;
        for (size_t i = 1; i < sizes.size(); ++i) ok = ok && sizes[i].width == (sizes[i - 1].width + 1) / 2 && sizes[i].height == (sizes[i - 1].height + 1) / 2;
        expect(ok && local_tone_passes(size, {}, {}).size() == 2 * sizes.size(), text("%ux%u: %zu images, each half of the one before", size.width, size.height, sizes.size()));
    }
    expect(local_tone_sizes({0, 0}).empty() && local_tone_passes({0, 0}, {}, {}).empty(), "no picture, no passes");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    expect(local_tone_checked(nan) == 0 && local_tone_checked(-1) == 0 && local_tone_checked(7) == kMostLocalTone && local_tone_checked(0.5f) == 0.5f, "impossible settings are brought within their limits");
}

// ---- The same as the slow version ----------------------------------------------------
// The share that a scene gets by the height of its sun: the numbers of the book, and no step anywhere.
void by_the_sun()
{
    std::printf("by the height of the sun\n");
    const auto close = [](double a, double b) { return std::abs(a - b) < 0.005; };
    expect(local_tone_share(-90) == 0 && local_tone_share(-9) == 0, "nothing by night");
    expect(local_tone_share(-3) == 1 && local_tone_share(0) == 1 && local_tone_share(12) == 1, "all of it from a low sun to a dusk");
    expect(close(local_tone_share(40), 0.4) && close(local_tone_share(90), 0.4), "two fifths by day");
    expect(close(local_tone_share(-6), 0.5) && close(local_tone_share(26), 0.7), "half of the way in the middle between them");
    float worst = 0;
    for (float height = -20; height < 60; height += 0.05f) worst = std::max(worst, std::abs(local_tone_share(height + 0.05f) - local_tone_share(height)));
    // The sun climbs 15 degrees an hour at the most.
    expect(worst < 0.013f, text("by at most %.4f in twelve seconds of a real day", double(worst)));
    expect(local_tone_share(sun_height_for(-5.1f)) == 0 && local_tone_share(sun_height_for(-30)) == 0, "a photograph of a night counts as one");
    expect(close(local_tone_share(sun_height_for(-0.5f)), 0.4) && close(local_tone_share(sun_height_for(10)), 0.4), "and one of a day");
}

void as_the_slow_version(uint32_t mistake = 0)
{
    std::printf("as a slow version in double precision\n");
    for (const VkExtent2D size : {VkExtent2D{640, 360}, {641, 359}, {37, 61}, {5, 3}, {1, 1}}) {
        for (const float strength : {0.5f, kMostLocalTone}) {
            constexpr float kStops = 0.7f;
            CpuImage picture = picture_of(size, evening);
            const ExposureMemory eye = seen_in(picture, 0, 0);
            Shown s = shown(picture, eye, {.strength = strength, .mistake = mistake, .stops = kStops, .kept = CpuFormat::Full});
            const std::vector<VkExtent2D> sizes = local_tone_sizes(size);
            Plane blocks(sizes[0].width, sizes[0].height);
            for (uint32_t y = 0; y < blocks.height; ++y) {
                for (uint32_t x = 0; x < blocks.width; ++x) {
                    double sum = 0;
                    for (uint32_t i = 0; i < 16; ++i) sum += double(picture.pixels[size_t{std::min(4 * y + i / 4, size.height - 1)} * size.width + std::min(4 * x + i % 4, size.width - 1)].g);
                    blocks.at(x, y) = std::log2(sum / 16 / 0.18) + double(kStops);
                }
            }
            const Plane want = slow_for(eye, strength, kStops)(blocks, sizes.size());
            std::vector<double> off;
            for (size_t i = 0; i < want.v.size(); ++i) off.push_back(double(s.tone.answer.pixels[i].x + s.tone.answer.pixels[i].y) - want.v[i]);
            const Spread d = spread(off);
            expect(d.most < 2e-3, text("%ux%u, strength %.2f: at most %.1e stops off", size.width, size.height, double(strength), d.most));
        }
    }
}

// A quarter of the size and seven brightnesses against all pixels and 61, which is what the method means.
void close_to_the_whole(uint32_t mistake = 0)
{
    std::printf("a quarter of the size and seven brightnesses are enough\n");
    constexpr VkExtent2D kSize = {960, 540};
    CpuImage picture = picture_of(kSize, evening);
    const ExposureMemory eye = seen_in(picture, 0, 0);
    Shown s = shown(picture, eye, {.mistake = mistake});
    Plane all(kSize.width, kSize.height);
    all.v = s.before;
    Slow slow = slow_for(eye, 0.5, 0);
    slow.first = -9, slow.step = 0.25, slow.count = 73;
    const Plane want = slow(all, local_tone_sizes(kSize).size() + 2);
    std::vector<double> off, had;
    for (size_t i = 0; i < want.v.size(); ++i) off.push_back(s.after[i] - want.v[i]), had.push_back(s.before[i] - want.v[i]);
    const Spread d = spread(off), before = spread(had);
    expect(d.mean < 0.06 && d.of_99 < 0.3, text("mean %.3f stops off, 99 of 100 pixels less than %.2f (without any of it %.2f and %.2f)", d.mean, d.of_99, before.mean, before.of_99));
}

// ---- What must stay ------------------------------------------------------------------
void even_pictures_stay(uint32_t mistake = 0)
{
    std::printf("an even picture stays as it is\n");
    double worst = 0;
    for (const float automatic : {0.0f, 0.5f, 1.0f}) {
        for (double stops = -9; stops < 6; stops += 0.7) {
            CpuImage picture = picture_of({96, 64}, [&](double, double) { return stops; });
            const Shown s = shown(picture, {.mistake = mistake, .stops = 0.5f, .automatic = automatic});
            for (size_t i = 0; i < s.before.size(); ++i) worst = std::max(worst, std::abs(s.change(i)));
        }
    }
    expect(worst < 0.03, text("from 9 stops below grey to 6 above it, with and without automatic exposure: at most %.4f stops off", worst));
}

// What was not broken: a room with light from everywhere, with things on its walls and a soft shade in its corners.
void even_light_is_left_alone(uint32_t mistake = 0)
{
    std::printf("an evenly lit room is left alone\n");
    CpuImage picture = picture_of({640, 360}, [](double u, double v) {
        const double thing = std::fmod(u * 9, 1.0) < 0.5 && std::fmod(v * 5, 1.0) < 0.4 ? 0.8 * std::sin(13 * std::floor(u * 9) + 7 * std::floor(v * 5)) : 0;
        return -0.2 - 0.5 * std::abs(u - 0.5) + thing;
    });
    const Shown s = shown(picture, {.mistake = mistake});
    std::vector<double> changes;
    for (size_t i = 0; i < s.before.size(); ++i) changes.push_back(s.change(i));
    const Spread d = spread(changes);
    expect(d.mean < 0.08 && d.most < 0.25, text("it changes by %.3f stops, at most by %.2f", d.mean, d.most));
}

// ---- What it is for --------------------------------------------------------------------
// Two areas four stops apart, each with a pattern of its own.
void areas_come_closer(uint32_t mistake = 0)
{
    std::printf("areas come closer, without a halo, and what is inside them stays\n");
    constexpr VkExtent2D kSize = {960, 540};
    CpuImage flat = picture_of(kSize, [](double u, double) { return u < 0.5 ? -1.5 : 2.5; });
    Shown s = shown(flat, {.mistake = mistake});
    const auto at = [&](uint32_t x) { return s.after[size_t{300} * kSize.width + x]; };
    const double dark = at(8), bright = at(kSize.width - 8);
    expect(bright - dark > 1.8 && bright - dark < 2.9, text("4 stops between them become %.2f", bright - dark));
    // The two blocks at the edge are not counted: there the light of both is mixed.
    double halo = 0;
    for (uint32_t x = 8; x < kSize.width - 8; ++x) {
        if (x < kSize.width / 2 - 8) halo = std::max(halo, std::abs(at(x) - dark));
        if (x >= kSize.width / 2 + 8) halo = std::max(halo, std::abs(at(x) - bright));
    }
    expect(halo < 0.25, text("beside the edge an area is at most %.3f stops off", halo));

    // Waves of half a stop up and down, of three lengths.
    for (const double length : {12.0, 40.0, 150.0}) {
        const auto wave = [&](double u) { return 0.5 * std::sin(6.2831853 * u * kSize.width / length); };
        CpuImage waves = picture_of(kSize, [&](double u, double) { return (u < 0.5 ? -1.5 : 2.5) + wave(u); });
        s = shown(waves, {.mistake = mistake});
        double least = 1e9;
        for (const uint32_t from : {60u, 640u}) {
            double low = 1e9, high = -1e9;
            for (uint32_t x = from; x < from + 260; ++x) low = std::min(low, at(x)), high = std::max(high, at(x));
            least = std::min(least, high - low);
        }
        expect(least > 0.8, text("waves of %3.0f pixels keep %.0f %% of their contrast", length, 100 * least));
    }
}

// Lamps in a dark street, and the black under a cart.
void lamps_stay_lamps(uint32_t mistake = 0)
{
    std::printf("lamps stay lamps, and black stays black\n");
    CpuImage picture = picture_of({640, 360}, [](double u, double v) {
        if (std::hypot((u - 0.3) * 1.78, v - 0.4) < 0.08) return 7.0;
        return std::hypot((u - 0.7) * 1.78, v - 0.6) < 0.15 ? -10.0 : -2.0;
    });
    const Shown s = shown(picture, {.mistake = mistake});
    const double lamp = s.after[size_t{144} * 640 + 192], black = s.after[size_t{216} * 640 + 448];
    expect(lamp > 4.5, text("a lamp 7 stops above grey is shown %.2f above it", lamp));
    expect(black < -8, text("a hole 10 stops below grey is shown %.2f below it", -black));
}

void brighter_stays_brighter(uint32_t mistake = 0)
{
    std::printf("brighter stays brighter\n");
    // From dark to very bright, in one slow and in many quick slopes; steps between neighbours must keep their direction. Beside the jump
    // from the end of one slope to the beginning of the next, nine stops, a block holds light of both: not counted.
    for (const float strength : {0.5f, kMostLocalTone}) {
        for (const auto& [name, scene] : {std::pair<const char*, Scene>{"a slow slope", [](double u, double) { return -6 + 11 * u; }},
                                          std::pair<const char*, Scene>{"slopes one above the other", [](double u, double v) { return -5 + 9 * std::fmod(u * (1 + std::floor(v * 4)), 1.0); }}}) {
            CpuImage picture = picture_of({960, 128}, scene);
            const Shown s = shown(picture, {.strength = strength, .mistake = mistake});
            double back = 0, roughest = 0;
            for (uint32_t y = 0; y < 128; ++y) {
                if (y % 32 < 8 || y % 32 >= 24) continue;
                for (uint32_t x = 20; x < 948; ++x) {
                    const size_t i = size_t{y} * 960 + x;
                    if (s.before[i + 12] < s.before[i - 20]) continue;
                    back = std::max(back, s.after[i - 8] - s.after[i]);
                    roughest = std::max(roughest, std::abs(s.change(i) - 2 * s.change(i - 4) + s.change(i - 8)));
                }
            }
            expect(back < 0.02 && roughest < 0.12, text("%s, strength %.2f: at most %.3f stops back, bends of %.3f", name, double(strength), back, roughest));
        }
    }
}

void no_side_is_favoured(uint32_t mistake = 0)
{
    std::printf("the picture in a mirror\n");
    constexpr VkExtent2D kSize = {512, 256};
    CpuImage picture = picture_of(kSize, evening), turned = picture_of(kSize, [](double u, double v) { return evening(1 - u, 1 - v); });
    const ExposureMemory eye = seen_in(picture, 0, 0);
    const Shown a = shown(picture, eye, {.mistake = mistake}), b = shown(turned, eye, {.mistake = mistake});
    double worst = 0;
    for (size_t i = 0; i < a.after.size(); ++i) worst = std::max(worst, std::abs(a.after[i] - b.after[b.after.size() - 1 - i]));
    expect(worst < 0.02, text("turned round it differs by at most %.4f stops", worst));
}

// The same view on other screens.
void every_size_looks_alike(uint32_t mistake = 0)
{
    std::printf("the same on every screen\n");
    constexpr VkExtent2D kSmall = {960, 540};
    // Softer than the evening: at another size, sharp edges are other pixels.
    const Scene scene = [](double u, double v) { return 2.5 / (1 + std::exp((v - 0.5 - 0.05 * std::sin(8 * u)) * 60)) - 1.2 + 0.4 * std::sin(40 * u) * std::sin(23 * v); };
    CpuImage small = picture_of(kSmall, scene);
    const Shown a = shown(small, {.mistake = mistake});
    for (const uint32_t times : {2u, 3u, 4u}) {
        if (times == 3) continue;          // 2880 pixels: nothing new
        CpuImage large = picture_of({kSmall.width * times, kSmall.height * times}, scene);
        const Shown b = shown(large, {.mistake = mistake});
        std::vector<double> off;
        for (uint32_t y = 0; y < kSmall.height; ++y) {
            for (uint32_t x = 0; x < kSmall.width; ++x) off.push_back(a.change(size_t{y} * kSmall.width + x) - b.change((size_t{y} * times + times / 2) * large.width + x * times + times / 2));
        }
        const Spread d = spread(off);
        expect(d.mean < 0.03 && d.most < 0.12, text("%u times as wide: %.3f stops off, at most %.3f", times, d.mean, d.most));
    }
}

// Leaves before the sky: a block of 4x4 pixels holds both, and yet each pixel must get what is right for it.
void leaves_before_the_sky(uint32_t mistake = 0)
{
    std::printf("leaves before the sky\n");
    CpuImage picture = picture_of({960, 540}, [](double u, double v) { return std::sin(960 * u * 0.9) + std::sin(540 * v * 0.8) > 0.3 ? 2.5 : -2.0; });
    const Shown s = shown(picture, {.mistake = mistake});
    std::vector<double> bright, dark;
    for (size_t i = 0; i < s.before.size(); ++i) (s.before[i] > 0 ? bright : dark).push_back(s.change(i));
    const auto part = [](std::vector<double>& v, size_t percent) {
        const size_t i = v.size() * percent / 100;
        std::nth_element(v.begin(), v.begin() + static_cast<ptrdiff_t>(i), v.end());
        return v[i];
    };
    const double sky = part(bright, 95), leaf = part(dark, 5);
    expect(sky < -0.35 && leaf > -0.35, text("sky between leaves gets at least %.2f stops, the leaves at most %.2f darker", sky, -leaf));
}

// ---- What the camera does to the light first ----------------------------------------------
void knows_the_exposure_and_the_glow(uint32_t mistake = 0)
{
    std::printf("exposure and glow\n");
    // Four times the light and two stops less exposure are the same picture.
    CpuImage once = picture_of({320, 180}, evening), more = picture_of({320, 180}, [](double u, double v) { return evening(u, v) + 2; });
    const Shown a = shown(once, {.mistake = mistake}), b = shown(more, {.mistake = mistake, .stops = -2});
    double worst = 0;
    for (size_t i = 0; i < a.after.size(); ++i) worst = std::max(worst, std::abs(a.after[i] - b.after[i]));
    expect(worst < 0.02, text("four times the light, two stops less: at most %.4f stops off", worst));
    // Nothing but glow: then it alone is the picture.
    CpuImage black({320, 180}), glow = picture_of({160, 90}, evening), same = picture_of({320, 180}, evening);
    const ExposureMemory eye = seen_in(same, 0, 0);
    const CpuLocalTone of_glow = local_tone_on_cpu(black, eye, {.strength = 0.5f, .mistake = mistake}, {.glow_share = 1}, &glow), right = local_tone_on_cpu(same, eye, {.strength = 0.5f});
    std::vector<double> off;
    for (size_t i = 0; i < right.answer.pixels.size(); ++i) off.push_back(double(of_glow.answer.pixels[i].x - right.answer.pixels[i].x));
    const Spread d = spread(off);
    expect(d.mean < 0.05, text("the glow counts: %.3f stops off", d.mean));
}

void broken_pixels_are_harmless(uint32_t mistake = 0)
{
    std::printf("broken pixels\n");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    CpuImage clean = picture_of({320, 180}, evening);
    const ExposureMemory eye = seen_in(clean, 0, 0);
    const Shown want = shown(clean, eye);
    for (const float value : {nan, -nan, -1.0f, -inf, inf, 3e38f, 0.0f}) {
        CpuImage picture = clean;
        picture.pixels[size_t{40} * 320 + 200] = glm::vec4(value);
        CpuLocalTone tone = local_tone_on_cpu(picture, eye, {.strength = 0.5f, .mistake = mistake});
        bool finite = true;
        for (const glm::vec4& p : tone.lines.pixels) finite = finite && std::isfinite(p.x) && std::isfinite(p.y);
        double off = 0;
        for (uint32_t y = 0; finite && y < 180; ++y) {
            for (uint32_t x = 0; x < 320; ++x) {
                if (std::hypot(double(x) - 200, double(y) - 40) < 24) continue;
                const size_t i = size_t{y} * 320 + x;
                off = std::max(off, std::abs(stops_by_area(tone.lines, glm::dvec3(clean.pixels[i]), x, y) - want.change(i)));
            }
        }
        expect(finite && off < 0.1, text("a pixel of %g: %s, 24 pixels away at most %.3f stops off", double(value), finite ? "all is finite" : "NOT finite", off));
    }
    CpuImage black({64, 48});
    const Shown night = shown(black);
    expect(std::isfinite(night.after[0]), "a black picture");
}

// ---- Over time ------------------------------------------------------------------------------
// The camera turns from a dark wall towards a window within a fifth of a second. A part of the wall is in the picture all the time.
void no_pumping(uint32_t mistake = 0)
{
    std::printf("turning towards a window\n");
    const auto wall_over_time = [&](float strength, float& total, float& back) {
        CpuExposure eye;
        std::vector<double> wall;
        for (int frame = 0; frame < 240; ++frame) {
            const double window = std::clamp((frame - 30) / 12.0, 0.0, 1.0) * 0.6;       // so much of the picture, after half a second
            CpuImage picture = picture_of({320, 180}, [&](double u, double) { return u > 1 - window ? 3.5 : -2.0; });
            eye.frame(picture, {.strength = 0.8f, .mistake = mistake}, 1 / 60.0f, frame == 0);
            const Shown s = shown(picture, eye.memory, {.strength = strength, .mistake = mistake, .automatic = 0.8f});
            wall.push_back(s.after[size_t{90} * 320 + 40]);
        }
        // How far it moves, and how much of that is a detour.
        double way = 0;
        for (size_t i = 1; i < wall.size(); ++i) way += std::abs(wall[i] - wall[i - 1]);
        total = static_cast<float>(std::abs(wall.back() - wall.front()));
        back = static_cast<float>(way) - total;
    };
    float alone = 0, alone_back = 0, total = 0, back = 0;
    wall_over_time(0, alone, alone_back);
    wall_over_time(0.5f, total, back);
    expect(total < 0.8f * alone, text("the wall gets %.2f stops darker instead of %.2f", double(total), double(alone)));
    expect(back < 0.1f, text("and makes a detour of %.3f stops (%.3f by the exposure alone)", double(back), double(alone_back)));
}

// A lantern swings by half a pixel a frame: the wall around it must not flicker.
void calm_beside_a_lantern(uint32_t mistake = 0)
{
    std::printf("a lantern swings\n");
    std::vector<std::vector<double>> seen;
    CpuImage first = picture_of({640, 360}, [](double, double) { return -2.0; });
    const ExposureMemory eye = seen_in(first, 0, 0);
    for (int frame = 0; frame < 24; ++frame) {
        const double cx = 300 + 0.5 * frame;
        CpuImage picture = picture_of({640, 360}, [&](double u, double v) {
            const double distance = std::hypot(u * 640 - cx, v * 360 - 180), inside = std::clamp(20.5 - distance, 0.0, 1.0);
            return std::log2(std::exp2(-2.0) * (1 - inside) + std::exp2(4.0) * inside);
        });
        const Shown s = shown(picture, eye, {.mistake = mistake});
        std::vector<double> wall;
        for (const auto& [dx, dy] : {std::pair{34, 0}, {-34, 5}, {0, 30}, {60, 40}, {-100, -60}}) {
            wall.push_back(s.change(static_cast<size_t>(180 + dy) * 640 + static_cast<size_t>(std::lround(cx) + dx)));
        }
        seen.push_back(wall);
    }
    double jump = 0;
    for (size_t i = 1; i < seen.size(); ++i) {
        for (size_t p = 0; p < seen[i].size(); ++p) jump = std::max(jump, std::abs(seen[i][p] - seen[i - 1][p]));
    }
    expect(jump < 0.02, text("from frame to frame the wall beside it changes by at most %.4f stops", jump));
}

// ---- On the GPU ------------------------------------------------------------------------------
void on_gpu(Gpu& gpu)
{
    LocalTone tone;
    AutoExposure exposure;
    bool ok = local_tone_create(gpu, tone) && auto_exposure_create(gpu, exposure);
    for (const VkExtent2D size : {VkExtent2D{64, 64}, {5, 3}, {1, 1}, {641, 359}, {1920, 1080}, {2560, 1440}}) {
        if (!ok) break;
        CpuImage picture = picture_of(size, evening);
        for (size_t i = 0; i < picture.pixels.size(); ++i) picture.pixels[i] *= glm::vec4(1.1f, 1.0f, 0.7f, 1);
        picture.pixels[0] = glm::vec4(std::numeric_limits<float>::quiet_NaN());
        for (glm::vec4& p : picture.pixels) p = glm::unpackHalf4x16(glm::packHalf4x16(p));      // so that both work with the same numbers
        std::vector<uint64_t> halves;
        for (const glm::vec4& p : picture.pixels) halves.push_back(glm::packHalf4x16(p));
        GpuBuffer staging;
        GpuImage hdr;
        const LocalToneSettings settings = {.strength = 0.5f};
        const ExposureSettings metering = {.strength = 0.8f};
        ok = local_tone_resize(gpu, size, tone) && buffer_create_with_data(gpu, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, halves.data(), halves.size() * 8, staging) &&
             image_create(gpu, {.extent = size, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, hdr) &&
             gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
                 const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {size.width, size.height, 1}};
                 vkCmdCopyBufferToImage(cmd, staging.buffer, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                 image_barrier(cmd, hdr.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                               VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
             });
        CpuExposure eye;
        eye.frame(picture, metering, 0, true);
        CpuLocalTone want = local_tone_on_cpu(picture, eye.memory, settings, {.stops = 1, .automatic = true});
        // Twice in a row: the second frame must not see anything of the first.
        for (uint32_t frame = 0; ok && frame < 2; ++frame) {
            FloatImage got;
            exposure.fresh = true;
            ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                auto_exposure_draw(gpu, exposure, cmd, frame % kFramesInFlight, hdr, metering, 0.1f, true);
                local_tone_draw(tone, cmd, hdr, settings, {.stops = 1, .automatic = true, .eye = exposure_eye(exposure)});
            });
            ExposureMemory memory = {};
            ok = ok && buffer_read(gpu, exposure.memory, &memory, sizeof(memory));
            if (ok) expect(std::abs(memory.seen - eye.memory.seen) < 0.01f && std::abs(memory.low - eye.memory.low) < 0.01f, text("GPU, %ux%u: seen %.3f and %.3f, on the CPU %.3f and %.3f", size.width, size.height,
                           double(memory.seen), double(memory.low), double(eye.memory.seen), double(eye.memory.low)));
            ok = ok && hdr_read_back(gpu, tone.lines, VK_IMAGE_LAYOUT_GENERAL, got);
            // Not the lines themselves are compared, which may tilt where nothing hangs on it, but what pixels get.
            CpuImage lines({got.width, got.height});
            for (size_t i = 0; ok && i < lines.pixels.size(); ++i) lines.pixels[i] = {got.rgb[3 * i], got.rgb[3 * i + 1], 0, 0};
            std::vector<double> off;
            const double exposed = std::exp2(1 + double(eye.memory.stops));
            for (uint32_t y = 0; ok && y < size.height; ++y) {
                for (uint32_t x = 0; x < size.width; ++x) {
                    const glm::vec4 p = picture.pixels[size_t{y} * size.width + x];
                    const glm::dvec3 c = p.g >= 0 ? glm::dvec3(p) * exposed : glm::dvec3(0);      // one pixel is no number
                    off.push_back(stops_by_area(lines, c, x, y) - stops_by_area(want.lines, c, x, y));
                }
            }
            if (!ok) break;
            const Spread d = spread(off);
            expect(d.mean < 0.01 && d.of_99 < 0.05, text("GPU, %ux%u, frame %u: %.4f stops from the CPU, 99 of 100 pixels less than %.4f, all less than %.3f", size.width, size.height, frame, d.mean, d.of_99, d.most));
        }
        image_destroy(gpu, hdr);
        buffer_destroy(gpu, staging);
    }
    expect(ok, "the passes run");
    auto_exposure_destroy(gpu, exposure);
    local_tone_destroy(gpu, tone);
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
        by_the_sun();
        as_the_slow_version();
        close_to_the_whole();
        even_pictures_stay();
        even_light_is_left_alone();
        areas_come_closer();
        lamps_stay_lamps();
        brighter_stays_brighter();
        no_side_is_favoured();
        every_size_looks_alike();
        leaves_before_the_sky();
        knows_the_exposure_and_the_glow();
        broken_pixels_are_harmless();
        no_pumping();
        calm_beside_a_lantern();
        must_notice(660, "small differences follow the curve as well", areas_come_closer);
        must_notice(661, "large differences do not follow it", areas_come_closer);
        must_notice(662, "dark pictures are drawn towards grey", even_pictures_stay);
        must_notice(663, "the glow is not seen", knows_the_exposure_and_the_glow);
        must_notice(664, "read half a pixel off on the way up", no_side_is_favoured);
        must_notice(665, "the exposure is not seen", knows_the_exposure_and_the_glow);
        must_notice(666, "each pixel gets the stops of its block", leaves_before_the_sky);
        must_notice(667, "broken pixels are passed on", broken_pixels_are_harmless);
        must_notice(668, "areas do not wait for the exposure", no_pumping);
        must_notice(669, "bright pictures are drawn towards grey", even_pictures_stay);
        must_notice(670, "the nearest brightness, not between two", as_the_slow_version);
        must_notice(671, "lamps are drawn towards grey without an end", lamps_stay_lamps);
        expect(CpuImage::faults == 0, "no access outside a picture");
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
        on_gpu(gpu);
        vkDeviceWaitIdle(gpu.device);
        gpu_destroy(gpu);
        expect(validation_error_count() == 0, "validation has nothing to say");
    }
    std::printf(g_failures == 0 ? "tone by area ok\n" : "tone by area WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
