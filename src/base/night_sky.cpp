#include "base/night_sky.h"

#include "base/share_work.h"

#include <algorithm>
#include <cmath>

namespace {

using glm::vec2;
using glm::vec3;

constexpr float kPi = 3.14159265358979323846f;
constexpr uint32_t kStars = 2600;   // on the whole sphere; those below the horizon are not drawn

float smooth(float low, float high, float x)
{
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// Numbers from 0 to 1 that belong to a place, not to an order: the same sky
// on every machine.
float chance(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u;
    h = (h ^ (h >> 15)) * 0xC2B2AE3Du;
    h = (h ^ (h >> 13)) * 0x27D4EB2Fu;
    return static_cast<float>((h ^ (h >> 16)) >> 8) / 16777216.0f;
}

// Random heights at whole numbers, smoothly joined.
float noise(vec2 p)
{
    const vec2 low = glm::floor(p), part = p - low, s = part * part * (3.0f - 2.0f * part);
    const int x = static_cast<int>(low.x), y = static_cast<int>(low.y);
    const auto at = [](int i, int j) { return chance(static_cast<uint32_t>(i), static_cast<uint32_t>(j)); };
    return glm::mix(glm::mix(at(x, y), at(x + 1, y), s.x), glm::mix(at(x, y + 1), at(x + 1, y + 1), s.x), s.y);
}

// Noise on top of noise, each layer finer and weaker. Layers finer than the
// picture's texels (`footprint`: a texel's width, in the units of p) would
// only glitter: they are replaced by their mean.
float billows(vec2 p, float footprint)
{
    float sum = 0, weight = 0.5f;
    for (int i = 0; i < 6; ++i) {
        const float seen = 1 - smooth(0.25f, 0.7f, footprint);
        sum += weight * glm::mix(0.5f, noise(p), seen);
        p = vec2(1.62f * p.x - 1.18f * p.y, 1.18f * p.x + 1.62f * p.y) + 17.3f;   // twice as fine, and turned
        footprint *= 2;
        weight *= 0.5f;
    }
    return sum;   // around 0.5, seldom outside 0.25 .. 0.75
}

// book-begin: night
struct Clear {
    vec3 light;
    float towards_city;   // 0 .. 1
};

Clear clear_sky(const NightSky& sky, vec3 d)
{
    const float azimuth = glm::radians(sky.city_azimuth), flat = std::hypot(d.x, d.z);
    // Straight up there is no compass direction: the difference fades out.
    const float towards = 0.5f + 0.5f * (d.x * std::sin(azimuth) + d.z * std::cos(azimuth)) * std::min(1.0f, 1 / std::max(flat, 0.3f));
    // Air lit from below: thick towards the horizon, thin above.
    const float elevation = std::asin(std::clamp(d.y, 0.0f, 1.0f));
    const float dome = 0.75f * std::exp(-elevation / 0.09f) + 0.25f * std::exp(-elevation / 0.28f);
    const vec3 above = vec3(0.0018f, 0.0036f, 0.0090f) + sky.city * vec3(0.0006f, 0.0006f, 0.0006f) +
                       sky.city * (0.35f + 0.95f * towards) * dome * vec3(0.060f, 0.032f, 0.013f);
    const vec3 ground = vec3(0.0010f, 0.0012f, 0.0015f) + sky.city * vec3(0.010f, 0.007f, 0.0045f);
    return {glm::mix(ground, above, smooth(-0.02f, 0.02f, d.y)), towards};
}

// How much of the sky behind them the clouds cover, and their own light.
glm::vec4 clouds(const NightSky& sky, vec3 d, float towards_city, float texel)
{
    if (sky.clouds <= 0 || d.y <= 0) return glm::vec4(0);
    // A flat layer above us. The sum under the fraction keeps the horizon at
    // a finite distance; that makes the layer a shallow dome.
    const float reach = 1 / (d.y + 0.14f);
    const vec2 p = 2.1f * reach * vec2(d.x, d.z);
    const float footprint = 2.1f * reach * reach * texel;
    const vec2 bent = p + 0.45f * vec2(noise(p * 1.3f + 5.0f), noise(p * 1.3f + 31.0f));
    const float thick = billows(bent, footprint);
    const float empty = 0.78f - 0.72f * sky.clouds - 0.26f * sky.clouds * sky.clouds;
    const float cover = smooth(empty, empty + 0.24f, thick);
    // Lit by the city, best where they hang low, over the centre most of all.
    const float hanging = smooth(0.2f, 0.75f, billows(bent * 1.7f + 60.0f, footprint * 1.7f));
    const float lit = (0.4f + 1.0f * hanging) * (0.6f + 0.4f * towards_city + 0.9f * towards_city * std::exp(-d.y / 0.25f));
    return glm::vec4(vec3(0.0024f, 0.0030f, 0.0044f) + sky.city * lit * vec3(0.030f, 0.0190f, 0.0115f), cover * smooth(0.0f, 0.06f, d.y));
}
// book-end: night

// book-begin: land
// Where a ray meets the land, in kilometres, and how much of it one texel
// covers: along the ray many times as much as across.
struct LandPoint {
    vec2 place;
    float distance, along;
};
LandPoint land_at(vec3 d, float texel)
{
    const float flat = std::hypot(d.x, d.z), steep = -d.y / std::max(flat, 1e-6f);
    const float distance = kLandEye / std::max(steep, 0.0016f);     // the Earth is round: 30 km and no more
    return {vec2(d.x, d.z) / std::max(flat, 1e-6f) * distance, distance, distance * distance / kLandEye * texel};
}

// Town or country: 0 to 1, large parts first, then finer ones, as long as texels can show them.
float town_at(const LandPoint& land)
{
    const float parts = billows(land.place * 0.9f + 40.0f, land.along * 0.9f), blocks = billows(land.place * 6.0f + 7.0f, land.along * 6.0f);
    return smooth(0.25f, 0.65f, 0.65f * parts + 0.35f * blocks);
}

// What one sees there. A flat pattern would be drawn out into stripes; what makes a far town
// look like one stands upright. So houses stand in rows around us, one behind the other,
// each row a little further away. The first that is higher than the ray hides the rest.
// Houses of one quarter are alike, quarters differ, and between them lie woods and streets:
// single light tiles, each of a colour of its own, look like confetti.
float houses_at(vec3 d, float texel)
{
    constexpr float kMean = 0.36f;              // of all that follows, where single things can no longer be told apart
    const LandPoint land = land_at(d, texel);
    const float steep = kLandEye / land.distance, bearing = std::atan2(d.x, -d.z) + kPi, flat = std::hypot(d.x, d.z);
    if (land.distance < 0.2f) return kMean;     // nearer things belong to the scene
    float away = 0.2f, shown = 0.15f;           // a street, if nothing stands in the way
    for (uint32_t row = 0; row < 48 && away < land.distance; ++row, away *= 1.07f) {
        const float width = 0.007f + 0.008f * chance(row, 3);          // kilometres, of a house
        const float place = bearing * away / width + 9.0f * chance(row, 4);
        const uint32_t house = static_cast<uint32_t>(place) + 4096 * row;
        const LandPoint here = land_at({d.x, -kLandEye / away * flat, d.z}, texel);
        const float town = smooth(0.30f, 0.55f, town_at(here)), quarter = noise(here.place * 2.3f + 90.0f);
        const bool street = static_cast<uint32_t>(place) % 9 == 0, built = chance(house, 5) < 0.95f * town;
        const float high = street ? 0.0f : built ? 0.006f + 0.008f * chance(house, 6) * chance(house, 7) : 0.004f + 0.006f * chance(house, 8);   // or a tree
        const float below_top = high - (kLandEye - steep * away);
        if (below_top < 0) continue;
        const float roof = 0.24f + 0.28f * quarter + 0.10f * chance(house, 11), wall = roof + 0.10f + (chance(house, 9) > 0.96f ? 0.25f : 0.0f);
        shown = street ? 0.15f : !built ? 0.10f * chance(house, 12) : below_top < 0.004f ? roof : wall;
        shown = glm::mix(kMean, shown, 1 - smooth(0.4f, 1.2f, texel * away / width));
        break;
    }
    // Haze takes the contrast; the sky's own air does, too, but only half as much as an eye expects of a town.
    return glm::mix(kMean, shown, std::exp(-std::max(land.distance - 0.3f, 0.0f) / 2.5f));
}

// Light from the land by night: roofs and streets in the light of the city, single lamps
// as far as they can be told apart, and before it all the haze, which glows as the horizon does.
vec3 night_land(const NightSky& sky, vec3 d, vec3 horizon, float towards_city, uint32_t x, uint32_t y, float texel)
{
    const LandPoint land = land_at(d, texel);
    const float through = std::exp(-land.distance / 9.0f), town = town_at(land);
    vec3 light = vec3(0.0010f, 0.0012f, 0.0015f) + sky.city * (0.4f + 1.2f * town) * vec3(0.0065f, 0.0046f, 0.0030f);
    // Lamps: 150 to the square kilometre, of 300 candela each. Seen at a flat angle most stand behind houses.
    const float steep = kLandEye / land.distance, area = land.distance * land.distance * texel * texel * std::max(std::hypot(d.x, d.z), 0.1f) / steep;
    const float lamps = 150.0f * area * (0.2f + 1.6f * town) * (0.5f + towards_city) * steep / (steep + 0.06f) * smooth(0.3f, 1.2f, land.distance);
    // As many as chance has it, none more often than not. Their light, in units of ours: 13 cd/m2.
    float there = 0;
    for (float left = chance(x, y + 77777u), one = std::exp(-lamps); left > one && there < 60; one *= lamps / there) {
        left -= one;
        ++there;
    }
    const float each = 300.0f / (land.distance * land.distance * 1e6f * texel * texel) / 13.0f;
    light += sky.city * there * std::min(each, 0.7f) * glm::mix(vec3(1.35f, 0.92f, 0.45f), vec3(0.95f, 1.0f, 1.1f), smooth(0.75f, 0.85f, chance(y, x)));
    return glm::mix(horizon, light, through);
}
// book-end: land

vec3 direction_at(double column, double row, uint32_t width)
{
    const double u = column / width, v = row / (width / 2), around = 2 * static_cast<double>(kPi) * (u - 0.5), down = static_cast<double>(kPi) * v;
    return {static_cast<float>(std::sin(down) * std::sin(around)), static_cast<float>(std::cos(down)), static_cast<float>(-std::sin(down) * std::cos(around))};
}

// book-begin: stars
// Stars are points; here each is a soft spot about two texels wide, drawn by
// angle, so that they are round everywhere, straight above too. For each step
// of brightness there are a few times as many fainter ones.
void draw_stars(const NightSky& sky, uint32_t width, const std::vector<float>& open, std::vector<vec3>& image)
{
    const uint32_t height = width / 2;
    const float texel = kPi / static_cast<float>(height), radius = 2.5f * texel, sharpness = 1 / (0.8f * texel * 0.8f * texel);
    for (uint32_t i = 0; i < kStars; ++i) {
        const float y = 1 - 2 * chance(i, 1), bearing = 2 * kPi * (chance(i, 2) - 0.5f), r = std::sqrt(std::max(0.0f, 1 - y * y));
        if (y <= 0.01f) continue;
        const vec3 star = {r * std::sin(bearing), y, -r * std::cos(bearing)};
        const float brightness = 0.012f * std::min(60.0f, std::pow(1 - chance(i, 3), -0.9f)) * smooth(0.0f, 0.35f, y);   // dimmed by the air near the horizon
        const vec3 colour = glm::mix(vec3(1.0f, 0.80f, 0.62f), vec3(0.72f, 0.84f, 1.0f), chance(i, 4));

        const float row = std::acos(y) / kPi * static_cast<float>(height), column = (0.5f + bearing / (2 * kPi)) * static_cast<float>(width);
        const int first = std::max(0, static_cast<int>(row) - 3), last = std::min(static_cast<int>(height) - 1, static_cast<int>(row) + 3);
        for (int j = first; j <= last; ++j) {
            const float ring = std::sin(kPi * (static_cast<float>(j) + 0.5f) / static_cast<float>(height));
            const int reach = std::min(static_cast<int>(width) / 2 - 1, static_cast<int>(radius / (texel * ring)) + 2);
            for (int k = -reach; k <= reach; ++k) {
                const uint32_t x = static_cast<uint32_t>(static_cast<int>(column) + k + static_cast<int>(width)) % width;
                const vec3 off = direction_at(x + 0.5, j + 0.5, width) - star;
                const float distance = glm::dot(off, off);
                if (distance > radius * radius) continue;
                const size_t at = static_cast<size_t>(j) * width + x;
                image[at] += sky.stars * open[at] * brightness * std::exp(-distance * sharpness) * colour;
            }
        }
    }
}
// book-end: stars

}   // namespace

NightSky night_sky_checked(const NightSky& wanted)
{
    // Written so that NaN gives the smallest value.
    const auto within = [](float x, float most) { return x > 0 ? std::min(x, most) : 0.0f; };
    return {within(wanted.clouds, 1), within(wanted.city, 1000), std::isfinite(wanted.city_azimuth) ? std::fmod(wanted.city_azimuth, 360.0f) : 0.0f, within(wanted.stars, 1000), wanted.land};
}

std::vector<float> land_image(uint32_t width)
{
    const uint32_t height = width / 2;
    std::vector<float> image(static_cast<size_t>(width) * height);
    share_work(height, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < width; ++x) {
            const vec3 d = direction_at(x + 0.5, y + 0.5, width);
            if (d.y < 0) image[static_cast<size_t>(y) * width + x] = houses_at(d, kPi / static_cast<float>(height));
        }
    });
    return image;
}

std::vector<vec3> night_sky_image(const NightSky& wanted, uint32_t width)
{
    const NightSky sky = night_sky_checked(wanted);
    const uint32_t height = width / 2;
    const size_t count = static_cast<size_t>(width) * height;
    std::vector<vec3> image(count);
    std::vector<float> open(count, 1.0f);   // how much of the sky shows between the clouds
    const float texel = kPi / static_cast<float>(height);
    share_work(height, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < width; ++x) {
            const size_t at = static_cast<size_t>(y) * width + x;
            const vec3 d = direction_at(x + 0.5, y + 0.5, width);
            if (sky.land && d.y < 0) {
                const Clear horizon = clear_sky(sky, vec3(d.x, 0.021f, d.z));   // where the older, even ground has ended
                image[at] = night_land(sky, d, horizon.light, horizon.towards_city, x, y, texel);
                continue;
            }
            const Clear clear = clear_sky(sky, sky.land ? vec3(d.x, std::max(d.y, 0.021f), d.z) : d);
            const glm::vec4 cloud = clouds(sky, d, clear.towards_city, kPi / static_cast<float>(height));
            open[at] = 1 - cloud.w;
            image[at] = glm::mix(clear.light, vec3(cloud), cloud.w);
        }
    });
    if (sky.stars > 0) draw_stars(sky, width, open, image);
    return image;
}

bool environment_build_night(const NightSky& sky, EnvironmentData& out)
{
    const uint32_t width = sky.stars > 0 ? 2048 : 1024;
    return environment_build("night sky", width, width / 2, night_sky_image(sky, width), out);
}

vec3 moon_light(float strength)
{
    return (strength > 0 ? std::min(strength, 1000.0f) : 0.0f) * vec3(0.048f, 0.056f, 0.066f);
}

// book-begin: colours
SkyColours sky_colours(const EnvironmentData& sky)
{
    // Light falling on a floor, a ceiling and a wall, divided by pi: the even
    // light from everywhere that would do the same. The mean over all walls of
    // the cosine, where it is positive, is sin / pi.
    const double pi = 3.14159265358979323846;
    glm::dvec3 floor(0), ceiling(0), wall(0);
    const uint32_t width = sky.size.x, height = sky.size.y;
    for (uint32_t y = 0; y < height; ++y) {
        glm::dvec3 row(0);
        for (uint32_t x = 0; x < width; ++x) row += glm::dvec3(sky.texels[static_cast<size_t>(y) * width + x]);
        const double angle = pi * (y + 0.5) / height;
        row *= 2 * pi / width * (std::cos(pi * y / height) - std::cos(pi * (y + 1) / height)) / pi;
        floor += row * std::max(0.0, std::cos(angle));
        ceiling += row * std::max(0.0, -std::cos(angle));
        wall += row * std::sin(angle) / pi;
    }
    // sky.slang's formula at blur 1 is: `ground` straight down; the middle of
    // ground and horizon sideways; 0.3 horizon + 0.7 zenith straight up.
    const glm::dvec3 horizon = glm::max(2.0 * wall - ceiling, glm::dvec3(0));
    return {vec3(glm::max((floor - 0.3 * horizon) / 0.7, glm::dvec3(0))), vec3(horizon), vec3(ceiling)};
}
// book-end: colours
