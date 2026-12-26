// Tests base/air.h without a GPU: our tables and short walks against light that
// wanders through the air by chance, three colours against 45, light on the
// ground against what has been measured.
//   test_air             the tests
//   test_air table       our sky beside the truth, place by place (a minute)
//   test_air spectrum    what tools/sky/colours.py wants to read
#include "base/tests/air_by_chance.h"
#include "base/tests/air_spectrum.h"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using glm::dvec3;

namespace {

constexpr double kPi = 3.14159265358979323846;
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

// Elevation and angle from the sun around the vertical, in degrees. The sun is at angle 0.
dvec3 direction(double elevation, double around)
{
    const double e = elevation * kPi / 180, a = around * kPi / 180;
    return {std::cos(e) * std::cos(a), std::sin(e), std::cos(e) * std::sin(a)};
}

void table()
{
    const AirTables tables = air_tables(air_with_haze(kUsualHaze));
    std::printf("sun  view around |    ours (red green blue)             |   by chance                        | ratio\n");
    for (const double sun : {60.0, 20.0, 5.0, 0.0, -3.0, -6.0}) {
        const dvec3 to_sun = direction(sun, 0);
        for (const auto [elevation, around] : {std::pair{90.0, 0.0}, {30.0, 0.0}, {30.0, 90.0}, {30.0, 180.0}, {5.0, 0.0}, {5.0, 90.0}, {5.0, 180.0}, {1.0, 90.0}}) {
            const dvec3 d = direction(elevation, around);
            const AirAlong ray = air_along(tables, 0.05, d, to_sun);
            const dvec3 ours = ray.clear + ray.haze * haze_phase(glm::dot(d, to_sun));
            dvec3 truth, error;
            for (int c = 0; c < 3; ++c) {
                const ByChance found = air_by_chance(tables, 0.05, d, to_sun, c, 400000);
                truth[c] = found.mean;
                error[c] = found.error / found.mean;
            }
            std::printf("%3.0f %4.0f %4.0f | %.3e %.3e %.3e | %.3e %.3e %.3e +-%.0f%% | %.2f %.2f %.2f\n", sun, elevation, around, ours.r, ours.g, ours.b, truth.r, truth.g, truth.b,
                        100 * std::max(error.r, error.b), ours.r / truth.r, ours.g / truth.g, ours.b / truth.b);
        }
    }
}

// The air before a hill. The truth is the walk that also makes the sky, ended where the hill stands. In the closed form the air is as
// thick everywhere as on the ground: a hill 5 km away and 400 m high may come out a little too pale.
void before_hills()
{
    for (const float haze : {0.05f, kUsualHaze, 0.3f}) {
        const AirTables tables = air_tables(air_with_haze(haze));
        double worst = 0, worst_through = 0;
        for (const double sun : {60.0, 30.0, 10.0, 3.0, 0.5}) {
            const dvec3 to_sun = direction(sun, 0);
            const AirNear air = air_near(tables, to_sun.y);
            for (const double way : {0.1, 1.0, 3.0, 6.0}) {
                for (const double around : {5.0, 40.0, 90.0, 180.0}) {
                    const dvec3 d = direction(1, around);
                    const double cosine = glm::dot(d, to_sun);
                    const AirAlong ray = air_along(tables, 0, d, to_sun, 64, way);
                    const dvec3 truth = air_rgb(ray.clear + ray.haze * haze_phase(cosine));
                    const AirBetween ours = air_between(air, way, cosine);
                    worst = std::max(worst, std::abs(lum(ours.light) / lum(truth) - 1));
                    for (int c = 0; c < 3; ++c) worst_through = std::max(worst_through, std::abs(ours.through[c] - ray.through[c]));
                }
            }
        }
        expect(worst < 0.15 && worst_through < 0.02, text("haze %.2f: up to 6 km the light before a hill is right within %.1f %%, and what is left of its own within %.3f", static_cast<double>(haze), 100 * worst, worst_through));
    }
    // Far away it fades into the horizon that the sky shows there, and no step is seen where the land ends.
    const AirTables tables = air_tables(air_with_haze(kUsualHaze));
    for (const double sun : {60.0, 30.0, 8.0}) {
        const dvec3 to_sun = direction(sun, 0), d = direction(0.3, 90);
        const AirAlong sky = air_along(tables, 0, d, to_sun);
        const dvec3 horizon = air_rgb(sky.clear + sky.haze * haze_phase(glm::dot(d, to_sun))), ours = air_between(air_near(tables, to_sun.y), 200, glm::dot(d, to_sun)).light;
        std::printf("     sun %2.0f: horizon %.4f %.4f %.4f, air without end %.4f %.4f %.4f\n", sun, horizon.r, horizon.g, horizon.b, ours.r, ours.g, ours.b);
        expect(std::abs(lum(ours) / lum(horizon) - 1) < 0.12, "the end of the air is about as bright as the horizon");
    }
    const AirNear hidden = air_near(tables, 0.7, 0.3), open = air_near(tables, 0.7);
    expect(std::abs(lum(air_between(hidden, 3, 0.99).light) / lum(air_between(open, 3, 0.99).light) - 0.3) < 1e-9 && hidden.lost == open.lost, "under clouds air adds as much less light, and takes as much as ever");
    expect(air_between(open, 0, 0.5).light == dvec3(0) && air_between(open, 0, 0.5).through == dvec3(1), "right before the eye there is no air");
}

// Every case in which a sky is looked at below: heights of the sun, and for each the sun itself and
// places in the sky (height, and angle from the sun around the vertical).
constexpr double kSuns[] = {60, 30, 10, 5, 2, 0, -2, -4, -6};
constexpr std::pair<double, double> kPlaces[] = {{90, 0}, {30, 0}, {30, 90}, {30, 180}, {5, 0}, {5, 90}, {5, 180}, {1, 90}};

std::vector<dvec3> cases(const AirTables& tables)
{
    std::vector<dvec3> light;
    for (const double sun : kSuns) {
        const dvec3 to_sun = direction(sun, 0);
        light.push_back(air_sunlight(tables, 0, to_sun.y));
        for (const auto& [elevation, around] : kPlaces) {
            const dvec3 d = direction(elevation, around);
            const AirAlong ray = air_along(tables, 0.05, d, to_sun);
            light.push_back(ray.clear + ray.haze * haze_phase(glm::dot(d, to_sun)));
        }
    }
    return light;
}

// For tools/sky/colours.py: a line for each colour with its length, its share in red, green and blue
// as an eye sees them, and the light of all cases.
void spectrum()
{
    for (uint32_t i = 0; i < kWaves; i += 3) {
        const std::vector<dvec3> light = cases(air_tables(air_for_waves(i, kUsualHaze)));
        for (uint32_t c = 0; c < 3; ++c) {
            const dvec3 eye = xyz_to_rgb(eye_answers(wave_length(i + c))) * kSunSpectrum[i + c];
            std::printf("wave %.3f %.6g %.6g %.6g", wave_length(i + c), eye.r, eye.g, eye.b);
            for (const dvec3& l : light) std::printf(" %.6g", l[static_cast<int>(c)]);
            std::printf("\n");
        }
    }
}

// ---- What is tested -----------------------------------------------------------------

void parts()
{
    std::printf("phase functions, and settings nobody should make\n");
    double molecules = 0, haze = 0;
    constexpr int kSteps = 400000;          // fine, because the glow around the sun is narrow
    for (int i = 0; i < kSteps; ++i) {
        const double c = -1 + 2 * (i + 0.5) / kSteps;
        molecules += molecule_phase(c) * 4 * kPi / kSteps;
        haze += haze_phase(c) * 4 * kPi / kSteps;
    }
    expect(std::abs(molecules - 1) < 1e-6 && std::abs(haze - 1) < 1e-3, text("what is scattered goes somewhere: %.6f and %.6f", molecules, haze));
    // Mie's theory for the same grains (tools/sky/haze.py) at 1, 20 and 90 degrees.
    for (const auto [degrees, truth] : {std::pair{1.0, 14.6034}, {20.0, 0.5101}, {90.0, 0.0137}}) {
        const double ours = haze_phase(std::cos(degrees * kPi / 180));
        expect(ours > 0.7 * truth && ours < 1.3 * truth, text("haze at %.0f degrees: %.4f, by Mie's theory %.4f", degrees, ours, truth));
    }
    const Air odd = air_with_haze(NAN), much = air_with_haze(1e9f), none = air_with_haze(-1);
    expect(odd.haze_lost.g == 0 && none.haze_lost.g == 0 && much.haze_lost.g < 2, "impossible haze is brought within its limits");
}

// The table of sunlight against sums in very many steps along straight ways.
void straight_through(const AirTables& tables)
{
    std::printf("sunlight that gets through\n");
    double worst = 0;
    for (const double height : {0.0, 0.05, 2.0, 11.0, 37.0}) {
        const double r = kEarth + height, horizon = -std::sqrt(1 - kEarth * kEarth / (r * r));
        for (const double above : {0.012, 0.03, 0.1, 0.3, 0.9}) {
            const double mu = horizon + above, way = -r * mu + std::sqrt(r * r * (mu * mu - 1) + (kEarth + kAirHeight) * (kEarth + kAirHeight));
            dvec3 lost(0);
            constexpr int kSteps = 20000;
            for (int i = 0; i < kSteps; ++i) {
                const double t = way * (i + 0.5) / kSteps;
                lost += air_at(tables.air, std::sqrt(r * r + t * t + 2 * r * mu * t) - kEarth).lost * (way / kSteps);
            }
            const dvec3 truth = glm::exp(-lost), ours = air_sunlight(tables, height, mu);
            for (int c = 0; c < 3; ++c) worst = std::max(worst, std::abs(ours[c] - truth[c]));
        }
    }
    expect(worst < 0.004, text("the table is at most %.4f of the sunlight off", worst));
    expect(air_sunlight(tables, 0, -0.02) == dvec3(0) && air_sunlight(tables, 20, -0.02).r > 0.1, "on the ground the sun has set while it still shines 20 km higher up");
}

// The whole sky against light that wanders through the air by chance.
void against_chance(const AirTables& tables)
{
    std::printf("the sky against paths by chance\n");
    double sum = 0, worst = 0, straight = 0;
    int count = 0;
    for (const double sun : {40.0, 5.0, -3.0}) {
        const dvec3 to_sun = direction(sun, 0);
        for (const auto [elevation, around] : {std::pair{80.0, 0.0}, {30.0, 90.0}, {30.0, 180.0}, {5.0, 90.0}}) {
            const dvec3 d = direction(elevation, around);
            const AirAlong ray = air_along(tables, 0.05, d, to_sun);
            const dvec3 ours = ray.clear + ray.haze * haze_phase(glm::dot(d, to_sun));
            for (int c = 0; c < 3; ++c) {
                const double off = std::log(ours[c] / air_by_chance(tables, 0.05, d, to_sun, c, 40000).mean);
                worst = std::max(worst, std::abs(off));
                sum += off * off;
                // Without light that is scattered more than once.
                straight += std::log(air_by_chance(tables, 0.05, d, to_sun, c, 40000, 1).mean / ours[c]);
                ++count;
            }
        }
    }
    const double off = std::sqrt(sum / count);
    expect(off < 0.09 && worst < 0.2, text("%d colours: %.1f %% off on average, %.0f %% at most", count, 100 * off, 100 * worst));
    expect(straight / count < -0.25, text("scattered once only it would be %.0f %% darker, which this test would see", 100 * (1 - std::exp(straight / count))));
}

// Three colours against 45, as red, green and blue of a screen, white being noon.
void against_all_colours(const AirTables& three)
{
    std::printf("three colours against %u\n", kWaves);
    const std::vector<dvec3> ours = cases(three);
    std::vector<dvec3> truth(ours.size()), usual(ours.size());
    for (uint32_t i = 0; i < kWaves; i += 3) {
        const std::vector<dvec3> light = cases(air_tables(air_for_waves(i, kUsualHaze)));
        for (uint32_t c = 0; c < 3; ++c) {
            const dvec3 eye = xyz_to_rgb(eye_answers(wave_length(i + c))) * kSunSpectrum[i + c];
            for (size_t k = 0; k < light.size(); ++k) truth[k] += eye * light[k][static_cast<int>(c)];
            // What most programs take for red, green and blue.
            const int part = std::abs(wave_length(i + c) - 0.685) < 0.004 ? 0 : std::abs(wave_length(i + c) - 0.555) < 0.004 ? 1 : std::abs(wave_length(i + c) - 0.445) < 0.004 ? 2 : -1;
            for (size_t k = 0; k < light.size() && part >= 0; ++k) usual[k][part] = light[k][static_cast<int>(c)];
        }
    }
    const auto noon = [](const std::vector<dvec3>& light) { return light[0] * std::sin(kPi / 3) + kPi * (light[1] + light[2] + light[3] + light[4]) / 4.0; };
    const auto off = [&](const std::vector<dvec3>& light) {
        double sum = 0;
        int count = 0;
        for (size_t k = 0; k < light.size(); ++k) {
            const dvec3 right = truth[k] / noon(truth);
            if (lum(right) < 1e-9) continue;
            const dvec3 d = (light[k] / noon(light) - right) / lum(right);
            sum += glm::dot(d, d) / 3;
            ++count;
        }
        return std::sqrt(sum / count);
    };
    std::vector<dvec3> screen;
    for (const dvec3& l : ours) screen.push_back(air_rgb_matrix() * l);
    expect(off(screen) < 0.06, text("our three are %.1f %% of the brightness off", 100 * off(screen)));
    expect(off(usual) > 0.3, text("685, 555 and 445 nm as red, green and blue: %.0f %%, so this test sees the difference", 100 * off(usual)));
}

// Light on the ground on a clear day, as the US Naval Observatory calculates it from measurements
// (Janiczek and DeYoung, circular 171, 1987, subroutine ATMOS): lux.
double measured_lux(double degrees)
{
    const double h = degrees * kPi / 180, up = std::sin(h), x = 753.66156;
    const double s = std::asin(x * std::cos(h) / (x + 1)), m = x * (std::cos(s) - up) + std::cos(s);
    return 133775 * (std::exp(-0.21 * m) * up + 0.0289 * std::exp(-0.042 * m) * (1 + (degrees + 90) * up / 57.29578));
}

void on_the_ground(const AirTables& tables)
{
    std::printf("light on the ground, from noon to night\n");
    double before = 1e30;
    bool falls = true;
    for (const double sun : {90.0, 60.0, 45.0, 30.0, 20.0, 10.0, 5.0, 2.0, 0.0, -0.8, -3.0, -6.0, -9.0}) {
        const double s = std::sin(sun * kPi / 180);
        const AirMoment m = air_moment(tables, s);
        const double lux = 128000 * lum(dvec3(m.floor) * kPi + dvec3(m.sun) * std::max(s, 0.0)), measured = measured_lux(sun);
        falls = falls && lux < before;
        before = lux;
        const double most = sun > 1 ? 1.25 : 2.1;      // a billionth part is hard to measure, too
        expect(lux < most * measured && lux > measured / most, text("sun at %5.1f degrees: %9.3g lux, measured %9.3g", sun, lux, measured));
    }
    expect(falls, "it only gets darker as the sun goes down");
    const AirMoment noon = air_moment(tables, std::sin(kPi / 3)), dusk = air_moment(tables, std::sin(-5 * kPi / 180)), late = air_moment(tables, std::sin(4 * kPi / 180));
    expect(noon.sun.r < 1.2f * noon.sun.b && late.sun.r > 4 * late.sun.b, "the sun is white at noon and red in the evening");
    expect(noon.floor.b > 1.8f * noon.floor.r && dusk.floor.b > 2.5f * dusk.floor.r, "the sky is blue by day and bluer after sunset");
    expect(std::isfinite(air_moment(tables, NAN).floor.r) && air_moment(tables, -1).floor.g < 1e-9f && air_moment(tables, 5).floor.g > 0.03f, "any height of the sun has an answer");
}

void the_suns_way()
{
    std::printf("where the sun stands\n");
    const auto close = [](SunPlace p, double elevation, double compass, double within) {
        return std::abs(p.elevation - elevation) < within && std::abs(std::remainder(p.compass - compass, 360.0)) < within;
    };
    expect(close(sun_place(12, 48, 81), 42, 180, 0.2), "equal day and night: 42 degrees high in the south at 48 degrees north");
    expect(close(sun_place(6, 48, 81), 0.5, 90, 0.6) && close(sun_place(18, 48, 81), 0.5, 270, 0.6), "it rises in the east and sets in the west");
    expect(close(sun_place(12, 48, 172), 65.4, 180, 0.2) && close(sun_place(12, 48, 355), 18.6, 180, 0.2), "65 degrees high in June, 19 in December");
    expect(close(sun_place(0, 70, 172), 3.4, 0, 0.3), "beyond the polar circle it shines at midnight");
    expect(close(sun_place(12, -34, 355), 79.4, 0, 0.3), "in Sydney it stands in the north");
    // Stull 2017, sample application of section 2.3 has the same formulas; here: no jumps anywhere.
    double worst = 0;
    for (int i = 0; i < 24 * 600; ++i) {
        const SunPlace a = sun_place(i / 600.0, 48, 100), b = sun_place((i + 1) / 600.0, 48, 100);
        worst = std::max(worst, std::abs(a.elevation - b.elevation));
    }
    expect(worst < 0.05, text("in six seconds it climbs %.3f degrees at most", worst));
}

}   // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "table") return table(), 0;
    if (what == "spectrum") return spectrum(), 0;
    parts();
    const AirTables tables = air_tables(air_with_haze(kUsualHaze));
    straight_through(tables);
    against_chance(tables);
    against_all_colours(tables);
    on_the_ground(tables);
    the_suns_way();
    before_hills();
    std::printf("%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
