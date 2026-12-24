// The reference path tracer as a program. CPU only.
//   reference render  <scene.gltf> <pose> <out> [options]      writes <out>.pfm and <out>_variance.pfm
//   reference compare <picture.pfm> <reference>                the renderer's picture against <reference>.pfm,
//                                                              or against "white": nothing but the light of white.hdr,
//                                                              or "one": exactly 1, as in the renderer's furnace
//   reference exact   <name|all> <dir> [--precision <share>] [options]   scenes with a known answer, from <dir>
//   reference catch   <N> <scene.gltf> <pose> <reference> [options]      would the comparison notice mistake N?
//                                                              0: does a right picture pass? 270: an error of
//                                                              0.5 % in every region, up here and down there
//   reference verify  <scene.gltf> <pose> <reference> [options]          recompute some of its pixels in full
//   reference bias    <scene.gltf> <pose> <reference> [options]          smallest bias found, by trying,
//                                                              and the smallest error of every region
//   reference mistakes                                         what the numbers mean
//   reference png     <out.png> <a.pfm> [<b.pfm> ...]          pictures side by side to look at, cut off at 1
// Options:
//   --samples <n>      per pixel or probe (default 256)
//   --size <W>x<H>     default 128x128
//   --bounces <n>      default 0: no limit
//   --allowance <share>, --region-allowance <share>   relative difference not held against the whole picture (0.0001),
//                      and against one of its 8 x 8 regions (the same if not given)
//   --must-find <share>   a picture so noisy that a bias of this size could hide in it is refused (0.005)
//   --light sun+sky | sky | dark | white      default sun+sky (the renderer's); white: uniform light of 1
//   --sun-size <degrees>   across; 0, a point, is never found through glass or water
//   --multi-scatter none | kulla-conty | turquin | renderer
//   --mistake <n>      make this one on purpose
//   --uniform          choose directions evenly
//   --seed <n>  --threads <n>
//
// Exit codes: 0 right, 1 wrong or unreadable, 2 bad command line.
#include "base/image_io.h"
#include "base/platform.h"
#include "base/reference/compare.h"
#include "base/reference/exact.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace ref;

namespace {

// The light of white.hdr: stb_image adds half a step to every .hdr mantissa,
// so the renderer reads the 1 in it as 1 + 1/256.
constexpr double kWhite = 257.0 / 256.0;

// A mistake that is made in the finished picture, not while tracing: small, everywhere, and nothing on average.
constexpr uint32_t kUnevenMistake = 270;
constexpr double kUnevenShare = 0.005;
constexpr const char* kUnevenName = "0.5 % in every region, up here and down there";

struct Arguments {
    CompareRules rules;
    bool region_allowance_given = false;
    std::vector<std::string> plain;
    Settings settings;
    View view;
    uint64_t samples = 256;
    double precision = 0.0;
};

template <typename T>
bool number(const std::string& text, T& out)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc() && end == text.data() + text.size() && !text.empty();
}

bool parse(int argc, char** argv, Arguments& a)
{
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (!arg.starts_with("--")) {
            a.plain.push_back(arg);
            continue;
        }
        if (arg == "--uniform") {
            a.settings.uniform_directions = true;
            continue;
        }
        if (++i == argc) return false;
        const std::string value = argv[i];
        bool ok = true;
        if (arg == "--samples") {
            ok = number(value, a.samples) && a.samples > 0;
        } else if (arg == "--size") {
            const size_t x = value.find('x');
            ok = x != std::string::npos && number(value.substr(0, x), a.view.width) && number(value.substr(x + 1), a.view.height) &&
                 a.view.width > 0 && a.view.height > 0 && a.view.width <= 4096 && a.view.height <= 4096;
        } else if (arg == "--allowance") {
            ok = number(value, a.rules.allowance) && a.rules.allowance >= 0.0;
            if (!a.region_allowance_given) a.rules.region_allowance = a.rules.allowance;
        } else if (arg == "--region-allowance") {
            ok = number(value, a.rules.region_allowance) && a.rules.region_allowance >= 0.0;
            a.region_allowance_given = true;
        } else if (arg == "--must-find") {
            ok = number(value, a.rules.must_find) && a.rules.must_find > 0.0;
        } else if (arg == "--bounces") {
            ok = number(value, a.settings.bounces);
        } else if (arg == "--light") {
            if (value == "sky" || value == "dark" || value == "white") a.settings.sun_light = dvec3(0.0);
            if (value == "dark" || value == "white") a.settings.surroundings = {true, dvec3(value == "white" ? kWhite : 0.0)};
            ok = value == "sun+sky" || value == "sky" || value == "dark" || value == "white";
        } else if (arg == "--sun-size") {
            ok = number(value, a.settings.sun_size) && a.settings.sun_size >= 0.0 && a.settings.sun_size <= 90.0;
        } else if (arg == "--multi-scatter") {
            a.settings.material.multi_scatter = value == "kulla-conty" ? MultiScatter::KullaConty
                                                : value == "turquin"   ? MultiScatter::Turquin
                                                : value == "renderer"  ? MultiScatter::Renderer
                                                                       : MultiScatter::None;
            ok = value == "none" || value == "kulla-conty" || value == "turquin" || value == "renderer";
        } else if (arg == "--seed") {
            ok = number(value, a.settings.seed);
        } else if (arg == "--threads") {
            ok = number(value, a.settings.threads) && a.settings.threads > 0;
        } else if (arg == "--mistake") {
            uint32_t n = 0;
            ok = number(value, n) && n < uint32_t(Mistake::Count);
            a.settings.mistake = Mistake(ok ? n : 0);
        } else if (arg == "--precision") {
            ok = number(value, a.precision) && a.precision > 0.0;
        } else {
            ok = false;
        }
        if (!ok) return false;
    }
    return !a.plain.empty();
}

bool load(const std::string& file, Scene& scene)
{
    if (scene_from_file(path_from_text(file), scene)) return true;
    std::printf("cannot read the scene %s\n", file.c_str());
    return false;
}

int run_render(const Arguments& a)
{
    Scene scene;
    if (!load(a.plain[1], scene)) return 1;
    const auto start = std::chrono::steady_clock::now();
    const Picture picture = trace_picture(scene, a.settings, a.view, a.samples);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("%ux%u, %llu samples per pixel: %.1f s, %.2f million paths per second\n", a.view.width, a.view.height,
                static_cast<unsigned long long>(a.samples), seconds, 1e-6 * double(a.samples) * a.view.width * a.view.height / seconds);
    return reference_write(path_from_text(a.plain[3]), to_reference(picture)) ? 0 : 1;
}

int run_compare(const Arguments& a)
{
    FloatImage picture;
    Reference reference;
    if (!read_pfm(path_from_text(a.plain[1]), picture)) return 1;
    if (a.plain[2] == "white" || a.plain[2] == "one") {
        reference.mean = reference.variance = picture;
        std::fill(reference.mean.rgb.begin(), reference.mean.rgb.end(), a.plain[2] == "one" ? 1.0f : float(kWhite));
        std::fill(reference.variance.rgb.begin(), reference.variance.rgb.end(), 0.0f);
    } else if (!reference_read(path_from_text(a.plain[2]), reference)) {
        return 1;
    }
    const Comparison c = compare(picture, reference, a.rules);
    print(c);
    return c.same ? 0 : 1;
}

// book-begin: exact
int run_exact(const Arguments& a)
{
    bool all_right = true;
    for (const std::string& name : kExactScenes) {
        if (a.plain[1] != "all" && a.plain[1] != name) continue;
        ExactScene exact;
        Scene scene;
        if (!exact_scene(name, exact) || !load(a.plain[2] + "/" + exact.file + ".gltf", scene)) return 1;
        exact.settings.seed = a.settings.seed;
        exact.settings.threads = a.settings.threads;
        exact.settings.uniform_directions = a.settings.uniform_directions;
        exact.settings.mistake = a.settings.mistake;

        const double limit = limit_for(uint32_t(exact.probes.size()) * 3);
        double worst_z = 0.0, worst_error = 0.0, worst_difference = 0.0, sum = 0.0;
        int count = 0;
        for (const Probe& p : exact.probes) {
            const Estimate e = trace_ray(scene, exact.settings, p.origin, p.direction, a.samples);
            for (int c = 0; c < 3; ++c) {
                const double error = std::sqrt(e.variance[c] / double(a.samples));
                const double difference = e.mean[c] - p.expected[c];
                const double beyond = std::max(std::abs(difference) - p.slack * p.expected[c] - 1e-9, 0.0);
                const double z = beyond == 0.0 ? 0.0 : beyond / std::max(error, 1e-12);
                const double relative = p.expected[c] > 0.0 ? difference / p.expected[c] : 0.0;
                const double relative_error = p.expected[c] > 0.0 ? error / p.expected[c] : 0.0;
                std::printf("  %-26s %c  exact %.6f  traced %.6f  %+.4f %%  standard error %.4f %%  z %.1f%s\n", p.name.c_str(), "rgb"[c],
                            p.expected[c], e.mean[c], 100.0 * relative, 100.0 * relative_error, z, z > limit ? "  WRONG" : "");
                worst_z = std::max(worst_z, z);
                worst_error = std::max(worst_error, relative_error);
                worst_difference = std::max(worst_difference, std::abs(relative));
                sum += relative;
                ++count;
            }
        }
        // Too few samples would make every answer "right".
        const bool precise = a.precision == 0.0 || worst_error <= a.precision;
        const bool right = worst_z <= limit && precise && count > 0;
        std::printf("%s: %s: largest difference %.4f %%, mean %+.4f %%, largest standard error %.4f %%%s, largest z %.2f of %.2f\n",
                    name.c_str(), right ? "right" : "WRONG", 100.0 * worst_difference, 100.0 * sum / std::max(count, 1), 100.0 * worst_error,
                    precise ? "" : " (not precise enough)", worst_z, limit);
        all_right = all_right && right;
    }
    return all_right ? 0 : 1;
}
// book-end: exact

int run_catch(const Arguments& a)
{
    uint32_t number_of_mistake = 0;
    Scene scene;
    Reference reference;
    if (!number(a.plain[1], number_of_mistake) || (number_of_mistake >= uint32_t(Mistake::Count) && number_of_mistake != kUnevenMistake)) {
        std::printf("no mistake number %s\n", a.plain[1].c_str());
        return 2;
    }
    if (!load(a.plain[2], scene) || !reference_read(path_from_text(a.plain[4]), reference)) return 1;
    Settings settings = a.settings;
    const bool uneven = number_of_mistake == kUnevenMistake;
    settings.mistake = uneven ? Mistake::None : Mistake(number_of_mistake);
    settings.seed += 1000;   // not the random numbers the reference was made with
    View view = a.view;
    view.width = reference.mean.width;
    view.height = reference.mean.height;
    const FloatImage image = to_image(trace_picture(scene, settings, view, a.samples));
    const Comparison c = compare(uneven ? wrong_in_every_region(image, kUnevenShare) : image, reference, a.rules);
    print(c);
    if (number_of_mistake == 0) {
        std::printf("a right picture %s\n", c.same ? "passes" : "is REFUSED");
        return c.same ? 0 : 1;
    }
    std::printf("mistake %u (%s) is %s\n", number_of_mistake, uneven ? kUnevenName : mistake_name(settings.mistake), c.differs ? "caught" : "NOT NOTICED");
    return c.differs ? 0 : 1;
}

// The stored files belong to this scene, these settings and this program:
// the same random numbers must give the same pixels.
int run_verify(const Arguments& a)
{
    Scene scene;
    Reference reference;
    if (!load(a.plain[1], scene) || !reference_read(path_from_text(a.plain[3]), reference)) return 1;
    View view = a.view;
    view.width = reference.mean.width;
    view.height = reference.mean.height;
    constexpr int kPixels = 12;
    bool same = true;
    for (int i = 0; i < kPixels; ++i) {
        const dvec2 spread = {0.5 + i * 0.7548776662, 0.5 + i * 0.5698402910};
        const uint32_t x = uint32_t(glm::fract(spread.x) * view.width), y = uint32_t(glm::fract(spread.y) * view.height);
        const Estimate e = trace_pixel(scene, a.settings, view, x, y, a.samples);
        for (int c = 0; c < 3; ++c) {
            const size_t at = (size_t{y} * view.width + x) * 3 + size_t(c);
            const double stored = reference.mean.rgb[at], error = std::sqrt(e.variance[c] / double(a.samples));
            // Another compiler rounds differently, which sends a few of the
            // paths elsewhere: a small part of the noise, never all of it.
            if (std::abs(e.mean[c] - stored) > 0.2 * error + 1e-6 * stored) {
                std::printf("pixel %u, %u: stored %.7f, computed %.7f\n", x, y, stored, e.mean[c]);
                same = false;
            }
        }
    }
    std::printf("the stored reference %s\n", same ? "is reproduced" : "is NOT what this program computes");
    return same ? 0 : 1;
}

int run_bias(const Arguments& a)
{
    Scene scene;
    Reference reference;
    if (!load(a.plain[1], scene) || !reference_read(path_from_text(a.plain[3]), reference)) return 1;
    View view = a.view;
    view.width = reference.mean.width;
    view.height = reference.mean.height;
    constexpr int kTries = 40;
    constexpr double kShares[] = {0.0, 0.25, 0.5, 0.75, 1.0, 1.25};
    struct Found {
        int bias = 0, uneven = 0, stands_out = 0;
    } found[std::size(kShares)];
    double detectable = 0.0, detectable_uneven = 0.0;
    for (int t = 0; t < kTries; ++t) {
        Settings settings = a.settings;
        settings.seed = a.settings.seed + 2000 + uint64_t(t);
        const FloatImage image = to_image(trace_picture(scene, settings, view, a.samples));
        if (t == 0) {
            const Comparison c = compare(image, reference, a.rules);
            detectable = c.detectable;
            detectable_uneven = c.detectable_uneven;
        }
        for (size_t s = 0; s < std::size(kShares); ++s) {
            FloatImage biased = image;
            for (float& v : biased.rgb) v = float(v * (1.0 + kShares[s] * detectable));
            found[s].bias += compare(biased, reference, a.rules).differs;
            const Comparison c = compare(wrong_in_every_region(image, kShares[s] * detectable_uneven), reference, a.rules);
            found[s].uneven += c.differs;
            found[s].stands_out += c.worst > c.limit;
        }
    }
    std::printf("%llu samples per pixel; predicted: nine times in ten a bias of %.3f %% is found,\n"
                "and an error of %.3f %% in every region, up here and down there\n",
                static_cast<unsigned long long>(a.samples), 100.0 * detectable, 100.0 * detectable_uneven);
    for (size_t s = 0; s < std::size(kShares); ++s) {
        std::printf("  bias %.3f %%: noticed in %d of %d pictures;  every region %.3f %%: in %d, by the worst region alone in %d\n",
                    100.0 * kShares[s] * detectable, found[s].bias, kTries, 100.0 * kShares[s] * detectable_uneven, found[s].uneven, found[s].stands_out);
    }
    return 0;
}

int run_png(const Arguments& a)
{
    std::vector<FloatImage> images(a.plain.size() - 2);
    uint32_t width = 0;
    for (size_t i = 0; i < images.size(); ++i) {
        if (!read_pfm(path_from_text(a.plain[i + 2]), images[i])) return 1;
        width += images[i].width;
        if (images[i].height != images[0].height) {
            std::printf("the pictures differ in height\n");
            return 1;
        }
    }
    std::vector<uint8_t> rgba;
    for (uint32_t y = 0; y < images[0].height; ++y) {
        for (const FloatImage& image : images) {
            for (size_t i = size_t{y} * image.width * 3; i < (size_t{y} + 1) * image.width * 3; ++i) {
                const double v = image.rgb[i] > 0.0f ? std::min(double(image.rgb[i]), 1.0) : 0.0;   // NaN too
                rgba.push_back(uint8_t(255.0 * (v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055) + 0.5));
                if (i % 3 == 2) rgba.push_back(255);
            }
        }
    }
    return write_png(path_from_text(a.plain[1]), width, images[0].height, rgba.data()) ? 0 : 1;
}

}   // namespace

int main(int argc, char** argv)
{
    Arguments a;
    const bool parsed = parse(argc, argv, a);
    const auto wants = [&](const char* command, size_t words, size_t pose) {
        return parsed && a.plain[0] == command && a.plain.size() == words && (pose == 0 || parse_view(a.plain[pose], a.view));
    };
    if (wants("render", 4, 2)) return run_render(a);
    if (wants("compare", 3, 0)) return run_compare(a);
    if (wants("exact", 3, 0)) return run_exact(a);
    if (wants("catch", 5, 3)) return run_catch(a);
    if (wants("mistakes", 1, 0)) {
        for (uint32_t i = 0; i < uint32_t(Mistake::Count); ++i) std::printf("%2u %s\n", i, mistake_name(Mistake(i)));
        std::printf("%u %s\n", kUnevenMistake, kUnevenName);
        return 0;
    }
    if (wants("verify", 4, 2)) return run_verify(a);
    if (wants("bias", 4, 2)) return run_bias(a);
    if (parsed && a.plain[0] == "png" && a.plain.size() >= 3) return run_png(a);
    std::printf("usage: reference render|compare|exact|catch|verify|bias|mistakes|png ... (see the top of reference_tool.cpp)\n");
    return 2;
}
