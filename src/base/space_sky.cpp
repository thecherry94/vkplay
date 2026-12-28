#include "base/space_sky.h"

#include "base/share_work.h"

#include <algorithm>
#include <cmath>

namespace {

using glm::vec3;

constexpr float kPi = 3.14159265358979f;

float smooth(float low, float high, float x)
{
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// Numbers from 0 to 1 that belong to a place: the same planet on every machine.
float chance(int x, int y, int z)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA77u ^ static_cast<uint32_t>(z) * 0xC2B2AE3Du;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h = (h ^ (h >> 12)) * 0x297A2D39u;
    return static_cast<float>((h ^ (h >> 15)) >> 8) / 16777216.0f;
}
float noise(vec3 p)
{
    const vec3 low = glm::floor(p), part = p - low, s = part * part * (3.0f - 2.0f * part);
    const int x = static_cast<int>(low.x), y = static_cast<int>(low.y), z = static_cast<int>(low.z);
    const auto along = [&](int j, int k) { return glm::mix(chance(x, y + j, z + k), chance(x + 1, y + j, z + k), s.x); };
    return glm::mix(glm::mix(along(0, 0), along(1, 0), s.y), glm::mix(along(0, 1), along(1, 1), s.y), s.z);
}
float layers(vec3 p, int count)
{
    float sum = 0, weight = 0.5f, all = 0;
    for (int i = 0; i < count; ++i, weight *= 0.5f, p = p * 2.03f + 11.7f) sum += weight * noise(p), all += weight;
    return sum / all;
}

// book-begin: planet
// The share of light that the ground, the sea and the clouds of the planet send back, at a place on it.
vec3 colour_of(vec3 place)
{
    const float high = layers(place * 2.1f + 40.0f, 6), dry = layers(place * 3.3f - 17.0f, 4);
    const vec3 sea = {0.012f, 0.035f, 0.075f}, shallow = {0.025f, 0.085f, 0.105f}, green = {0.060f, 0.085f, 0.035f}, sand = {0.30f, 0.21f, 0.12f};
    vec3 ground = high < 0.52f ? glm::mix(sea, shallow, smooth(0.47f, 0.52f, high)) : glm::mix(green, sand, smooth(0.42f, 0.60f, dry));
    // Drawn out along the circles of latitude, and stirred.
    const vec3 stirred = place + 0.22f * vec3(noise(place * 4.0f), noise(place * 4.0f + 50.0f), noise(place * 4.0f + 90.0f));
    const float cloud = smooth(0.50f, 0.66f, layers(stirred * vec3(3.2f, 7.0f, 3.2f), 6));
    return glm::mix(ground, vec3(0.62f), cloud);
}
// book-end: planet

vec3 direction_at(double column, double row, uint32_t width)
{
    const double around = 2 * static_cast<double>(kPi) * (column / width - 0.5), down = static_cast<double>(kPi) * row / (width / 2);
    return {static_cast<float>(std::sin(down) * std::sin(around)), static_cast<float>(std::cos(down)), static_cast<float>(-std::sin(down) * std::cos(around))};
}

}   // namespace

SpaceSky space_sky_checked(const SpaceSky& wanted)
{
    // Written so that NaN gives the first value.
    const auto within = [](float x, float most) { return x > 0 ? std::min(x, most) : 0.0f; };
    const auto unit = [](vec3 d, vec3 otherwise) { const float l = glm::length(d); return l > 1e-6f && l < 1e6f ? d / l : otherwise; };
    return {unit(wanted.to_sun, {0, 1, 0}), within(wanted.sun, 1000), unit(wanted.to_planet, {0, -1, 0}), within(wanted.planet_degrees, 170), within(wanted.stars, 1000)};
}

bool space_sun_hidden(const SpaceSky& sky) { return sky.planet_degrees > 0 && glm::dot(sky.to_sun, sky.to_planet) > std::cos(glm::radians(sky.planet_degrees / 2)); }

// book-begin: space-light
vec3 space_light(const SpaceSky& sky, vec3 d)
{
    // All stars together, a little more along a band.
    const float band = glm::dot(d, glm::normalize(vec3(0.35f, 0.80f, -0.48f)));
    const float dense = std::exp(-band * band * 22), knots = layers(d * 5.0f + 3.0f, 6), dark = layers(d * 9.0f - 20.0f, 6);
    vec3 light = sky.stars * (vec3(0.0011f, 0.0012f, 0.0016f) + dense * std::max(1.9f * knots - 0.55f, 0.0f) * (1 - 0.75f * smooth(0.45f, 0.62f, dark)) * vec3(0.0085f, 0.0078f, 0.0080f));
    if (!(sky.planet_degrees > 0)) return light;

    // A ball of radius 1, seen from outside. How close the ray passes its middle: 1 is its edge.
    const float half = glm::radians(sky.planet_degrees / 2), away = 1 / std::sin(half), ahead = glm::dot(d, sky.to_planet) * away;
    const float passes = std::sqrt(std::max(away * away - ahead * ahead, 0.0f));
    if (ahead <= 0 || passes > 1.05f) return light;
    const vec3 air = vec3(0.20f, 0.42f, 1.0f);
    if (passes >= 1) {                                          // only its air stands there, thinner and thinner
        const vec3 closest = d * ahead - sky.to_planet * away;
        const float day = smooth(-0.15f, 0.35f, glm::dot(glm::normalize(closest), sky.to_sun));
        return light + sky.sun / kPi * 0.55f * day * std::exp(-(passes - 1) / 0.010f) * air;
    }
    const vec3 place = d * (ahead - std::sqrt(1 - passes * passes)) - sky.to_planet * away;
    const float up = glm::dot(place, sky.to_sun), flat = 1 - std::max(-glm::dot(place, d), 0.0f);
    const float day = std::max(up, 0.0f), dusk = smooth(-0.10f, 0.12f, up);
    const float thick = 0.10f + 0.75f * flat * flat * flat;     // the flatter one looks, the more air there is on the way
    const vec3 low = glm::mix(vec3(1.0f, 0.45f, 0.18f), vec3(1), smooth(0.0f, 0.30f, up));   // a low sun is red there, too
    return sky.sun / kPi * (glm::mix(colour_of(place) * day * low, 0.5f * air * dusk * (0.25f + 0.75f * day), thick));
}
// book-end: space-light

bool environment_build_space(const SpaceSky& wanted, EnvironmentData& out)
{
    const SpaceSky sky = space_sky_checked(wanted);
    constexpr uint32_t width = 2048, height = width / 2;
    std::vector<vec3> image(static_cast<size_t>(width) * height);
    share_work(height, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < width; ++x) {
            // Four looks for each texel, or its edge would be a staircase.
            vec3 sum(0);
            for (int i = 0; i < 4; ++i) sum += space_light(sky, direction_at(x + 0.25 + 0.5 * (i % 2), y + 0.25 + 0.5 * (i / 2), width));
            image[static_cast<size_t>(y) * width + x] = sum / 4.0f;
        }
    });
    return environment_build("space", width, height, image, out);
}
