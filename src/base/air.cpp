#include "base/air.h"

#include "base/share_work.h"

#include <algorithm>
#include <cmath>

namespace {

using glm::dvec2;
using glm::dvec3;

constexpr double kPi = 3.14159265358979323846;
constexpr double kTop = kEarth + kAirHeight;
// The sun is half a degree wide: it sets within this difference of sines.
constexpr double kSunHalf = 0.0047;
// This share of the light that haze scatters goes on so nearly straight that
// it counts as not scattered, except in the glow around the sun. Without it the
// sky near the horizon is a fifth too dark at sunset (test_air).
constexpr double kStraightOn = 0.4;

double radius_after(double r, double mu, double t) { return std::sqrt(std::max(r * r + t * t + 2 * r * mu * t, kEarth * kEarth)); }

double way_out(double r, double mu) { return std::max(0.0, -r * mu + std::sqrt(std::max(0.0, r * r * (mu * mu - 1) + kTop * kTop))); }

// Negative: the ray misses the ground.
double way_down(double r, double mu)
{
    const double inside = r * r * (mu * mu - 1) + kEarth * kEarth;
    return mu < 0 && inside >= 0 ? -r * mu - std::sqrt(inside) : -1;
}

// Tables are read between their entries; the first and last lie on the edge.
glm::dvec3 between(const std::vector<glm::vec4>& table, glm::uvec2 size, dvec2 at)
{
    const dvec2 p = glm::clamp(at, 0.0, 1.0) * dvec2(size - 1u);
    const glm::uvec2 low = glm::min(glm::uvec2(p), size - 2u);
    const dvec2 part = p - dvec2(low);
    const auto entry = [&](uint32_t x, uint32_t y) { return dvec3(table[size_t{y} * size.x + x]); };
    return glm::mix(glm::mix(entry(low.x, low.y), entry(low.x + 1, low.y), part.x),
                    glm::mix(entry(low.x, low.y + 1), entry(low.x + 1, low.y + 1), part.x), part.y);
}

// book-begin: mappings
// Where a height and a direction lie in the table of sunlight (Bruneton
// 2008). Across: the length of the way out of the air, from the shortest to
// the longest there is, so that rays close to the horizon get most of the
// entries. Down: the distance to the horizon.
dvec2 sunlight_place(double height, double mu)
{
    const double r = kEarth + std::clamp(height, 0.0, kAirHeight), widest = std::sqrt(kTop * kTop - kEarth * kEarth);
    const double horizon = std::sqrt(std::max(r * r - kEarth * kEarth, 0.0));
    const double shortest = kTop - r, longest = horizon + widest;
    return {(way_out(r, mu) - shortest) / (longest - shortest), horizon / widest};
}
void sunlight_entry(dvec2 at, double& height, double& mu)
{
    const double widest = std::sqrt(kTop * kTop - kEarth * kEarth), horizon = widest * at.y;
    const double r = std::sqrt(horizon * horizon + kEarth * kEarth), shortest = kTop - r;
    const double way = shortest + at.x * (horizon + widest - shortest);
    height = r - kEarth;
    mu = way > 0 ? std::clamp((widest * widest - horizon * horizon - way * way) / (2 * r * way), -1.0, 1.0) : 1.0;
}
// Dusk happens within a few degrees of the horizon, so the sun's height is
// stored by the root of its sine; and air is thick below, so heights are too.
double sun_entry(double place) { const double s = 2 * place - 1; return s * std::abs(s); }
double sun_place_in(double sun) { return 0.5 + 0.5 * std::copysign(std::sqrt(std::min(std::abs(sun), 1.0)), sun); }
// book-end: mappings

dvec3 along_axis(double cosine, double around)
{
    const double s = std::sqrt(std::max(0.0, 1 - cosine * cosine));
    return {s * std::cos(around), cosine, s * std::sin(around)};
}

// book-begin: walk
// One walk along a ray. Steps get longer with the distance, since the air is
// thickest where we stand. `light(point, height, sun)` says how much light a
// point sends on per kilometre. Within a step the light is even and is lost
// on the way as it should be (Hillaire 2015): so few steps give no dark bands.
// Returns the share of light from the far end that gets through.
template <typename Light>
dvec3 walk(const Air& air, double height, dvec3 direction, dvec3 to_sun, uint32_t steps, bool& ground, const Light& light, double farthest = 1e9)
{
    const double r = kEarth + height, down = way_down(r, direction.y), way = std::min(down >= 0 ? down : way_out(r, direction.y), farthest);
    ground = down >= 0;
    dvec3 through(1);
    double before = 0;
    for (uint32_t i = 0; i < steps; ++i) {
        const double share = (i + 1.0) / steps, end = way * share * share, length = end - before, t = before + 0.5 * length;
        const double here = radius_after(r, direction.y, t), h = here - kEarth;
        const double sun = (r * to_sun.y + t * glm::dot(direction, to_sun)) / here;
        const AirPoint point = air_at(air, h);
        const dvec3 lost = point.lost - kStraightOn * point.haze, kept = glm::exp(-lost * length);
        light(point, h, sun, through * (1.0 - kept) / lost);
        through *= kept;
        before = end;
    }
    return through;
}
// book-end: walk

}   // namespace

// book-begin: colours
const glm::dmat3& air_rgb_matrix()
{
    static const glm::dmat3 matrix = glm::transpose(glm::dmat3(
        1.24240, -0.26732, -0.00513,
        0.01032, 1.11515, -0.12421,
        -0.03383, -0.04590, 1.15571));
    return matrix;
}
dvec3 air_rgb(dvec3 light) { return glm::max(air_rgb_matrix() * light, 0.0); }

// Air scatters short waves far more: with the fourth power. (Bruneton 2017 has the number.)
double molecules_at(double wave) { return 1.24062e-3 * std::pow(wave, -4); }
// Fine haze does so too, but less (tools/sky/haze.py).
double haze_growth(double wave) { return std::pow(wave / 0.55, -0.94); }
// As much ozone as there usually is: 300 Dobson units, in a layer as thick as an even one of 15 km.
double ozone_layer(double per_molecule) { return per_molecule * 300 * 2.687e20 / 15; }

Air air_with_haze(float haze)
{
    Air air;
    const double lost = std::clamp(std::isfinite(haze) ? static_cast<double>(haze) : 0.0, 0.0, 2.0) / 1.2;
    const double ozone[3] = {40.225e-26, 24.47e-26, 1.949e-26};
    for (int c = 0; c < 3; ++c) {
        air.molecules[c] = molecules_at(kAirWaves[c]);
        air.haze_lost[c] = lost * haze_growth(kAirWaves[c]);
        air.haze_scattered[c] = 0.909 * air.haze_lost[c];
        air.ozone[c] = ozone_layer(ozone[c]);
        air.ground[c] = 0.12;
    }
    return air;
}
// book-end: colours

double molecule_phase(double c) { return 3 / (16 * kPi) * (1 + c * c); }

double haze_phase(double c)
{
    const auto lobe = [c](double g) { return (1 - g * g) / (4 * kPi * std::pow(1 + g * g - 2 * g * c, 1.5)); };
    return 0.918 * lobe(0.764) + 0.072 * lobe(0.978) + 0.010 * lobe(-0.687);
}

// book-begin: air
// Molecules thin out to 37 % over 8 km, haze over 1.2 km. Ozone lies in a layer
// between 10 and 40 km.
AirPoint air_at(const Air& air, double height)
{
    const double h = std::max(height, 0.0);
    AirPoint p;
    p.molecules = air.molecules * std::exp(-h / 8.0);
    p.haze = air.haze_scattered * std::exp(-h / 1.2);
    p.lost = p.molecules + air.haze_lost * std::exp(-h / 1.2) + air.ozone * std::max(0.0, 1 - std::abs(h - 25) / 15);
    return p;
}
// book-end: air

dvec3 air_sunlight(const AirTables& tables, double height, double sun)
{
    // Behind the Earth it is dark; while the sun sets, a part of its disc shines.
    const double r = kEarth + std::max(height, 0.0), horizon = -std::sqrt(std::max(0.0, 1 - kEarth * kEarth / (r * r)));
    const double risen = std::clamp((sun - horizon) / (2 * kSunHalf) + 0.5, 0.0, 1.0);
    return risen > 0 ? risen * risen * (3 - 2 * risen) * between(tables.sunlight, kSunlightTable, sunlight_place(height, std::max(sun, horizon))) : dvec3(0);
}

dvec3 air_around(const AirTables& tables, double height, double sun)
{
    return between(tables.around, kAroundTable, {sun_place_in(sun), std::sqrt(std::clamp(height, 0.0, kAirHeight) / kAirHeight)});
}

AirAlong air_along(const AirTables& tables, double height, dvec3 direction, dvec3 to_sun, uint32_t steps, double farthest)
{
    AirAlong out;
    const double phase = molecule_phase(glm::dot(direction, to_sun));
    out.through = walk(tables.air, std::max(height, 0.0), direction, to_sun, steps, out.ground, [&](const AirPoint& p, double h, double sun, dvec3 weight) {
        const dvec3 light = air_sunlight(tables, h, sun);
        out.clear += weight * (p.molecules * phase * light + (p.molecules + (1 - kStraightOn) * p.haze) * air_around(tables, h, sun));
        out.haze += weight * p.haze * light;
    }, farthest);
    return out;
}

// book-begin: air-near
AirNear air_near(const AirTables& tables, double sun, double direct, double veiled)
{
    const AirPoint p = air_at(tables.air, 0);
    const dvec3 light = air_sunlight(tables, 0, sun), scattered = p.molecules + (1 - kStraightOn) * p.haze;
    AirNear near_ground;
    near_ground.lost = p.lost - kStraightOn * p.haze;
    near_ground.molecules = direct * p.molecules * light / near_ground.lost;
    near_ground.haze = direct * p.haze * light / near_ground.lost;
    // Through clouds light comes evenly from the sky's half of all directions, less the lower the sun stands.
    near_ground.clear = scattered * ((direct + veiled) * air_around(tables, 0, sun) + veiled * std::max(sun, 0.0) * light / (2 * kPi)) / near_ground.lost;
    return near_ground;
}
double air_in_sun(double kilometres) { return std::pow(kilometres / (kilometres + 0.15), 2.0); }
AirBetween air_between(const AirNear& air, double kilometres, double cosine, double in_sun)
{
    const dvec3 through = glm::exp(-air.lost * kilometres), all = air.clear + in_sun * (air.molecules * molecule_phase(cosine) + air.haze * haze_phase(cosine));
    return {air_rgb(all * (1.0 - through)), through};
}
// book-end: air-near

AirTables air_tables(const Air& air)
{
    AirTables tables = {.air = air};
    // Light lost straight through, in many small steps: nothing is random here.
    tables.sunlight.resize(size_t{kSunlightTable.x} * kSunlightTable.y);
    share_work(kSunlightTable.y, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < kSunlightTable.x; ++x) {
            double height = 0, mu = 0;
            sunlight_entry(dvec2(x, y) / dvec2(kSunlightTable - 1u), height, mu);
            constexpr uint32_t kSteps = 80;
            const double r = kEarth + height, way = way_out(r, mu);
            dvec3 lost(0);
            for (uint32_t i = 0; i < kSteps; ++i) {
                const double a = static_cast<double>(i) / kSteps, b = (i + 1.0) / kSteps, t = way * (a * a + b * b) / 2;
                lost += air_at(air, radius_after(r, mu, t) - kEarth).lost * way * (b * b - a * a);
            }
            tables.sunlight[size_t{y} * kSunlightTable.x + x] = glm::vec4(glm::exp(-lost), 1.0f);
        }
    });

    // book-begin: around
    // Light that arrives after two or more scatterings, as if it came from all
    // sides alike. Rays in all directions find what arrives after exactly two
    // (`second`), and which share of an even light all around would be
    // scattered back here once more (`again`). Each further round has that
    // share of the one before: 1 + again + again^2 + ... = 1 / (1 - again).
    tables.around.resize(size_t{kAroundTable.x} * kAroundTable.y);
    share_work(kAroundTable.y, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < kAroundTable.x; ++x) {
            const double v = y / (kAroundTable.y - 1.0), height = std::clamp(v * v * kAirHeight, 0.001, kAirHeight - 0.001);
            const double sun = sun_entry(x / (kAroundTable.x - 1.0));
            const dvec3 to_sun = {std::sqrt(std::max(0.0, 1 - sun * sun)), sun, 0};
            constexpr uint32_t kUp = 12, kRound = 8;
            dvec3 second(0), again(0);
            for (uint32_t i = 0; i < kUp * kRound; ++i) {
                const dvec3 d = along_axis(1 - 2 * ((i / kRound) + 0.5) / kUp, 2 * kPi * (i % kRound + 0.5) / kRound);
                bool ground = false;
                const dvec3 through = walk(air, height, d, to_sun, 24, ground, [&](const AirPoint& p, double h, double s, dvec3 weight) {
                    const dvec3 scattered = p.molecules + (1 - kStraightOn) * p.haze;
                    second += weight * scattered * air_sunlight(tables, h, s) / (4 * kPi);
                    again += weight * scattered;
                });
                if (ground) {
                    const double r = kEarth + height, way = way_down(r, d.y), s = (r * sun + way * glm::dot(d, to_sun)) / kEarth;
                    second += through * air_sunlight(tables, 0, s) * std::max(s, 0.0) * air.ground / kPi;
                    again += through * air.ground;
                }
            }
            second /= kUp * kRound;
            again /= kUp * kRound;
            tables.around[size_t{y} * kAroundTable.x + x] = glm::vec4(second / (1.0 - again), 1.0f);
        }
    });
    // book-end: around

    tables.moments.resize(kMomentTable);
    share_work(kMomentTable, work_threads(), [&](uint32_t i) {
        const double sun = sun_entry(i / (kMomentTable - 1.0));
        const dvec3 to_sun = {std::sqrt(std::max(0.0, 1 - sun * sun)), sun, 0};
        constexpr uint32_t kUp = 16, kRound = 12;
        dvec3 floor(0), wall(0);
        for (uint32_t j = 0; j < kUp * kRound; ++j) {
            // Cosine of the angle from above, more often near the horizon, where the sky changes most.
            const double a = (j / kRound) / static_cast<double>(kUp), b = (j / kRound + 1.0) / kUp, c = (a * a + b * b) / 2;
            const dvec3 d = along_axis(c, kPi * (j % kRound + 0.5) / kRound);   // half the round: the other is its mirror image
            const AirAlong ray = air_along(tables, 0.0, d, to_sun);
            const dvec3 light = (ray.clear + ray.haze * haze_phase(glm::dot(d, to_sun))) * (2 * kPi / kRound * (b * b - a * a));
            floor += light * c;
            wall += light * std::sqrt(1 - c * c) / kPi;
        }
        tables.moments[i] = {glm::vec3(air_rgb(floor / kPi)), glm::vec3(air_rgb(wall / kPi)), glm::vec3(air_rgb(air_sunlight(tables, 0, sun)))};
    });
    return tables;
}

AirMoment air_moment(const AirTables& tables, double sun)
{
    const double at = std::clamp(sun_place_in(std::isfinite(sun) ? sun : 0.0), 0.0, 1.0) * (kMomentTable - 1);
    const auto low = std::min(static_cast<uint32_t>(at), kMomentTable - 2);
    const auto part = static_cast<float>(at - low);
    const AirMoment &a = tables.moments[low], &b = tables.moments[low + 1];
    return {glm::mix(a.floor, b.floor, part), glm::mix(a.wall, b.wall, part), glm::vec3(air_rgb(air_sunlight(tables, 0, sun)))};
}

// book-begin: sun-place
SunPlace sun_place(double hours, double latitude, double day)
{
    const double degree = kPi / 180;
    // The Earth's axis leans: in June the sun stands 23.4 degrees north of the equator.
    const double north = 23.44 * degree * std::sin(2 * kPi * (284 + day) / 365), place = latitude * degree;
    const double turned = 15 * degree * (hours - 12);
    const double high = std::sin(place) * std::sin(north) + std::cos(place) * std::cos(north) * std::cos(turned);
    double elevation = std::asin(std::clamp(high, -1.0, 1.0)) / degree;
    // Light is bent in the air (Saemundsson 1986), in degrees; below the horizon it fades out.
    const double seen = std::max(elevation, -0.6);
    elevation += 1.02 / 60 / std::tan((seen + 10.3 / (seen + 5.11)) * degree) * std::clamp((elevation + 3) / 2.4, 0.0, 1.0);
    const double compass = std::atan2(std::sin(turned), std::cos(turned) * std::sin(place) - std::tan(north) * std::cos(place)) / degree + 180;
    return {elevation, std::fmod(compass, 360.0)};
}
// book-end: sun-place
