// Tests base/night_sky.h without a GPU: what a night has to look like, and
// that nothing in it breaks the tables (those themselves: test_environment).
//   test_night_sky [folder]     the folder gets a picture to look at
#include "base/image_io.h"
#include "base/night_sky.h"
#include "base/platform.h"
#include "base/tests/environment_mirror.h"
#include "base/tests/tone_curves.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kWidth = 1024, kHeight = 512;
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

double lum(dvec3 c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

// The mean light over the part of the sphere that `in` accepts.
dvec3 mean(const std::vector<vec3>& image, uint32_t width, const std::function<bool(double elevation, double azimuth)>& in)
{
    const uint32_t height = width / 2;
    dvec3 sum(0);
    double weight = 0;
    for (uint32_t y = 0; y < height; ++y) {
        const double angle = kPi * (y + 0.5) / height;
        for (uint32_t x = 0; x < width; ++x) {
            // The picture's centre is -Z, azimuth 180; to its right is +X, 90.
            const double azimuth = std::fmod(180 - 360 * ((x + 0.5) / width - 0.5) + 360, 360);
            if (!in(90 - angle * 180 / kPi, azimuth)) continue;
            sum += std::sin(angle) * dvec3(image[size_t{y} * width + x]);
            weight += std::sin(angle);
        }
    }
    return sum / weight;
}
bool above(double elevation, double) { return elevation > 45; }
bool low(double elevation, double) { return elevation > 1 && elevation < 8; }

void looks_like_a_night()
{
    std::printf("a night over a city\n");
    const std::vector<vec3> clear = night_sky_image({}, kWidth), dark = night_sky_image({.city = 0}, kWidth), covered = night_sky_image({.clouds = 1}, kWidth);
    const dvec3 up = mean(clear, kWidth, above), horizon = mean(clear, kWidth, low), day = dvec3(environment_sky({0, 1, 0}));
    std::printf("     above %.4f %.4f %.4f, horizon %.4f %.4f %.4f\n", up.r, up.g, up.b, horizon.r, horizon.g, horizon.b);
    expect(lum(up) < 0.03 * lum(day), text("dim: %.4f of the day's zenith", lum(up) / lum(day)));
    expect(up.b > 1.5 * up.r, "blue above");
    expect(horizon.r > 1.5 * horizon.b && lum(horizon) > 3 * lum(up), "warm and brighter on the horizon");
    const auto towards = [](double centre) {
        return [centre](double elevation, double azimuth) { return low(elevation, 0) && std::abs(std::remainder(azimuth - centre, 360)) < 30; };
    };
    for (const float where : {0.0f, 90.0f, 180.0f, -60.0f}) {
        const std::vector<vec3> sky = night_sky_image({.city_azimuth = where}, kWidth);
        const double here = lum(mean(sky, kWidth, towards(double(where)))), opposite = lum(mean(sky, kWidth, towards(double(where) + 180)));
        expect(here > 1.5 * opposite, text("brightest where the city is, azimuth %.0f: %.4f, opposite %.4f", double(where), here, opposite));
    }
    const dvec3 lamps_off = mean(dark, kWidth, low);
    expect(lamps_off.b > lamps_off.r && lum(lamps_off) < 0.3 * lum(horizon), "without a city the horizon does not glow");

    const dvec3 clouds = mean(covered, kWidth, above);
    expect(clouds.r > clouds.b && lum(clouds) > 3 * lum(up), text("clouds are lit from below: %.4f against %.4f", lum(clouds), lum(up)));
    double before = lum(up);
    for (const float cover : {0.25f, 0.5f, 0.75f, 1.0f}) {
        const double now = lum(mean(night_sky_image({.clouds = cover}, kWidth), kWidth, above));
        expect(now > before, text("more clouds, more light: %.2f, %.4f", double(cover), now));
        before = now;
    }
    // Under the horizon the clouds change nothing.
    expect(mean(covered, kWidth, [](double e, double) { return e < 0; }) == mean(clear, kWidth, [](double e, double) { return e < 0; }), "the ground stays");
}

void stars()
{
    std::printf("stars\n");
    constexpr uint32_t w = 2048;
    const std::vector<vec3> without = night_sky_image({}, w), with = night_sky_image({.stars = 1}, w);
    size_t spots = 0, below = 0;
    double darker = 0;
    for (size_t i = w + 1; i + w + 1 < with.size(); ++i) {
        const double more = lum(dvec3(with[i]) - dvec3(without[i]));
        darker = std::min(darker, more);
        if (i / w >= w / 4 && more != 0) ++below;
        const auto brighter = [&](size_t j) { return lum(dvec3(with[i])) > lum(dvec3(with[j])); };
        if (more > 0.008 && brighter(i - 1) && brighter(i + 1) && brighter(i - w) && brighter(i + w)) ++spots;
    }
    expect(spots > 500 && spots < 1300, text("%zu stars can be told apart", spots));
    expect(darker == 0 && below == 0, "they only add light, and only above the horizon");
    const std::vector<vec3> covered = night_sky_image({.clouds = 1}, w), hidden = night_sky_image({.clouds = 1, .stars = 1}, w);
    double through = 0;
    for (size_t i = 0; i < covered.size() / 2; ++i) {
        if (i / w < w / 4 - 80) through = std::max(through, lum(dvec3(hidden[i]) - dvec3(covered[i])));
    }
    expect(through < 1e-3, text("closed clouds hide them (at most %.5f comes through)", through));
    // Round, also close to the zenith where texels are narrow: a star's light,
    // summed by solid angle, does not depend on where it is. All of them
    // together: about what the numbers of draw_stars promise.
    const dvec3 top = mean(with, w, [](double e, double) { return e > 80; }) - mean(without, w, [](double e, double) { return e > 80; });
    const dvec3 wide = mean(with, w, [](double e, double) { return e > 45; }) - mean(without, w, [](double e, double) { return e > 45; });
    expect(lum(top) < 3 * lum(wide) && lum(top) > lum(wide) / 3, text("no crowd at the zenith: %.6f there, %.6f over the upper sky", lum(top), lum(wide)));
}

void no_seams()
{
    std::printf("no seams\n");
    for (const NightSky sky : {NightSky{}, NightSky{.clouds = 0.6f, .city_azimuth = 77}}) {
        const std::vector<vec3> image = night_sky_image(sky, kWidth);
        // Neighbours across the edge differ no more than neighbours elsewhere.
        double edge = 0, inside = 0, pole = 0;
        for (uint32_t y = 0; y < kHeight; ++y) {
            const size_t row = size_t{y} * kWidth;
            edge = std::max(edge, std::abs(lum(dvec3(image[row]) - dvec3(image[row + kWidth - 1]))));
            for (uint32_t x = 1; x < kWidth; ++x) inside = std::max(inside, std::abs(lum(dvec3(image[row + x]) - dvec3(image[row + x - 1]))));
        }
        for (uint32_t x = 1; x < kWidth; ++x) pole = std::max(pole, std::abs(lum(dvec3(image[x]) - dvec3(image[0]))) / lum(dvec3(image[0])));
        expect(edge <= inside, text("clouds %.1f: left and right edge fit (%.5f, elsewhere up to %.5f)", double(sky.clouds), edge, inside));
        expect(pole < 0.05, text("straight up there is one sky: the first row varies by %.3f", pole));
    }
}

// The land below the horizon: a town that ends in haze and not at a line.
void land()
{
    std::printf("land\n");
    constexpr uint32_t w = 2048;
    const std::vector<vec3> even = night_sky_image({}, w), town = night_sky_image({.land = true}, w), dark = night_sky_image({.city = 0, .land = true}, w);
    const std::vector<float> built = land_image(w);
    // The sky itself stays, except the last degree and a half above the horizon, which was mixed with the ground.
    bool same = true;
    for (size_t i = 0; i < size_t{w} * (w / 4 - 10); ++i) same = same && even[i] == town[i];
    expect(same, "nothing changes in the sky");
    // How much a ring of the picture varies, compared with its mean.
    const auto ring = [&](const auto& light, uint32_t row, double& mean) {
        double sum = 0, square = 0;
        for (uint32_t x = 0; x < w; ++x) {
            const double l = light(size_t{row} * w + x);
            sum += l / w;
            square += l * l / w;
        }
        mean = sum;
        return std::sqrt(std::max(0.0, square - sum * sum)) / std::max(sum, 1e-9);
    };
    const uint32_t horizon = w / 4;
    const auto row_at = [&](double degrees) { return horizon + static_cast<uint32_t>(degrees * w / 360); };
    double mean = 0, above = 0, below = 0;
    const auto night = [&](size_t i) { return lum(dvec3(town[i])); };
    const auto day = [&](size_t i) { return static_cast<double>(built[i]); };
    const auto old = [&](size_t i) { return lum(dvec3(even[i])); };
    expect(ring(old, row_at(4), mean) < 1e-3 && ring(night, row_at(4), mean) > 1 && ring(day, row_at(4), mean) > 0.3, "the older ground is the same all around, this one is not");
    ring(night, horizon - 1, above);
    ring(night, horizon, below);
    expect(std::abs(below / above - 1) < 0.35, text("across the horizon: %.4f above, %.4f below", above, below));
    double near_by = 0, far_off = 0;
    ring(day, row_at(8), near_by);
    ring(day, row_at(0.6), far_off);
    expect(std::abs(near_by - far_off) < 0.1 && ring(day, row_at(0.3), mean) < 0.5 * ring(day, row_at(3), mean), text("one town, %.2f close by and %.2f far off, where single houses can no longer be told apart", near_by, far_off));
    // Lamps: their light on average is what 150 to the square kilometre give, however few texels one of them hits.
    size_t lamps = 0;
    for (uint32_t x = 0; x < w; ++x) lamps += night(size_t{row_at(2)} * w + x) > 0.2;
    expect(lamps > 20 && lamps < w / 4, text("%zu single lamps in a ring at 2 degrees", lamps));
    double straight = 0, last = 0;
    ring(night, horizon + horizon / 2, straight);
    ring([&](size_t i) { return lum(dvec3(dark[i])); }, row_at(4), last);
    expect(straight < 0.02 && last < 0.002, "none right below us, and none if there is no city");
}

void odd_settings()
{
    std::printf("odd settings\n");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    bool fine = true;
    for (const float a : {nan, inf, -inf, -1.0f, 0.0f, 1e-30f, 5.0f, 1e30f}) {
        EnvironmentData e;
        const NightSky odd = {.clouds = a, .city = a, .city_azimuth = a, .stars = a, .land = a > 1};
        fine = fine && environment_build("odd", 128, 64, night_sky_image(odd, 128), e) && night_sky_checked(odd) == night_sky_checked(night_sky_checked(odd));
        fine = fine && std::isfinite(moon_light(a).x) && moon_light(a).x >= 0;
    }
    expect(fine, "give a sky all the same");
    expect(moon_light(0) == vec3(0) && moon_light(1).b > moon_light(1).r, "no moon gives no light, a moon cool light");
}

// The three colours, against the light on a floor, a ceiling and eight walls
// summed up direction by direction through the lookup the shaders use.
void three_colours()
{
    std::printf("three colours for the simple renderer\n");
    for (const NightSky sky : {NightSky{}, NightSky{.clouds = 1}, NightSky{.clouds = 0.5f, .city = 3}}) {
        EnvironmentData e;
        environment_build_night(sky, e);
        const SkyColours c = sky_colours(e);
        dvec3 floor(0), ceiling(0), wall(0);
        constexpr int kRows = 400, kColumns = 800;
        for (int j = 0; j < kRows; ++j) {
            const double y = 1 - 2 * (j + 0.5) / kRows, r = std::sqrt(1 - y * y);
            for (int i = 0; i < kColumns; ++i) {
                const double b = 2 * kPi * (i + 0.5) / kColumns;
                const dvec3 d(r * std::sin(b), y, r * std::cos(b)), light = dvec3(mirror::environment_light(e, vec3(d))) * (4 * kPi / (kRows * kColumns)) / kPi;
                floor += light * std::max(0.0, y);
                ceiling += light * std::max(0.0, -y);
                for (int k = 0; k < 8; ++k) wall += light / 8.0 * std::max(0.0, d.x * std::sin(kPi / 4 * k) + d.z * std::cos(kPi / 4 * k));
            }
        }
        const dvec3 up = 0.3 * dvec3(c.horizon) + 0.7 * dvec3(c.zenith), side = 0.5 * dvec3(c.horizon) + 0.5 * dvec3(c.ground);
        const auto off = [](dvec3 got, dvec3 want) { return glm::length(got - want) / glm::length(want); };
        const double worst = std::max({off(up, floor), off(side, wall), off(dvec3(c.ground), ceiling)});
        expect(worst < 0.01, text("clouds %.1f, city %.0f: floor %.4f, wall %.4f, ceiling %.4f; at most %.2f %% off", double(sky.clouds), double(sky.city), lum(floor), lum(wall), lum(ceiling), 100 * worst));
    }
}

void takes_how_long()
{
    for (const NightSky sky : {NightSky{}, NightSky{.clouds = 0.5f}, NightSky{.clouds = 0.5f, .stars = 1}, NightSky{.stars = 1, .land = true}}) {
        const auto start = std::chrono::steady_clock::now();
        EnvironmentData e;
        environment_build_night(sky, e);
        std::printf("     %u x %u, clouds %.1f, stars %.0f: %.0f ms\n", e.size.x, e.size.y, double(sky.clouds), double(sky.stars),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
}

// Three nights side by side, looking towards the city through a window of 45
// degrees each; the figure in the book.
void picture(const std::filesystem::path& folder)
{
    constexpr uint32_t kStrip = 420, kRows = 560;
    std::vector<uint8_t> pixels(size_t{3 * kStrip} * kRows * 4, 255);
    const NightSky skies[] = {{.stars = 1}, {.clouds = 0.5f, .stars = 1}, {.clouds = 1}};
    for (uint32_t i = 0; i < 3; ++i) {
        EnvironmentData e;
        environment_build_night(skies[i], e);
        for (uint32_t row = 0; row < kRows; ++row) {
            for (uint32_t column = 0; column < kStrip - 4; ++column) {
                const double x = 0.41 * (2 * (column + 0.5) / kStrip - 1), y = 0.41 * kRows / kStrip * (1 - 2 * (row + 0.5) / kRows), tilt = 0.45;
                const vec3 d(x, y * std::cos(tilt) + std::sin(tilt), y * std::sin(tilt) - std::cos(tilt));
                const dvec3 shown = neutral(8.0 * dvec3(mirror::environment_light(e, d)));
                for (int k = 0; k < 3; ++k) pixels[(size_t{row} * 3 * kStrip + i * kStrip + column) * 4 + size_t(k)] = uint8_t(encode(shown[k]));
            }
        }
    }
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    write_png(folder / "night_sky.png", 3 * kStrip, kRows, pixels.data());
}

}   // namespace

int main(int argc, char** argv)
{
    looks_like_a_night();
    stars();
    no_seams();
    land();
    odd_settings();
    three_colours();
    takes_how_long();
    if (argc == 2) picture(path_from_text(argv[1]));
    std::printf(g_failures == 0 ? "night sky ok\n" : "night sky WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
