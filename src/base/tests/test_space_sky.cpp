// The surroundings of a ship: does the planet light things as a disc of its size and brightness must, and is the rest dark?
#include "base/space_sky.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}

// Light on a white plate that faces `up`, from the picture.
glm::dvec3 on_plate(const EnvironmentData& e, glm::vec3 up)
{
    glm::dvec3 sum(0);
    const double pi = 3.14159265358979;
    for (uint32_t y = 0; y < e.size.y; ++y) {
        const double down = pi * (y + 0.5) / e.size.y, solid = std::sin(down) * (pi / e.size.y) * (2 * pi / e.size.x);
        for (uint32_t x = 0; x < e.size.x; ++x) {
            const double around = 2 * pi * ((x + 0.5) / e.size.x - 0.5);
            const double facing = up.x * std::sin(down) * std::sin(around) + up.y * std::cos(down) - up.z * std::sin(down) * std::cos(around);
            if (facing > 0) sum += glm::dvec3(glm::vec3(e.texels[size_t{y} * e.size.x + x])) * facing * solid;
        }
    }
    return sum;
}

}   // namespace

int main()
{
    SpaceSky sky = {.to_sun = glm::normalize(glm::vec3(0.3f, 0.8f, 0.5f)), .sun = 4, .to_planet = glm::normalize(glm::vec3(0.2f, -0.6f, -0.7f)), .planet_degrees = 60, .stars = 0, .nebulae = 0};
    EnvironmentData e;
    expect(environment_build_space(sky, e) && e.size.x == 1024, "it is made");
    // Its mean light over its disc, seen from here, tells what a plate must get: the picture may lose nothing.
    glm::dvec3 mean(0);
    int count = 0;
    const glm::vec3 side = glm::normalize(glm::cross(sky.to_planet, glm::vec3(0, 1, 0))), over = glm::cross(side, sky.to_planet);
    for (int i = 0; i < 400; ++i) {
        for (int k = 0; k < 400; ++k) {
            const glm::vec2 at = (glm::vec2(i, k) + 0.5f) / 200.0f - 1.0f;
            if (glm::dot(at, at) >= 1) continue;
            const float s = 0.525f;             // sine of half its width, 30 degrees, and 5 % for its air. What is even here is even in cosine times solid angle
            const glm::vec2 p = at * s;
            mean += glm::dvec3(space_light(sky, p.x * side + p.y * over + std::sqrt(1 - glm::dot(p, p)) * sky.to_planet));
            ++count;
        }
    }
    const glm::dvec3 want = mean / double(count) * 3.14159265358979 * 0.525 * 0.525, got = on_plate(e, sky.to_planet);
    std::printf("on a plate that faces the planet: %.4f %.4f %.4f, its disc says %.4f %.4f %.4f\n", got.x, got.y, got.z, want.x, want.y, want.z);
    for (int c = 0; c < 3; ++c) expect(std::abs(got[c] / want[c] - 1) < 0.02, "the planet lights as much as its disc says");
    expect(want.y > 0.02 * 4 && want.y < 0.35 * 4, "that is a sensible share of the sun's light");
    expect(glm::length(on_plate(e, -sky.to_planet)) < 1e-4 * glm::length(got), "whatever faces away gets nothing but the stars");

    // The small picture that is made anew while one travels gives a plate the same light, and that of a moon beside it.
    SpaceBodies bodies = bodies_of(sky);
    EnvironmentData small;
    expect(space_light_of(bodies, space_behind(sky), small) && small.size.x == kSpaceLightWide, "a small one is made");
    const glm::dvec3 again = on_plate(small, sky.to_planet);
    for (int c = 0; c < 3; ++c) expect(std::abs(again[c] / got[c] - 1) < 0.03, "the small picture lights as the large one does");
    bodies.all.push_back({.to = -sky.to_planet, .half = 0.02f, .ground = Ground::Ice, .air = 0});
    bodies.to_sun = sky.to_planet;                  // full, seen from here
    expect(space_light_of(bodies_checked(bodies), space_behind(sky), small), "with a moon");
    const double moon = on_plate(small, -sky.to_planet).y, full = 4 * 0.61 * (2.0 / 3) * 0.02 * 0.02;      // a white ball that is lit from here throws back two thirds of what a plate would
    std::printf("a moon of two degrees gives %.6f, the calculation says %.6f\n", moon, full);
    expect(std::abs(moon / full - 1) < 0.05, "a moon that is hardly wider than a texel gives as much as it has to");

    // Light that is thrown back once more: a plate in its own shadow gets it, one that faces the sun less of it, and nobody else notices.
    SpaceBodies dusty = {.to_sun = {0, 1, 0}, .sun = 3, .all = {}, .scattered = {0.01f, 0.02f, 0.03f}};
    expect(space_light_of(bodies_checked(dusty), std::vector<glm::vec3>(size_t{kSpaceLightWide} * kSpaceLightWide / 2, glm::vec3(0)), small), "with scattered light");
    const glm::dvec3 shade = on_plate(small, {0, -1, 0}), lit = on_plate(small, {0, 1, 0});
    const double pi = 3.14159265358979;             // of a + b cos over a half sphere, times the cosine: pi (a + 2/3 b)
    expect(std::abs(shade.y / (0.02 * pi * (0.65 + 0.35 * 2 / 3)) - 1) < 0.01 && std::abs(lit.y / (0.02 * pi * (0.65 - 0.35 * 2 / 3)) - 1) < 0.01 && std::abs(shade.z / shade.x - 3) < 0.02, "scattered light, most of it into the shade");

    const auto edge = [&](float degrees_towards_sun) {      // a look at the planet, so far from its middle towards the side of the sun
        const glm::vec3 to = glm::normalize(sky.to_sun - glm::dot(sky.to_sun, sky.to_planet) * sky.to_planet);
        const float a = glm::radians(degrees_towards_sun);
        return space_light(sky, std::cos(a) * sky.to_planet + std::sin(a) * to).y;
    };
    expect(edge(24) > 0.03f && edge(40) == 0, "bright where the sun shines, black beside it");
    sky.to_sun = sky.to_planet;
    expect(space_sun_hidden(sky) && edge(0) < 1e-3f, "from behind one sees its night, and no sun");
    sky.to_sun = -sky.to_planet;
    expect(!space_sun_hidden(sky) && !space_sun_hidden({.to_sun = {0, 1, 0}, .to_planet = {0, 1, 0}, .planet_degrees = 0}), "without a planet before it the sun shines");
    const SpaceSky odd = space_sky_checked({.to_sun = glm::vec3(NAN), .sun = NAN, .to_planet = {0, 0, 0}, .planet_degrees = 1e9f, .stars = -3});
    expect(odd.to_sun == glm::vec3(0, 1, 0) && odd.sun == 0 && odd.to_planet == glm::vec3(0, -1, 0) && odd.planet_degrees == 170 && odd.stars == 0, "odd numbers become sensible ones");
    // Kept on the disk: the same again, also when somebody has damaged the file.
    const std::filesystem::path folder = "nebulae-test";
    std::filesystem::remove_all(folder);
    const std::vector<uint32_t> map = nebula_map({}, 64);
    expect(nebula_map_kept({}, 64, folder) == map && nebula_map_kept({}, 64, folder) == map, "made once, and read again");
    for (const auto& file : std::filesystem::directory_iterator(folder)) {
        std::fstream f(file.path(), std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(200);
        f.put('x');
    }
    expect(nebula_map_kept({}, 64, folder) == map, "a damaged file is made anew");
    expect(nebula_map_kept({.nebulae = 2}, 64, folder) != map, "others have a file of their own");
    std::filesystem::remove_all(folder);
    if (g_failures == 0) std::printf("space is as it should be\n");
    return g_failures ? 1 : 0;
}
