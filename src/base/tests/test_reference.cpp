// Unit tests of the reference path tracer's parts: material, sampling, the
// tree, the camera, the comparison, PFM files. No GPU. Whole scenes with
// known answers are checked by `reference exact`.
#include "base/camera.h"
#include "base/pfm.h"
#include "base/reference/compare.h"
#include "base/reference/exact.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <random>

using namespace ref;

static int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

static std::mt19937_64 g_random(7);
static double uniform()
{
    return std::uniform_real_distribution<double>(0.0, 1.0)(g_random);
}

static dvec3 on_sphere()
{
    const double z = 2.0 * uniform() - 1.0, phi = 2.0 * kPi * uniform(), r = std::sqrt(1.0 - z * z);
    return {r * std::cos(phi), r * std::sin(phi), z};
}

static dvec3 above(dvec3 n)
{
    const dvec3 d = on_sphere();
    return glm::dot(d, n) < 0.0 ? -d : d;
}

static bool relative(dvec3 a, dvec3 b, double tolerance)
{
    const dvec3 d = glm::abs(a - b), limit = tolerance * glm::max(glm::abs(b), dvec3(1e-12));
    return d.x <= limit.x && d.y <= limit.y && d.z <= limit.z;
}

// Integral over the hemisphere around +z of f(l), on a regular grid.
template <typename F>
static dvec3 over_hemisphere(int rings, int spokes, F f)
{
    dvec3 sum(0.0);
    for (int i = 0; i < rings; ++i) {
        const double z = (i + 0.5) / rings, r = std::sqrt(1.0 - z * z);
        for (int k = 0; k < spokes; ++k) {
            const double phi = 2.0 * kPi * (k + 0.5) / spokes;
            sum += f(dvec3(r * std::cos(phi), r * std::sin(phi), z));
        }
    }
    return sum * (2.0 * kPi / (double(rings) * spokes));
}

static void test_material()
{
    // Two spellings of one formula.
    for (int i = 0; i < 20000; ++i) {
        const dvec3 n = on_sphere(), v = above(n), l = above(n);
        const Surface s = {{uniform(), uniform(), uniform()}, uniform() < 0.3 ? 1.0 : uniform(), uniform(), n};
        const dvec3 a = brdf(s, v, l, {}), b = brdf_by_angles({s.base, s.metallic, s.roughness}, glm::dot(n, v), glm::dot(n, l), glm::dot(v, l));
        if (!relative(a, b, 1e-6)) {
            CHECK(!"brdf and brdf_by_angles agree");
            break;
        }
        const MaterialRules corrected = {.multi_scatter = MultiScatter::KullaConty};
        if (!relative(brdf(s, v, l, corrected), brdf(s, l, v, corrected), 1e-9)) {
            CHECK(!"light may be sent the other way round");
            break;
        }
    }
    const dvec3 n = {0, 0, 1};
    CHECK(brdf({dvec3(1.0), 0.0, 0.5, n}, {0, 0, 1}, {0, 0.6, -0.8}, {}) == dvec3(0.0));
    CHECK(brdf({dvec3(1.0), 0.0, 0.5, n}, {0, 0.6, -0.8}, {0, 0, 1}, {}) == dvec3(0.0));

    // A white metal in uniform light: corrected, it loses nothing.
    for (double roughness : {0.3, 0.6, 1.0}) {
        for (double nv : {1.0, 0.7, 0.3}) {
            const Surface s = {dvec3(1.0), 1.0, roughness, n};
            const dvec3 v = {std::sqrt(1.0 - nv * nv), 0.0, nv};
            const auto returned = [&](MultiScatter m) {
                return over_hemisphere(1000, 400, [&](dvec3 l) { return brdf(s, v, l, {.multi_scatter = m}) * l.z; }).x;
            };
            const double plain = returned(MultiScatter::None);
            CHECK(std::abs(plain - single_scatter_albedo(nv, roughness * roughness)) < 2e-3);
            CHECK(std::abs(plain - uniform_albedo({dvec3(1.0), 1.0, roughness}, nv).x) < 6e-4);
            CHECK(std::abs(returned(MultiScatter::KullaConty) - 1.0) < 3e-3);
            CHECK(std::abs(returned(MultiScatter::Turquin) - 1.0) < 3e-3);
            // The coloured case, spelled in two ways.
            const dvec3 gold = {0.9, 0.6, 0.3};
            CHECK(relative(over_hemisphere(200, 100, [&](dvec3 l) {
                               return brdf_by_angles({gold, 1.0, roughness, false, true}, nv, l.z, glm::dot(v, l)) * l.z;
                           }),
                           over_hemisphere(200, 100, [&](dvec3 l) {
                               return brdf({gold, 1.0, roughness, n}, v, l, {.multi_scatter = MultiScatter::KullaConty}) * l.z;
                           }), 1e-3));
            std::printf("white metal, roughness %.1f, cosine %.1f: returns %.4f in one scattering\n", roughness, nv, plain);
        }
    }
}

// Sampling: whatever is added up with it must come out as on a regular grid.
static void test_sampling()
{
    const dvec3 n = {0, 0, 1};
    const auto something = [](dvec3 l) { return dvec3(1.0, l.x * l.x + 0.3 * l.y, l.z); };
    struct Case {
        Surface s;
        MaterialRules rules;
        double nv;
    };
    const Case cases[] = {{{dvec3(1.0), 1.0, 0.5, n}, {}, 0.8},  {{dvec3(1.0), 1.0, 1.0, n}, {}, 0.2}, {{dvec3(0.5), 0.0, 0.4, n}, {}, 0.6},
                          {{dvec3(0.5), 0.0, 1.0, n}, {.lambert = true}, 0.4}, {{dvec3(1.0), 1.0, 0.7, n}, {.multi_scatter = MultiScatter::KullaConty}, 0.5}};
    for (const Case& c : cases) {
        const dvec3 v = {std::sqrt(1.0 - c.nv * c.nv), 0.0, c.nv};
        const dvec3 grid = over_hemisphere(1000, 400, [&](dvec3 l) { return brdf(c.s, v, l, c.rules) * something(l) * l.z; });
        constexpr int kSamples = 400000;
        dvec3 sum(0.0), squares(0.0);
        for (int i = 0; i < kSamples; ++i) {
            dvec3 l;
            const dvec3 u = {uniform(), uniform(), uniform()};
            if (!sample_direction(c.s, v, u, c.rules, l)) continue;
            const dvec3 x = brdf(c.s, v, l, c.rules) * something(l) * (l.z / sample_density(c.s, v, l, c.rules));
            sum += x;
            squares += x * x;
        }
        const dvec3 mean = sum / double(kSamples), error = glm::sqrt((squares / double(kSamples) - mean * mean) / double(kSamples));
        for (int k = 0; k < 3; ++k) CHECK(std::abs(mean[k] - grid[k]) < 4.5 * error[k] + 3e-4 * std::abs(grid[k]) + 1e-5);
        CHECK(error.x < 5e-3 * grid.x);
    }
}

static void test_exact()
{
    // Two unit squares facing each other at distance 1 (any heat transfer handbook).
    const double known = 2.0 / kPi * (std::log(std::sqrt(4.0 / 3.0)) + 2.0 * std::sqrt(2.0) * std::atan(1.0 / std::sqrt(2.0)) - kPi / 2.0);
    CHECK(std::abs(facing_squares_form_factor(12) - known) < 1e-9);
    CHECK(std::abs(known - 0.1998) < 1e-4);

    FacingSquares s = {.lower = {{0.8, 0.5, 0.3}, 0.0, 1.0}, .upper = {{0.6, 0.9, 0.8}, 0.0, 0.8}, .lower_glow = {0.1, 0.2, 0.4}, .upper_glow = {1.0, 0.5, 0.2}};
    const dvec3 v = glm::normalize(dvec3(0.5, 0.3, 0.8));
    s.points = 7;
    const dvec3 coarse = lower_square_light(s, {{{0.4, 0.4}, v}})[0];
    s.points = 10;
    const dvec3 fine = lower_square_light(s, {{{0.4, 0.4}, v}})[0];
    std::printf("facing squares: %.7f with 49 points, %.7f with 100\n", coarse.x, fine.x);
    CHECK(relative(coarse, fine, 1e-5));

    // Closed and grey without angles: the series 1 + rho + rho^2 + ... And
    // the solver for materials with angles must give the same there.
    CHECK(relative(inside_sphere_light({dvec3(0.5), 0.0, 1.0, true}, dvec3(1.0), 0.3), dvec3(2.0), 1e-12));
    CHECK(inside_sphere_light({dvec3(0.5), 0.0, 1.0}, dvec3(1.0), 1.0).x > 1.8);
    CHECK(relative(uniform_albedo({dvec3(1.0), 0.0, 0.0}, 0.7), dvec3(1.0), 2e-4));   // smooth and white
}

static void test_tree(const std::filesystem::path& dir)
{
    for (const char* name : {"sheet.gltf", "panel.gltf", "sphere.gltf"}) {
        Scene scene;
        CHECK(scene_from_file(dir / name, scene));
        if (scene.triangles.empty()) continue;
        int hits = 0;
        for (int i = 0; i < 6000; ++i) {
            const dvec3 from = dvec3(uniform(), uniform(), uniform()) * 4.0 - dvec3(2.0, 1.0, 2.0);
            // Some along an axis, where the boxes' arithmetic meets infinity.
            const dvec3 d = i % 10 == 0 ? dvec3(i % 3 == 0, i % 3 == 1, i % 3 == 2) : on_sphere();
            const bool backs = i % 2 == 0;
            const Hit fast = closest_hit(scene, from, d, backs, {}), slow = closest_hit_slow(scene, from, d, backs, {});
            if (fast.t != slow.t || (fast.triangle == kNothing) != (slow.triangle == kNothing)) {
                CHECK(!"the tree finds what is there");
                break;
            }
            if (backs) CHECK((light_through(scene, from, d, {}) == dvec3(0.0)) == (slow.triangle != kNothing));
            hits += slow.triangle != kNothing;
        }
        CHECK(hits > 600);
    }
}

static void test_camera()
{
    View view;
    CHECK(parse_view("0.5,1.25,-2,33,-20", view));
    CHECK(!parse_view("0.5,1.25", view));
    view.width = 200;
    view.height = 100;
    CameraPose pose = {.position = {0.5f, 1.25f, -2.0f}, .yaw = 33.0f, .pitch = -20.0f};
    const glm::mat4 to_clip = camera_projection(pose.fov_y, 2.0f) * camera_view(pose);
    for (dvec2 pixel : {dvec2(0, 0), dvec2(200, 0), dvec2(50, 80), dvec2(100, 50)}) {
        const dvec3 p = view.position + 3.0 * view_direction(view, pixel);
        const glm::vec4 clip = to_clip * glm::vec4(glm::vec3(p), 1.0f);
        CHECK(std::abs((clip.x / clip.w * 0.5 + 0.5) * 200.0 - pixel.x) < 1e-3);
        CHECK(std::abs((clip.y / clip.w * 0.5 + 0.5) * 100.0 - pixel.y) < 1e-3);
    }
}

static void test_threads(const std::filesystem::path& dir)
{
    Scene scene;
    CHECK(scene_from_file(dir / "corner.gltf", scene));
    View view;
    CHECK(parse_view("3.3,2,0.4,74,-22", view));
    view.width = view.height = 16;
    Settings one, many;
    one.threads = 1;
    const FloatImage a = to_image(trace_picture(scene, one, view, 8)), b = to_image(trace_picture(scene, many, view, 8));
    CHECK(a.rgb == b.rgb);
    CHECK(a.rgb[3 * 100] == float(trace_pixel(scene, one, view, 4, 6, 8).mean.x));
}

static void test_compare()
{
    CHECK(std::abs(limit_for(1) - 3.0) < 1e-9);
    CHECK(limit_for(195) > 4.0 && limit_for(195) < 4.6);

    // Made-up noise: 10 % per pixel in the picture, 1 % in the reference.
    std::normal_distribution<double> normal;
    Reference reference = {{128, 128, {}}, {128, 128, {}}};
    FloatImage picture = {128, 128, {}};
    for (int i = 0; i < 128 * 128 * 3; ++i) {
        const double value = 0.2 + 0.1 * (i / 3 % 128) / 128.0;
        reference.mean.rgb.push_back(float(value * (1.0 + 0.01 * normal(g_random))));
        reference.variance.rgb.push_back(float(value * value * 1e-4));
        picture.rgb.push_back(float(value * (1.0 + 0.1 * normal(g_random))));
    }
    const Comparison right = compare(picture, reference);
    CHECK(right.same && right.error.empty() && right.regions.size() == 192);
    CHECK(std::abs(right.whole[0].error / right.whole[0].reference / (0.1005 / 128.0) - 1.0) < 0.05);

    FloatImage brighter = picture;
    for (float& v : brighter.rgb) v *= float(1.0 + 1.5 * right.detectable);
    CHECK(!compare(brighter, reference).same);
    FloatImage one_region = picture;   // 16 x 16 pixels, 5 % too bright
    for (int y = 32; y < 48; ++y) {
        for (int x = 48; x < 64; ++x) one_region.rgb[size_t(y * 128 + x) * 3 + 1] *= 1.05f;
    }
    const Comparison local = compare(one_region, reference);
    CHECK(!local.same);
    CHECK(std::abs(local.regions[(2 * 8 + 3) * 3 + 1].z) > local.limit);

    // A region lit by rare bright paths, of which the picture met none: it is
    // evenly 0.5 % too dark, without any noise of its own. The reference
    // knows the noise there is as large as elsewhere (10 % per pixel).
    FloatImage lucky = picture;
    Reference rare = reference;
    for (int y = 32; y < 48; ++y) {
        for (int x = 48; x < 64; ++x) {
            for (int k = 0; k < 3; ++k) {
                rare.mean.rgb[size_t(y * 128 + x) * 3 + size_t(k)] = 0.25f;
                lucky.rgb[size_t(y * 128 + x) * 3 + size_t(k)] = 0.24875f;
            }
        }
    }
    CHECK(compare(lucky, rare).same);
    for (float& v : rare.variance.rgb) v = 0.0f;   // a reference without noise: then it is a real difference
    CHECK(!compare(lucky, rare).same);

    // An almost black region, where one pixel has met a rare path: many
    // standard errors, but nothing that any eye or screen could show. A
    // difference that could be seen is still one.
    FloatImage speck = picture;
    Reference night = reference;
    for (int y = 32; y < 48; ++y) {
        for (int x = 48; x < 64; ++x) {
            for (int k = 0; k < 3; ++k) {
                const size_t at = size_t(y * 128 + x) * 3 + size_t(k);
                night.mean.rgb[at] = 1e-6f;
                night.variance.rgb[at] = 1e-18f;
                speck.rgb[at] = 5e-6f;
            }
        }
    }
    CHECK(compare(speck, night).same);
    for (int y = 32; y < 48; ++y) {
        for (int x = 48; x < 64; ++x) speck.rgb[size_t(y * 128 + x) * 3] = 5e-4f;
    }
    CHECK(compare(speck, night).differs);

    // 1 % too bright under noise of 50 % per pixel: no difference stands out,
    // and yet the picture must not count as right.
    const auto noisy = [&] { return uniform() < 0.5 ? 0.5 : 1.5; };
    FloatImage hidden = picture;
    for (float& v : hidden.rgb) v *= float(1.01 * noisy());
    CHECK(!compare(hidden, reference).same && !compare(hidden, reference).differs);
    // Noise in one colour is enough for that.
    FloatImage one_colour = picture;
    for (size_t i = 0; i < one_colour.rgb.size(); i += 3) one_colour.rgb[i] *= float(noisy());
    CHECK(!compare(one_colour, reference).same);

    // Some differences are known: textures are read with limited precision.
    // That excuses a region, not the picture as a whole.
    const CompareRules known = {.region_allowance = 0.0025};
    FloatImage tinted = picture, darker = picture;
    for (int y = 32; y < 48; ++y) {
        for (int x = 48; x < 64; ++x) tinted.rgb[size_t(y * 128 + x) * 3 + 1] *= 1.002f;
    }
    for (float& v : darker.rgb) v *= 0.998f;
    const Reference exact = {picture, {128, 128, std::vector<float>(picture.rgb.size(), 1e-8f)}};
    CHECK(compare(tinted, exact).differs && compare(tinted, exact, known).same);
    CHECK(compare(darker, exact, known).differs);
    CHECK(compare(darker, exact, {.allowance = 0.0025, .region_allowance = 0.0025}).same);

    // Noise so strong that nothing could be found proves nothing.
    FloatImage wild = picture;
    for (float& v : wild.rgb) v *= float(std::exp(8.0 * normal(g_random)));
    CHECK(!compare(wild, reference).same && compare(wild, reference).too_noisy);

    FloatImage broken = picture;
    broken.rgb[1000] = std::numeric_limits<float>::quiet_NaN();
    CHECK(!compare(broken, reference).same && compare(broken, reference).broken_pixels == 1);
    broken.rgb[1000] = -0.1f;
    CHECK(!compare(broken, reference).same);
    FloatImage smaller = {64, 128, std::vector<float>(64 * 128 * 3)};
    CHECK(!compare(smaller, reference).same && !compare(smaller, reference).error.empty());
    CHECK(!compare(FloatImage{}, Reference{}).same);
}

// A made-up picture and its reference, 96 x 96: the noise of a pixel is the same
// in all three colours, as that of white light is.
static FloatImage noisy_picture(std::mt19937_64& random, Reference& reference, double noise)
{
    std::normal_distribution<double> normal;
    reference = {{96, 96, {}}, {96, 96, {}}};
    FloatImage picture = {96, 96, {}};
    for (int i = 0; i < 96 * 96; ++i) {
        const double light = 0.2 + 0.1 * (i % 96) / 96.0, in_picture = 1.0 + noise * normal(random), in_reference = 1.0 + 0.1 * noise * normal(random);
        for (double colour : {1.0, 0.8, 0.5}) {
            picture.rgb.push_back(float(light * colour * in_picture));
            reference.mean.rgb.push_back(float(light * colour * in_reference));
            reference.variance.rgb.push_back(float(std::pow(light * colour * 0.1 * noise, 2.0)));
        }
    }
    return picture;
}

static void test_compare_spread()
{
    // The mean of 144 pixels with 4 % of noise is known to 0.33 %.
    constexpr double kNoise = 0.04, kError = 0.005;
    std::mt19937_64 random(11);
    Reference reference;
    int alarms = 0, found = 0, stands_out = 0;
    double highest = 0.0, sum = 0.0, squares = 0.0;
    constexpr int kPictures = 1000;
    for (int i = 0; i < kPictures; ++i) {
        const FloatImage right = noisy_picture(random, reference, kNoise);
        const Comparison c = compare(right, reference), wrong = compare(wrong_in_every_region(right, kError), reference);
        alarms += c.differs;
        found += wrong.differs;
        stands_out += wrong.worst > wrong.limit;
        highest = std::max(highest, c.spread_z);
        sum += c.spread_z;
        squares += c.spread_z * c.spread_z;
    }
    std::printf("%d pictures: %d right ones refused; an error of 0.5 %% in every region found in %d, by its worst region in %d\n", kPictures, alarms, found, stands_out);
    std::printf("spread of right pictures: z %.2f on average, largest %.2f\n", sum / kPictures, highest);
    CHECK(alarms <= 10);                // 1 in 370 is expected; 11 or more would happen once in 3000 tries
    CHECK(found >= kPictures * 9 / 10);
    CHECK(stands_out <= kPictures / 2);

    // What the comparison promises to find, it finds nine times in ten.
    const double promised = compare(noisy_picture(random, reference, kNoise), reference).detectable_uneven;
    CHECK(promised > 0.003 && promised < 0.005);
    int kept = 0;
    for (int i = 0; i < 200; ++i) kept += compare(wrong_in_every_region(noisy_picture(random, reference, kNoise), promised), reference).differs;
    std::printf("an error of %.2f %% in every region, up here and down there: promised nine times in ten, found in %d of 200\n", 100.0 * promised, kept);
    CHECK(kept >= 165 && kept <= 195);

    // An allowance for regions covers this, too.
    const FloatImage wrong = wrong_in_every_region(noisy_picture(random, reference, kNoise), kError);
    CHECK(compare(wrong, reference).differs && !compare(wrong, reference, {.region_allowance = kError}).differs);
}

static void test_pfm(const std::filesystem::path& out)
{
    std::filesystem::create_directories(out);
    const FloatImage image = {3, 2, {0, 1, 2, 3, 4, 5, 6, 7, 1e9f, 9, 10, 11, 12, 13, 14, 15, 16, 1e-9f}};
    FloatImage back;
    CHECK(write_pfm(out / "a.pfm", image) && read_pfm(out / "a.pfm", back));
    CHECK(back.width == 3 && back.height == 2 && back.rgb == image.rgb);

    std::ifstream in(out / "a.pfm", std::ios::binary);
    const std::string good((std::istreambuf_iterator<char>(in)), {});
    const auto reads = [&](const std::string& bytes) {
        std::ofstream(out / "b.pfm", std::ios::binary) << bytes;
        return read_pfm(out / "b.pfm", back);
    };
    CHECK(good.starts_with("PF\n3 2\n-1.0\n"));
    CHECK(reads(good));
    const std::string pixels = good.substr(good.size() - 72);
    // The first number of the file belongs to the bottom row.
    CHECK(std::equal(pixels.begin(), pixels.begin() + 4, reinterpret_cast<const char*>(&image.rgb[9])));
    CHECK(!reads(good.substr(0, good.size() - 1)));
    CHECK(!reads(good + "x"));
    CHECK(!reads(""));
    CHECK(!reads("PF\n"));
    CHECK(!reads("Pf\n3 2\n-1.0\n" + pixels));
    CHECK(!reads("PF\n4294967295 4294967295\n-1.0\n" + pixels));
    CHECK(!reads("PF\n-3 2\n-1.0\n" + pixels));
    CHECK(!reads("PF\n3 2\n0\n" + pixels));
    std::string other = pixels;   // the other order of bytes
    for (size_t i = 0; i < other.size(); i += 4) {
        std::swap(other[i], other[i + 3]);
        std::swap(other[i + 1], other[i + 2]);
    }
    CHECK(reads("PF\n3 2\n1.0\n" + other) && back.rgb == image.rgb);
}

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::printf("usage: test_reference <folder of the reference scenes> <folder for files>\n");
        return 2;
    }
    test_material();
    test_sampling();
    test_exact();
    test_tree(argv[1]);
    test_camera();
    test_threads(argv[1]);
    test_compare();
    test_compare_spread();
    test_pfm(argv[2]);
    std::printf("%s\n", g_failures ? "FAILED" : "ok");
    return g_failures ? 1 : 0;
}
