#include "base/space_sky.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/share_work.h"
#include "base/texture_cache.h"
#include "base/vk_util.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>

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
    return {unit(wanted.to_sun, {0, 1, 0}), within(wanted.sun, 1000), unit(wanted.to_planet, {0, -1, 0}), within(wanted.planet_degrees, 170), within(wanted.stars, 1000), wanted.ring, within(wanted.nebulae, 1000)};
}

bool space_sun_hidden(const SpaceSky& sky) { return sky.planet_degrees > 0 && glm::dot(sky.to_sun, sky.to_planet) > std::cos(glm::radians(sky.planet_degrees / 2)); }

// book-begin: nebula
// Two clouds of gas, each with a colour of its own, and dust before them. Bent twice, so that they flow; ridges of the noise are the bright threads.
vec3 nebula_light(const SpaceSky& sky, vec3 d)
{
    const vec3 bent = d + 0.45f * (vec3(layers(d * 1.7f + 3.0f, 4), layers(d * 1.7f + 31.0f, 4), layers(d * 1.7f + 77.0f, 4)) - 0.5f);
    const vec3 finer = bent + 0.16f * (vec3(layers(bent * 5.0f + 9.0f, 4), layers(bent * 5.0f + 41.0f, 4), layers(bent * 5.0f + 63.0f, 4)) - 0.5f);
    const auto threads = [](vec3 p) { const float n = 1 - std::abs(2 * layers(p, 6) - 1); return n * n * n; };
    const float where = layers(d * 1.15f + 12.0f, 3), other = layers(d * 1.35f + 50.0f, 3);
    const float first = smooth(0.44f, 0.72f, where) * (0.35f * layers(finer * 3.0f, 6) + 0.9f * threads(finer * 2.6f + 7.0f));
    const float second = smooth(0.46f, 0.74f, other) * (0.45f * layers(finer * 3.6f + 21.0f, 6) + 0.6f * threads(finer * 3.4f + 33.0f));
    const float dust = smooth(0.50f, 0.68f, layers(finer * 4.2f - 5.0f, 6));
    const vec3 glow = first * vec3(0.110f, 0.034f, 0.060f) + first * first * vec3(0.16f, 0.09f, 0.05f) + second * vec3(0.012f, 0.050f, 0.085f) + second * second * vec3(0.03f, 0.10f, 0.13f);
    return sky.nebulae * (glow * (1 - 0.82f * dust) + vec3(0.0011f, 0.0012f, 0.0019f));
}
// book-end: nebula


// book-begin: space-light
// What the ground of a body sends back at a place on it, as far as light that goes on from there notices.
vec3 ground_colour(const SkyBody& b, vec3 place)
{
    const vec3 own = place + b.seed * vec3(3.17f, 1.73f, 2.41f);
    switch (b.ground) {
    case Ground::Rock: return b.tint * glm::mix(vec3(0.17f, 0.16f, 0.15f), vec3(0.065f, 0.063f, 0.062f), smooth(0.50f, 0.60f, layers(own * 1.6f + 5.0f, 3)));
    case Ground::Gas: return b.tint * glm::mix(vec3(0.42f, 0.24f, 0.13f), vec3(0.72f, 0.62f, 0.48f), smooth(0.32f, 0.66f, layers(vec3(glm::dot(place, b.axis) * 6 + b.seed, 0.5f, 0.5f), 3)));
    case Ground::Ice: return b.tint * vec3(0.58f, 0.61f, 0.64f);
    case Ground::Seas: break;
    }
    return b.tint * colour_of(own);
}
// `light`: what is behind it.
vec3 with_body(const SkyBody& b, vec3 to_sun, float sun, vec3 d, vec3 light)
{
    // A ball of radius 1, seen from outside. How close the ray passes its middle: 1 is its edge.
    const float away = 1 / b.half, ahead = glm::dot(d, b.to) * away;
    const float passes = std::sqrt(std::max(away * away - ahead * ahead, 0.0f));
    if (ahead <= 0 || passes > 1.05f) return light;
    const vec3 air = vec3(0.20f, 0.42f, 1.0f);
    if (passes >= 1) {                                          // only its air stands there, thinner and thinner
        const vec3 closest = d * ahead - b.to * away;
        const float day = smooth(-0.15f, 0.35f, glm::dot(glm::normalize(closest), to_sun));
        return light + std::min(b.air, 1.0f) * sun / kPi * 0.55f * day * std::exp(-(passes - 1) / 0.010f) * air;
    }
    const vec3 place = d * (ahead - std::sqrt(1 - passes * passes)) - b.to * away;
    const float up = glm::dot(place, to_sun), flat = 1 - std::max(-glm::dot(place, d), 0.0f);
    const float day = std::max(up, 0.0f), dusk = smooth(-0.10f, 0.12f, up);
    const float thick = std::min(b.air, 1.0f) * (0.10f + 0.75f * flat * flat * flat);     // the flatter one looks, the more air there is on the way
    const vec3 low = b.air > 0 ? glm::mix(vec3(1.0f, 0.45f, 0.18f), vec3(1), smooth(0.0f, 0.30f, up)) : vec3(1);   // a low sun is red there, too
    return sun / kPi * (glm::mix(ground_colour(b, place) * day * low, 0.5f * air * dusk * (0.25f + 0.75f * day), thick));
}
vec3 with_planet(const SpaceSky& sky, vec3 d, vec3 light)
{
    if (!(sky.planet_degrees > 0)) return light;
    return with_body({.to = sky.to_planet, .half = std::sin(glm::radians(sky.planet_degrees / 2))}, sky.to_sun, sky.sun, d, light);
}
vec3 space_light(const SpaceSky& sky, vec3 d)
{
    // All stars together, a little more along a band.
    const float band = glm::dot(d, glm::normalize(vec3(0.35f, 0.80f, -0.48f)));
    return with_planet(sky, d, sky.stars * std::exp(-band * band * 14) * vec3(0.0022f, 0.0021f, 0.0022f) + nebula_light(sky, d));
}
// book-end: space-light

bool environment_build_space(const SpaceSky& wanted, EnvironmentData& out)
{
    const SpaceSky sky = space_sky_checked(wanted);
    constexpr uint32_t width = 1024, height = width / 2;
    std::vector<vec3> image(static_cast<size_t>(width) * height);
    share_work(height, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < width; ++x) {
            // Sixteen looks at the planet for each texel, or its edge would be a staircase; one at the nebulae, which are soft and dear.
            const vec3 middle = direction_at(x + 0.5, y + 0.5, width);
            const float band = glm::dot(middle, glm::normalize(vec3(0.35f, 0.80f, -0.48f)));
            const vec3 behind = sky.stars * std::exp(-band * band * 14) * vec3(0.0022f, 0.0021f, 0.0022f) + nebula_light(sky, middle);
            vec3 sum(0);
            const bool close = sky.planet_degrees > 0 && glm::dot(middle, sky.to_planet) > std::cos(glm::radians(std::min(0.6f * sky.planet_degrees + 2, 179.0f)));
            const int looks = close ? 4 : 1;
            for (int i = 0; i < looks * looks; ++i) sum += with_planet(sky, direction_at(x + (i % looks + 0.5) / looks, y + (i / looks + 0.5) / looks, width), behind);
            image[static_cast<size_t>(y) * width + x] = sum / static_cast<float>(looks * looks);
        }
    });
    return environment_build("space", width, height, image, out);
}

std::vector<uint32_t> nebula_map(const SpaceSky& sky, uint32_t side)
{
    std::vector<uint32_t> map(static_cast<size_t>(side) * side);
    share_work(side, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < side; ++x) {
            const glm::vec2 p = (glm::vec2(x, y) + 0.5f) / static_cast<float>(side) * 2.0f - 1.0f;
            vec3 d = {p.x, 1 - std::abs(p.x) - std::abs(p.y), p.y};
            if (d.y < 0) d.x = (1 - std::abs(p.y)) * (p.x >= 0 ? 1.0f : -1.0f), d.z = (1 - std::abs(p.x)) * (p.y >= 0 ? 1.0f : -1.0f);
            d = glm::normalize(d);
            const float band = glm::dot(d, glm::normalize(vec3(0.35f, 0.80f, -0.48f)));
            const vec3 light = nebula_light(sky, d) + sky.stars * std::exp(-band * band * 14) * (0.4f + 0.9f * layers(d * 14.0f, 5)) * vec3(0.0034f, 0.0031f, 0.0030f);
            // Half a step of chance, or slow changes would show as rings.
            const float any = chance(static_cast<int>(x), static_cast<int>(y), 7) - 0.5f;
            const glm::uvec3 v = glm::uvec3(glm::clamp(glm::sqrt(glm::min(light, vec3(1))) * vec3(2047, 2047, 1023) + 0.5f + any, vec3(0), vec3(2047, 2047, 1023)));
            map[static_cast<size_t>(y) * side + x] = v.x | v.y << 11 | v.z << 22;
        }
    });
    return map;
}

std::vector<uint32_t> nebula_map_kept(const SpaceSky& sky, uint32_t side, const std::filesystem::path& folder)
{
    // What decides about it. Whoever changes nebula_light or nebula_map counts up kNebulaVersion.
    const struct { uint32_t version, side; float stars, nebulae; } from = {kNebulaVersion, side, sky.stars, sky.nebulae};
    const auto sum_of = [](const void* data, size_t size) { return hash_bytes({static_cast<const uint8_t*>(data), size}, 0); };
    const std::filesystem::path file = folder / std::format("nebulae-{:016x}.bin", sum_of(&from, sizeof(from)));
    const size_t size = size_t{side} * side * sizeof(uint32_t);
    std::vector<uint8_t> bytes;
    std::error_code ec;
    if (std::filesystem::is_regular_file(file, ec) && read_file(file, bytes) && bytes.size() == size + sizeof(uint64_t)) {
        uint64_t sum = 0;
        std::memcpy(&sum, bytes.data(), sizeof(sum));
        if (sum == sum_of(bytes.data() + sizeof(sum), size)) {
            std::vector<uint32_t> map(size_t{side} * side);
            std::memcpy(map.data(), bytes.data() + sizeof(sum), size);
            return map;
        }
        log_warn("'{}' is damaged and is made anew", path_text(file));
    }
    std::vector<uint32_t> map = nebula_map(sky, side);
    // Under another name first: nobody may find half a file.
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path part = std::filesystem::path(file).concat(".part");
    const uint64_t sum = sum_of(map.data(), size);
    std::ofstream out(part, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&sum), sizeof(sum));
    out.write(reinterpret_cast<const char*>(map.data()), static_cast<std::streamsize>(size));
    out.close();
    if (out.good()) std::filesystem::rename(part, file, ec);
    if (!out.good() || ec) log_warn("'{}' cannot be kept, so the nebulae are made at every start", path_text(file));
    return map;
}

std::vector<vec3> space_behind(const SpaceSky& wanted)
{
    SpaceSky sky = space_sky_checked(wanted);
    sky.planet_degrees = 0;
    std::vector<vec3> light(size_t{kSpaceLightWide} * (kSpaceLightWide / 2));
    share_work(kSpaceLightWide / 2, work_threads(), [&](uint32_t y) {
        for (uint32_t x = 0; x < kSpaceLightWide; ++x) light[size_t{y} * kSpaceLightWide + x] = space_light(sky, direction_at(x + 0.5, y + 0.5, kSpaceLightWide));
    });
    return light;
}

bool space_light_of(const SpaceBodies& bodies, std::vector<vec3> light, EnvironmentData& out)
{
    constexpr uint32_t width = kSpaceLightWide, height = width / 2;
    if (light.size() != size_t{width} * height) return false;
    if (bodies.scattered != vec3(0))
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t x = 0; x < width; ++x) light[size_t{y} * width + x] += bodies.scattered * (0.65f - 0.35f * glm::dot(direction_at(x + 0.5, y + 0.5, width), bodies.to_sun));
    for (const SkyBody& b : bodies.all) {
        // A body that is smaller than a texel is spread over it: so much of a texel's sixteen looks hit it.
        const float widest = std::cos(std::min(std::asin(b.half) * 1.06f + 2 * kPi / width * 1.5f, kPi));
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t x = 0; x < width; ++x) {
                if (glm::dot(direction_at(x + 0.5, y + 0.5, width), b.to) < widest) continue;
                vec3& texel = light[size_t{y} * width + x];
                vec3 sum(0);
                for (int i = 0; i < 16; ++i) sum += with_body(b, bodies.to_sun, bodies.sun, direction_at(x + (i % 4 + 0.5) / 4, y + (i / 4 + 0.5) / 4, width), texel);
                texel = sum / 16.0f;
            }
    }
    return environment_build("space", width, height, light, out);
}

SpaceBodies bodies_of(const SpaceSky& sky)
{
    SpaceBodies out = {.to_sun = sky.to_sun, .sun = sky.sun, .all = {}};
    if (sky.planet_degrees > 0) out.all.push_back({.to = sky.to_planet, .half = std::sin(glm::radians(sky.planet_degrees / 2)), .away = 1, .axis = glm::normalize(kRingAxis), .ring = sky.ring ? 1.0f : 0.0f});
    return bodies_checked(out);
}

namespace {

SpaceEyes eyes_of(const SpaceBodies& bodies)
{
    SpaceEyes eyes = {.to_sun = glm::vec4(bodies.to_sun, bodies.sun), .size = {kNebulaTexels, static_cast<uint32_t>(bodies.all.size()), 0, 0}, .bodies = {}};
    for (size_t i = 0; i < bodies.all.size() && i < kMostBodies; ++i) eyes.bodies[i] = body_stored(bodies.all[i]);
    return eyes;
}

}   // namespace

void space_eyes_say(VkCommandBuffer cmd, const GpuBuffer& buffer, const SpaceBodies& bodies)
{
    const SpaceEyes eyes = eyes_of(bodies);
    constexpr VkPipelineStageFlags2 readers = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    memory_barrier(cmd, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);         // the frame before may still look at the old ones
    vkCmdUpdateBuffer(cmd, buffer.buffer, 0, sizeof(eyes), &eyes);
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, readers, VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
}

bool space_eyes_upload(Gpu& gpu, const SpaceSky& wanted, float pixel, EnvironmentData& data, GpuBuffer& out)
{
    static_assert(sizeof(SpaceEyes) == 32 + 80 * kMostBodies && sizeof(glm::vec2) == sizeof(VkDeviceAddress));
    const SpaceSky sky = space_sky_checked(wanted);
    const std::vector<uint32_t> map = nebula_map_kept(sky, kNebulaTexels, VKPLAY_TEXTURE_CACHE);
    std::vector<uint8_t> bytes(sizeof(SpaceEyes) + map.size() * sizeof(uint32_t));
    std::memcpy(bytes.data() + sizeof(SpaceEyes), map.data(), map.size() * sizeof(uint32_t));
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    const SpaceEyes eyes = eyes_of(bodies_of(sky));
    std::memcpy(bytes.data(), &eyes, sizeof(eyes));
    if (!buffer_create_with_data(gpu, usage, bytes.data(), bytes.size(), out)) return false;
    glm::vec2 address;
    std::memcpy(&address, &out.address, sizeof(address));
    data.rows.push_back(address);           // behind the edges of the rows, where environment_seen looks
    data.params.w = -pixel;
    return true;
}
