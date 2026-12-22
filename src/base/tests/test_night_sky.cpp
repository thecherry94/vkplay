// Tests base/night_sky.h without a GPU: what a night has to look like, and
// that nothing in it breaks the tables (those themselves: test_environment).
//   test_night_sky [folder]     the folder gets pictures to look at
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

void odd_settings()
{
    std::printf("odd settings\n");
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    bool fine = true;
    for (const float a : {nan, inf, -inf, -1.0f, 0.0f, 1e-30f, 5.0f, 1e30f}) {
        EnvironmentData e;
        const NightSky odd = {.clouds = a, .city = a, .city_azimuth = a, .stars = a};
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
    for (const NightSky sky : {NightSky{}, NightSky{.clouds = 0.5f}, NightSky{.clouds = 0.5f, .stars = 1}}) {
        const auto start = std::chrono::steady_clock::now();
        EnvironmentData e;
        environment_build_night(sky, e);
        std::printf("     %u x %u, clouds %.1f, stars %.0f: %.0f ms\n", e.size.x, e.size.y, double(sky.clouds), double(sky.stars),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
}

// The whole sphere, and a window of 90 degrees towards the city.
void pictures(const std::filesystem::path& folder)
{
    const struct {
        const char* name;
        NightSky sky;
    } skies[] = {{"clear", {.stars = 1}}, {"broken", {.clouds = 0.5f, .stars = 1}}, {"covered", {.clouds = 1}}};
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    for (const auto& [name, sky] : skies) {
        EnvironmentData e;
        environment_build_night(sky, e);
        const auto write = [&](const std::string& file, uint32_t width, uint32_t height, const std::function<vec3(double, double)>& direction) {
            std::vector<uint8_t> pixels;
            for (uint32_t y = 0; y < height; ++y) {
                for (uint32_t x = 0; x < width; ++x) {
                    const dvec3 shown = neutral(8.0 * dvec3(mirror::environment_light(e, direction((x + 0.5) / width, (y + 0.5) / height))));
                    for (int k = 0; k < 3; ++k) pixels.push_back(uint8_t(encode(shown[k])));
                    pixels.push_back(255);
                }
            }
            write_png(folder / file, width, height, pixels.data());
        };
        write(std::string("night_") + name + "_all.png", 1024, 512, [](double u, double v) {
            const double b = 2 * kPi * (u - 0.5), a = kPi * v;
            return vec3(std::sin(a) * std::sin(b), std::cos(a), -std::sin(a) * std::cos(b));
        });
        write(std::string("night_") + name + ".png", 1280, 720, [](double u, double v) {
            const double x = (2 * u - 1), y = (1 - 2 * v) * 9 / 16, tilt = 0.42;
            return vec3(x, y * std::cos(tilt) + std::sin(tilt), y * std::sin(tilt) - std::cos(tilt));
        });
    }
}

}   // namespace

int main(int argc, char** argv)
{
    looks_like_a_night();
    stars();
    no_seams();
    odd_settings();
    three_colours();
    takes_how_long();
    if (argc == 2) pictures(path_from_text(argv[1]));
    std::printf(g_failures == 0 ? "night sky ok\n" : "night sky WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
