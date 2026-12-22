// Tests base/environment.h on the CPU: the tables, the lookups through the C++
// copy of the shader (environment_mirror.h), and reading .hdr files.
//   test_environment <folder for files>
#include "base/environment.h"
#include "base/image_io.h"
#include "base/night_sky.h"
#include "base/platform.h"
#include "base/tests/environment_cases.h"
#include "base/tests/environment_mirror.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <limits>
#include <random>
#include <string>

namespace fs = std::filesystem;
using glm::dvec3;
using glm::vec2;
using glm::vec3;

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;
fs::path g_out;

void expect(bool ok, const std::string& what)
{
    if (ok) return;
    ++g_failures;
    std::printf("FAIL %s\n", what.c_str());
}

double lum(vec3 c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

struct Random {
    std::mt19937 engine{1234};
    float operator()() { return static_cast<float>(engine() >> 8) / 16777216.0f; }
};

EnvironmentData build(uint32_t width, uint32_t height, const std::vector<vec3>& light)
{
    EnvironmentData e;
    expect(environment_build("test", width, height, light, e), "a valid image is accepted");
    return e;
}

// The integral of f over the sphere, by midpoints of a grid finer than the
// texels. Knows the mapping from the header's words only.
double over_sphere(uint32_t columns, uint32_t rows, const std::function<double(vec3)>& f)
{
    double sum = 0;
    for (uint32_t j = 0; j < rows; ++j) {
        const double a = kPi * (j + 0.5) / rows;
        double row = 0;
        for (uint32_t i = 0; i < columns; ++i) {
            const double b = 2 * kPi * ((i + 0.5) / columns - 0.5);
            row += f(vec3(std::sin(a) * std::sin(b), std::cos(a), -std::sin(a) * std::cos(b)));
        }
        sum += row * (std::cos(kPi * j / rows) - std::cos(kPi * (j + 1) / rows));
    }
    return sum * 2 * kPi / columns;
}

void directions_are_where_the_header_says()
{
    // Every texel has its own colour, so a colour tells the place.
    constexpr uint32_t w = 32, h = 16;
    std::vector<vec3> light(w * h);
    for (uint32_t i = 0; i < w * h; ++i) light[i] = vec3(float(i % w), float(i / w), 1);
    const EnvironmentData e = build(w, h, light);
    const auto at = [&](vec3 d, float x, float y, const char* what) {
        const vec3 got = mirror::environment_light(e, d);
        expect(std::abs(got.x - x) < 1e-3f && std::abs(got.y - y) < 1e-3f,
               std::string(what) + ": at " + std::to_string(got.x) + ", " + std::to_string(got.y));
    };
    // Texel centres are at halves, so the image's middle is at 15.5, 7.5.
    at({0, 0, -1}, 15.5f, 7.5f, "-Z is the centre");
    at({1, 0, 0}, 23.5f, 7.5f, "+X is in the right half");
    at({-1, 0, 0}, 7.5f, 7.5f, "-X is in the left half");
    at({0, 0, 1}, 15.5f, 7.5f, "+Z is the edge: halfway between columns 31 and 0");
    at({0, 0, -5}, 15.5f, 7.5f, "the length of a direction does not matter");
    at({1, 1, 0}, 23.5f, 3.5f, "45 degrees up is a quarter from the top");
    expect(mirror::environment_light(e, {0, 1, 0}).y == 0, "+Y is the top row");
    expect(mirror::environment_light(e, {0, -1, 0}).y == h - 1, "-Y is the bottom row");
    expect(mirror::environment_light(e, {1e-4f, 1, -1e-3f}).y == 0, "close to +Y is the top row");
}

// What an alias table really does, item by item.
std::vector<double> chances(const vec2* table, size_t n)
{
    std::vector<double> p(n, 0.0);
    for (size_t i = 0; i < n; ++i) {
        const double keep = table[i].x;
        expect(keep >= 0 && keep <= 1 && table[i].y >= 0 && table[i].y < float(n) && table[i].y == std::floor(table[i].y),
               "alias table entries are in range");
        p[i] += keep / double(n);
        p[size_t(table[i].y)] += (1 - keep) / double(n);
    }
    return p;
}

void tables_agree_with_pdf(const char* name, const EnvironmentData& e)
{
    const uint32_t w = e.size.x, h = e.size.y;
    const std::vector<double> rows = chances(e.rows.data(), h);
    double sum = 0, worst = 0;
    for (uint32_t y = 0; y < h; ++y) {
        const std::vector<double> columns = chances(&e.columns[size_t(y) * w], w);
        const double solid_angle = 2 * kPi / w * (std::cos(kPi * y / h) - std::cos(kPi * (y + 1) / h));
        for (uint32_t x = 0; x < w; ++x) {
            const double by_pdf = e.texels[size_t(y) * w + x].w * solid_angle, by_table = rows[y] * columns[x];
            sum += by_pdf;
            worst = std::max(worst, std::abs(by_pdf - by_table));
            if (by_pdf == 0) expect(by_table == 0, "what has no chance is never chosen");
        }
    }
    std::printf("  %-22s pdf sums to 1%+.1e; largest difference between table and pdf %.1e\n", name, sum - 1, worst);
    expect(std::abs(sum - 1) < 1e-6, std::string(name) + ": the pdf sums to 1");
    expect(worst < 1e-6, std::string(name) + ": the tables follow the pdf");
}

// Building an alias table ends with leftovers that keep their slot because
// of rounding. A cell without light must not be among them. Many small
// pictures, each with black cells that are considered last.
void black_cells_are_never_chosen()
{
    std::mt19937 random(5);
    for (int n = 0; n < 5000; ++n) {
        std::vector<vec3> light(16 * 8);
        for (uint32_t i = 0; i < light.size(); ++i) {
            const uint32_t x = i % 16, y = i / 16;
            if (x > 6 && y > 2) light[i] = vec3(float(random() % 1000 + 1));
        }
        EnvironmentData e;
        if (!environment_build("black corner", 16, 8, light, e)) return expect(false, "a black corner is accepted");
        const auto check = [&](const vec2* table, size_t count, const auto& black) {
            const std::vector<double> p = chances(table, count);
            for (size_t i = 0; i < count; ++i) {
                if (black(i) && p[i] > 0) ++g_failures, std::printf("FAIL a black cell is chosen (picture %d)\n", n);
            }
        };
        check(e.rows.data(), 8, [](size_t y) { return y < 2; });
        for (size_t y = 2; y < 8; ++y) check(&e.columns[y * 16], 16, [](size_t x) { return x > 0 && x < 6; });
    }
}

// The estimate of all light, sum of light / pdf, against the known total and
// against a sum over the sphere that knows nothing of the tables.
void total_light(const char* name, const EnvironmentData& e, int count)
{
    Random random;
    double sum = 0, squares = 0, pdf_errors = 0;
    for (int i = 0; i < count; ++i) {
        const float u = random();
        const mirror::EnvironmentSample s = mirror::environment_sample(e, {u, random()});
        if (!(s.pdf > 0)) {
            expect(false, std::string(name) + ": every sample has a chance above 0");
            return;
        }
        const double x = lum(s.light) / s.pdf;
        sum += x;
        squares += x * x;
        if (!(std::abs(glm::length(dvec3(s.direction)) - 1) < 1e-6)) return expect(false, "directions have length 1");
        // At the border between two cells rounding may decide differently.
        if (mirror::environment_pdf(e, s.direction) != s.pdf) ++pdf_errors;
    }
    const double mean = sum / count, error = std::sqrt(std::max(0.0, squares / count - mean * mean) / count);
    // Two points across each texel in both directions; at least 512 rows.
    const uint32_t fine = std::max(2u, 512 / e.size.y);
    const double truth = over_sphere(fine * e.size.x, fine * e.size.y, [&](vec3 d) { return lum(mirror::environment_light(e, d)); });
    std::printf("  %-22s light %.6g, over the sphere %.6g, estimate %.6g +- %.2g; pdf differs for %.1e of samples\n",
                name, e.params.x, truth, mean, error, pdf_errors / count);
    expect(std::abs(e.params.x - truth) <= 2e-3 * truth, std::string(name) + ": the total is the integral over the sphere");
    expect(std::abs(mean - e.params.x) <= 4 * error + 1e-5 * e.params.x, std::string(name) + ": the estimate is the total");
    // The spread within a cell is all the noise there is: the share of each cell is exact.
    expect(error * std::sqrt(count) <= 1.5 * mean, std::string(name) + ": the estimate has little noise");
    expect(pdf_errors / count < 2e-3, std::string(name) + ": environment_pdf agrees with environment_sample");
}

// Pearson's chi-square with the Wilson-Hilferty approximation: how many
// standard deviations the counts are from the expected ones.
double chi_square(const std::vector<double>& expected, const std::vector<double>& counts)
{
    double chi = 0, rest_expected = 0, rest_count = 0;
    int bins = 0;
    const auto add = [&](double want, double got) {
        chi += (got - want) * (got - want) / want;
        ++bins;
    };
    for (size_t i = 0; i < expected.size(); ++i) {
        if (expected[i] >= 5) {
            add(expected[i], counts[i]);
        } else {
            rest_expected += expected[i];
            rest_count += counts[i];
        }
    }
    if (rest_expected >= 5) add(rest_expected, rest_count);
    const double f = std::max(1, bins - 1);
    return (std::cbrt(chi / f) - (1 - 2 / (9 * f))) / std::sqrt(2 / (9 * f));
}

void samples_follow_brightness(const char* name, const EnvironmentData& e, int count)
{
    const uint32_t w = e.size.x, h = e.size.y;
    // Expected counts from the light itself, integrated numerically over
    // each cell, not from the table's weights.
    constexpr int kFine = 16;
    std::vector<double> expected(size_t(w) * h, 0.0), counts(size_t(w) * h, 0.0), inside(16, 0.0);
    double total = 0;
    for (uint32_t j = 0; j < h * kFine; ++j) {
        const double top = kPi * j / (h * kFine), a = kPi * (j + 0.5) / (h * kFine), bottom = kPi * (j + 1) / (h * kFine);
        const double ring = std::cos(top) - std::cos(bottom);
        for (uint32_t i = 0; i < w * kFine; ++i) {
            const double b = 2 * kPi * ((i + 0.5) / (w * kFine) - 0.5);
            const vec3 d(std::sin(a) * std::sin(b), std::cos(a), -std::sin(a) * std::cos(b));
            const double x = ring * lum(mirror::environment_light(e, d));
            expected[size_t(j / kFine) * w + i / kFine] += x;
            total += x;
        }
    }
    for (double& x : expected) x *= count / total;
    Random random;
    for (int n = 0; n < count; ++n) {
        const float u = random();
        const dvec3 d(mirror::environment_sample(e, {u, random()}).direction);
        const double x = (0.5 + std::atan2(d.x, -d.z) / (2 * kPi)) * w, y = std::acos(std::clamp(d.y, -1.0, 1.0)) / kPi * h;
        const uint32_t column = std::min(uint32_t(x), w - 1), row = std::min(uint32_t(y), h - 1);
        counts[size_t(row) * w + column] += 1;
        // Evenly spread within its cell: 4 x 4 parts of equal solid angle.
        const double top = std::cos(kPi * row / h), bottom = std::cos(kPi * (row + 1) / h);
        const int part_x = std::min(3, int(4 * (x - column))), part_y = std::clamp(int(4 * (top - d.y) / (top - bottom)), 0, 3);
        inside[size_t(4 * part_y + part_x)] += 1;
    }
    const double cells = chi_square(expected, counts), within = chi_square(std::vector<double>(16, count / 16.0), inside);
    std::printf("  %-22s %d samples: chi-square %+.2f sigma over cells, %+.2f sigma within cells\n", name, count, cells, within);
    expect(std::abs(cells) < 4, std::string(name) + ": samples follow the brightness");
    expect(std::abs(within) < 4, std::string(name) + ": samples are even within a cell");
}

void no_input_leaves_the_tables(const EnvironmentData& e)
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const float odd[] = {0,     -0.0f, 1,    0.99999994f, 1.0000001f, 0.5f,    -1,
                         1e-45f, -1e-45f, 1e30f, -1e30f, 3.4e38f, inf, -inf, nan, -nan};
    const size_t before = mirror::g_outside;
    const auto sane = [&](vec3 light, float pdf) {
        expect(std::isfinite(light.x + light.y + light.z) && std::isfinite(pdf) && pdf >= 0, "odd input gives finite results");
    };
    for (const float a : odd) {
        for (const float b : odd) {
            const mirror::EnvironmentSample s = mirror::environment_sample(e, {a, b});
            sane(s.light, s.pdf);
            expect(e.size.x == 0 || (std::abs(glm::length(s.direction) - 1) < 1e-5f && s.pdf > 0),
                   "odd random numbers still give a direction");
            for (const float c : odd) sane(mirror::environment_light(e, {a, b, c}), mirror::environment_pdf(e, {a, b, c}));
        }
    }
    // Every corner of every slot, one float below and above.
    for (uint32_t i = 0; i <= e.size.x; ++i) {
        const float u = float(i) / float(std::max(1u, e.size.x));
        for (const float v : {std::nextafter(u, -1.0f), u, std::nextafter(u, 2.0f)}) {
            const mirror::EnvironmentSample s = mirror::environment_sample(e, {v, v});
            sane(s.light, s.pdf);
        }
    }
    expect(mirror::g_outside == before, "no input reads outside the tables");
}

std::string between_braces(const fs::path& file, const std::string& function)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) return {};
    const std::string text(bytes.begin(), bytes.end());
    const size_t name = text.find(function), open = text.find('{', name), close = text.find("\n}", name);
    if (name == std::string::npos || open == std::string::npos || close == std::string::npos) return {};
    std::string out;
    for (size_t i = open; i < close; ++i) {
        if (text[i] != '\r') out += text[i];
    }
    return out;
}

void sky_is_the_shaders_sky()
{
    const fs::path base = fs::path(SOURCE_DIR) / "src" / "base";
    const std::string shader = between_braces(base / "shaders" / "sky.slang", "float3 sky_light(");
    const std::string copy = between_braces(base / "environment.cpp", "float3 sky_light(");
    expect(shader.size() > 300 && shader == copy, "sky.slang and environment.cpp hold the same sky_light");
    // Known by hand: straight up zenith, down ground, at the horizon halfway
    // between ground and horizon.
    expect(glm::length(environment_sky({0, 1, 0}) - vec3(0.22f, 0.42f, 0.85f)) < 1e-6f, "the sky straight up");
    expect(glm::length(environment_sky({0, -1, 0}) - vec3(0.22f, 0.20f, 0.17f)) < 1e-6f, "the ground");
    expect(glm::length(environment_sky({1, 0, 0}) - vec3(0.51f, 0.54f, 0.585f)) < 1e-6f, "the horizon");

    EnvironmentData e;
    if (!environment_build_sky(e)) return expect(false, "the sky can be built");
    expect(e.size.x == 1024 && e.size.y == 512, "the sky has 1024 x 512 texels");
    double worst = 0, worst_y = 0, exact = 0;
    constexpr int kSteps = 200000;
    for (int i = 0; i < kSteps; ++i) {
        const float y = float(1 - 2 * (i + 0.5) / kSteps), r = std::sqrt(1 - y * y);
        const vec3 d(r * 0.6f, y, r * 0.8f), want = environment_sky(d), got = mirror::environment_light(e, d);
        exact += lum(want) * 4 * kPi / kSteps;
        const double error = std::max({std::abs(want.x - got.x), std::abs(want.y - got.y), std::abs(want.z - got.z)});
        if (error > worst) worst = error, worst_y = y;
    }
    std::printf("  sky: image against formula at most %.4f off (at y = %.5f); all light %.5f, by the formula %.5f\n", worst,
                worst_y, e.params.x, exact);
    expect(worst < 0.02, "the sky's image is close to its formula");
    expect(std::abs(e.params.x - exact) < 1e-4 * exact, "the sky's image holds as much light as its formula");
}

// ---- .hdr files ----

std::string hdr_header(uint32_t w, uint32_t h, const std::string& more = "")
{
    return "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n" + more + "\n-Y " + std::to_string(h) + " +X " + std::to_string(w) + "\n";
}

// Packed or plain pixels of a picture made of runs and noise.
std::string hdr_pixels(uint32_t w, uint32_t h, bool packed)
{
    std::mt19937 random(3);
    std::string out;
    for (uint32_t y = 0; y < h; ++y) {
        std::vector<uint8_t> row(size_t(w) * 4);
        for (uint32_t x = 0; x < w; ++x) {
            const bool noise = x >= w / 2;
            for (uint32_t c = 0; c < 3; ++c) row[4 * x + c] = uint8_t(noise ? 128 + random() % 128 : 200);
            row[4 * x + 3] = uint8_t(noise ? 124 + random() % 8 : 129);
        }
        if (!packed) {
            out.append(row.begin(), row.end());
            continue;
        }
        out += {char(2), char(2), char(w >> 8), char(w & 255)};
        for (uint32_t c = 0; c < 4; ++c) {
            for (uint32_t x = 0; x < w / 2; x += 100) {   // runs
                out += char(uint8_t(128 + std::min(100u, w / 2 - x)));
                out += char(row[c]);
            }
            for (uint32_t x = w / 2; x < w; x += 100) {   // literal bytes
                const uint32_t n = std::min(100u, w - x);
                out += char(n);
                for (uint32_t i = 0; i < n; ++i) out += char(row[4 * (x + i) + c]);
            }
        }
    }
    return out;
}

fs::path write_file(const std::string& name, const std::string& bytes)
{
    const fs::path path = g_out / name;
    std::ofstream(path, std::ios::binary).write(bytes.data(), std::streamsize(bytes.size()));
    return path;
}

bool reads(const std::string& name, const std::string& bytes)
{
    EnvironmentData e;
    return environment_read(write_file(name, bytes), e);
}

// Without a file, for the tests that read thousands.
bool reads_memory(const std::string& bytes, EnvironmentData& e)
{
    uint32_t w = 0, h = 0;
    std::vector<vec3> light;
    // A copy of exactly this size, so that reading past the end is noticed.
    const std::vector<uint8_t> copy(bytes.begin(), bytes.end());
    return read_hdr_memory(copy.data(), copy.size(), "damaged.hdr", kMaxEnvironmentWidth, w, h, light) &&
           environment_build("damaged.hdr", w, h, light, e);
}

void hdr_files()
{
    constexpr uint32_t w = 32, h = 16;
    const std::string packed = hdr_header(w, h) + hdr_pixels(w, h, true), plain = hdr_header(w, h) + hdr_pixels(w, h, false);
    EnvironmentData a, b;
    expect(environment_read(write_file("packed.hdr", packed), a), "a packed file is read");
    expect(environment_read(write_file("plain.hdr", plain), b), "a plain file is read");
    expect(a.texels == b.texels, "packed and plain files give the same picture");
    // Mantissa 200, exponent 129: 200 / 256 * 2 = 1.5625.
    // The pinned stb_image adds half a step to each mantissa.
    expect(!a.texels.empty() && std::abs(a.texels[0].x - 1.5625f) < 0.01f, "light values come out right");

    // Cut off anywhere, a file is refused. (Every length, so also in the
    // middle of a pixel, a run and the header.)
    for (const std::string* whole : {&packed, &plain}) {
        size_t accepted = 0;
        for (size_t n = 0; n < whole->size(); ++n) accepted += reads_memory(whole->substr(0, n), a);
        expect(accepted == 0, std::to_string(accepted) + " of the files cut off were accepted");
    }
    // Damaged anywhere, it is refused or read as something valid.
    std::mt19937 random(11);
    int survived = 0;
    for (int i = 0; i < 3000; ++i) {
        std::string bytes = i % 2 ? packed : plain;
        for (int k = 0; k <= i % 3; ++k) bytes[random() % (i % 5 ? bytes.size() : 60)] = char(random());
        EnvironmentData e;
        if (!reads_memory(bytes, e)) continue;
        ++survived;
        const size_t before = mirror::g_outside;
        Random u;
        for (int k = 0; k < 20; ++k) {
            const float x = u();
            const mirror::EnvironmentSample s = mirror::environment_sample(e, {x, u()});
            expect(std::isfinite(lum(s.light)) && s.pdf > 0, "a damaged file gives finite light");
        }
        expect(mirror::g_outside == before, "a damaged file keeps lookups inside the tables");
    }
    std::printf("  3000 damaged .hdr files: %d still readable, the rest refused\n", survived);

    expect(!reads("empty.hdr", ""), "an empty file");
    expect(!reads("text.hdr", "hello"), "not an .hdr file");
    expect(!reads("huge.hdr", hdr_header(1u << 20, 1u << 19)), "an enormous picture");
    expect(!reads("wide.hdr", hdr_header(8194, 4097)), "a picture above the limit");
    expect(!reads("overflow.hdr", hdr_header(4294967295u, 2147483647u)), "a size beyond 31 bits");
    expect(!reads("negative.hdr", "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y -16 +X -32\n" + hdr_pixels(w, h, true)), "a negative size");
    expect(!reads("flipped.hdr", "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n+Y 16 +X 32\n" + hdr_pixels(w, h, true)), "bottom row first");
    expect(!reads("xyze.hdr", "#?RADIANCE\nFORMAT=32-bit_rle_xyze\n\n-Y 16 +X 32\n" + hdr_pixels(w, h, true)), "another colour format");
    expect(!reads("square.hdr", hdr_header(16, 16) + hdr_pixels(16, 16, true)), "not twice as wide as high");
    std::string glare = plain;
    glare.back() = char(uint8_t(200));   // the last pixel's exponent: 2^72
    expect(!reads("glare.hdr", glare), "light no photograph contains");
    expect(reads("long_header.hdr", hdr_header(w, h, std::string(5000, 'x') + "\n") + hdr_pixels(w, h, true)), "a long comment");
    EnvironmentData e;
    expect(!environment_read(g_out / "missing.hdr", e), "a missing file");
    expect(!environment_read(g_out, e), "a folder");
    expect(!environment_read(fs::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png", e), "a PNG");
    // Reading .hdr files must not have opened a side door for textures.
    uint32_t iw = 0, ih = 0;
    std::vector<uint8_t> rgba;
    expect(!read_image(write_file("packed.hdr", packed), iw, ih, rgba), "read_image still refuses .hdr files");
}

void impossible_images()
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    EnvironmentData e;
    for (const float bad : {nan, inf, -inf, -1e-6f, 1.1e9f}) {
        for (int c = 0; c < 3; ++c) {
            std::vector<vec3> light(32, vec3(1));
            light[31][c] = bad;
            expect(!environment_build("bad value", 8, 4, light, e), "refuses light " + std::to_string(bad));
        }
    }
    expect(!environment_build("bad count", 8, 4, std::vector<vec3>(31, vec3(1)), e), "refuses missing pixels");
    expect(!environment_build("no size", 0, 0, {}, e), "refuses no pixels");
    // The brightest allowed everywhere: sums must not overflow.
    const EnvironmentData bright = build(8, 4, std::vector<vec3>(32, vec3(kMaxEnvironmentLight)));
    expect(std::abs(bright.params.x / (4 * kPi * kMaxEnvironmentLight) - 1) < 1e-5, "the brightest image allowed");
}

// Noise of one sample of the light on a floor facing up: directions chosen
// evenly over the sphere against directions chosen by brightness.
void photograph(const char* name)
{
    const fs::path file = fs::path(VKPLAY_SOURCE_ASSETS) / "downloaded" / "environments" / name;
    std::error_code error;
    if (!fs::exists(file, error)) {
        std::printf("  %s: not downloaded, skipped\n", name);
        return;
    }
    EnvironmentData e;
    if (!environment_read(file, e)) return expect(false, std::string(name) + " can be read");
    size_t brightest = 0;
    double hundred = 0;
    std::vector<double> cells;
    for (size_t i = 0; i < e.texels.size(); ++i) {
        if (lum(vec3(e.texels[i])) > lum(vec3(e.texels[brightest]))) brightest = i;
        const size_t y = i / e.size.x;
        cells.push_back(e.texels[i].w * 2 * kPi / e.size.x * (std::cos(kPi * double(y) / e.size.y) - std::cos(kPi * double(y + 1) / e.size.y)));
    }
    std::sort(cells.begin(), cells.end(), std::greater<>());
    for (int i = 0; i < 100; ++i) hundred += cells[size_t(i)];
    std::printf("  %s: %u x %u, average %.4g, brightest texel %.6g at column %zu, row %zu; the 100 strongest cells hold %.1f %%\n",
                name, e.size.x, e.size.y, e.params.x / (4 * kPi), e.params.y, brightest % e.size.x, brightest / e.size.x,
                100 * hundred);
    tables_agree_with_pdf(name, e);
    total_light(name, e, 300000);
    no_input_leaves_the_tables(e);
}

void noise_on_a_floor(const char* name, const EnvironmentData& e)
{
    Random random;
    constexpr int kCount = 300000;
    double sums[2] = {}, squares[2] = {};
    for (int i = 0; i < kCount; ++i) {
        const float u = random(), v = random();
        const mirror::EnvironmentSample s = mirror::environment_sample(e, {u, v});
        const float y = 1 - 2 * u, r = std::sqrt(std::max(0.0f, 1 - y * y)), b = float(2 * kPi) * v;
        const vec3 even(r * std::cos(b), y, r * std::sin(b));
        const double x[2] = {lum(mirror::environment_light(e, even)) * std::max(0.0f, even.y) * 4 * kPi,
                             lum(s.light) * std::max(0.0f, s.direction.y) / s.pdf};
        for (int k = 0; k < 2; ++k) sums[k] += x[k], squares[k] += x[k] * x[k];
    }
    double noise[2];
    for (int k = 0; k < 2; ++k) {
        const double mean = sums[k] / kCount;
        noise[k] = std::sqrt(squares[k] / kCount / (mean * mean) - 1);
    }
    std::printf("  %-22s floor %.5g (evenly chosen) %.5g (by brightness); noise of one sample %.1f and %.2f times the value\n",
                name, sums[0] / kCount, sums[1] / kCount, noise[0], noise[1]);
    expect(std::abs(sums[0] - sums[1]) / kCount <=
               4 * std::sqrt((squares[0] + squares[1]) / kCount / kCount),
           std::string(name) + ": both ways of choosing find the same light");
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    g_out = path_from_text(argv[1]);
    std::error_code error;
    fs::create_directories(g_out, error);

    directions_are_where_the_header_says();
    sky_is_the_shaders_sky();
    hdr_files();
    impossible_images();
    black_cells_are_never_chosen();

    EnvironmentData sky;
    environment_build_sky(sky);
    EnvironmentData night, clouds;
    environment_build_night({.stars = 1}, night);
    environment_build_night({.clouds = 0.5f}, clouds);
    const EnvironmentData noisy = build(32, 16, noisy_light(32, 16)), small_night = build(64, 32, night_sky_image({.clouds = 0.5f}, 64));
    const EnvironmentData constant = build(64, 32, std::vector<vec3>(64 * 32, vec3(0.25f, 0.5f, 2.0f)));
    const EnvironmentData black = build(64, 32, std::vector<vec3>(64 * 32, vec3(0)));
    const EnvironmentData middle = build(64, 32, single_texel(64, 32, 40, 12)), corner = build(64, 32, single_texel(64, 32, 0, 0)),
                          bottom = build(64, 32, single_texel(64, 32, 63, 31)), smallest = build(4, 2, noisy_light(4, 2));
    const struct {
        const char* name;
        const EnvironmentData* e;
    } cases[] = {{"sky", &sky},       {"noise", &noisy},           {"constant", &constant},   {"black", &black},
                 {"one texel", &middle}, {"one texel, top pole", &corner}, {"one texel, bottom", &bottom}, {"4 x 2", &smallest},
                 {"starry night", &night}, {"night with clouds", &clouds}};
    for (const auto& c : cases) {
        tables_agree_with_pdf(c.name, *c.e);
        total_light(c.name, *c.e, 300000);
        no_input_leaves_the_tables(*c.e);
        // The pdf over the sphere, asked direction by direction.
        const uint32_t fine = std::max(1u, 512 / c.e->size.y);
        const double sum = over_sphere(fine * c.e->size.x, fine * c.e->size.y, [&](vec3 d) { return mirror::environment_pdf(*c.e, d); });
        expect(std::abs(sum - 1) < 1e-4, std::string(c.name) + ": environment_pdf integrates to 1, not " + std::to_string(sum));
    }
    no_input_leaves_the_tables({});
    expect(mirror::environment_sample({}, {0.5f, 0.5f}).pdf == 0, "no environment: no light, no chance");
    expect(std::abs(constant.params.x - 4 * kPi * lum(vec3(0.25f, 0.5f, 2.0f))) < 1e-5, "constant light sums to 4 pi times itself");
    expect(black.params.x == 0 && std::abs(mirror::environment_sample(black, {0.3f, 0.7f}).pdf - 1 / (4 * kPi)) < 1e-6,
           "in a black image all directions are equally likely");

    samples_follow_brightness("noise", noisy, 1000000);
    samples_follow_brightness("4 x 2", smallest, 1000000);
    samples_follow_brightness("night", small_night, 1000000);
    samples_follow_brightness("one texel, top pole", corner, 1000000);

    noise_on_a_floor("sky", sky);
    noise_on_a_floor("starry night", night);
    for (const char* name : {"kloofendal_43d_clear_puresky_1k.hdr", "lebombo_1k.hdr"}) {
        photograph(name);
        EnvironmentData e;
        const fs::path file = fs::path(VKPLAY_SOURCE_ASSETS) / "downloaded" / "environments" / name;
        if (fs::exists(file, error) && environment_read(file, e)) noise_on_a_floor(name, e);
    }

    if (g_failures == 0) std::printf("all environment tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
