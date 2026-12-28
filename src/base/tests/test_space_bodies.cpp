// Bodies in the sky, as numbers: how large a moon looks, in which order they are drawn, how a sun sets behind one.
#include "base/space_bodies.h"

#include <cmath>
#include <cstdio>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}
SkyBody at_angle(float degrees, float half_width)       // so far beside the sun, which stands straight ahead
{
    SkyBody b;
    b.to = {std::sin(glm::radians(degrees)), 0, -std::cos(glm::radians(degrees))};
    b.half = std::sin(glm::radians(half_width));
    return b;
}

}   // namespace

int main()
{
    // Beside the sun's distance, where 32 bits have 16 km between two numbers.
    const glm::dvec3 from = {1.5e11, -3e9, 7e10};
    const SkyBody moon = body_seen(from, from + glm::normalize(glm::dvec3(1, 2, -3)) * 384.4e6, 1737.4e3);
    expect(std::abs(2 * glm::degrees(std::asin(moon.half)) - 0.518f) < 0.001f, "the moon is half a degree wide");
    expect(glm::distance(moon.to, glm::normalize(glm::vec3(1, 2, -3))) < 1e-6f, "and stands where it is");
    const SkyBody low = body_seen({0, 6571e3, 0}, {0, 0, 0}, 6371e3);
    expect(std::abs(1 / low.half - 6571.0f / 6371) < 1e-6f && low.to == glm::vec3(0, -1, 0), "from 200 km above a ground");
    expect(body_seen({0, 1, 0}, {0, 0, 0}, 10).half < 1 && body_seen({0, 0, 0}, {0, 0, 0}, 10).half == 0, "from inside, and from its very middle");

    constexpr float kSun = 0.0047f;                     // sine of half the sun's width: 0.27 degrees
    const auto left = [&](float degrees, float half_width) { return sun_left({.to_sun = {0, 0, -1}, .all = {at_angle(degrees, half_width)}}, kSun); };
    expect(left(31, 30) == 1 && left(29, 30) == 0 && std::abs(left(30, 30) - 0.5f) < 0.03f, "it sets behind a planet: all, half, nothing");
    bool falls = true;
    for (float a = 30.3f; a > 29.7f; a -= 0.01f) falls &= left(a - 0.01f, 30) <= left(a, 30);
    expect(falls, "and never comes back while it sets");
    const float small = left(0, 0.027f);
    expect(small > 0.985f && small < 0.995f, "a moon a tenth as wide as the sun hides a hundredth of it");
    expect(sun_left({.to_sun = {0, 0, -1}, .all = {}}, kSun) == 1, "nobody there");
    const auto through = [&](float degrees, float air) { SkyBody b = at_angle(degrees, 30); b.air = air; return sun_through({.to_sun = {0, 0, -1}, .all = {b}}, kSun); };
    const glm::vec3 dusk = through(30.4f, 1), high = through(40, 1);
    expect(dusk.x > 2 * dusk.z && dusk.x > 0.2f && high.z > 0.99f && through(30.4f, 0) == glm::vec3(1), "it turns red in the air, and only there");

    SpaceBodies many = {.to_sun = glm::vec3(NAN), .sun = NAN, .all = {}};
    for (int i = 0; i < 20; ++i) {
        many.all.push_back(at_angle(static_cast<float>(i * 9), static_cast<float>((i * 7) % 20) + 0.5f));
        many.all.back().away = static_cast<float>((i * 11) % 20) * 1e8f;
    }
    many.all.push_back({.to = glm::vec3(NAN), .half = NAN}), many.all.push_back({.half = 7, .seed = INFINITY, .tint = glm::vec3(NAN), .was = glm::vec3(NAN), .half_was = 0.2f});
    const SpaceBodies checked = bodies_checked(many);
    bool sorted = true, sound = checked.to_sun == glm::vec3(0, 1, 0) && checked.sun == 0;
    for (size_t i = 0; i < checked.all.size(); ++i) {
        const SkyBody& b = checked.all[i];
        sorted &= i == 0 || checked.all[i - 1].away >= b.away;
        sorted &= b.half > std::sin(glm::radians(11.0f));       // the twelve smallest are left out
        sound &= b.half > 0 && b.half < 1 && std::abs(glm::length(b.to) - 1) < 1e-5f && std::isfinite(b.seed) && b.tint.x >= 0 && b.half_was > 0 && std::abs(glm::length(b.was) - 1) < 1e-5f;
    }
    expect(checked.all.size() == kMostBodies && sorted && sound, "of too many the largest stay, the farthest first, and odd numbers become sensible ones");
    // A small moon before its large planet: looking smaller does not make it farther away.
    const SpaceBodies pair = bodies_checked({.all = {body_seen({}, {0, 0, -2e7}, 1e5), body_seen({}, {0, 0, -1e8}, 6e7)}});
    expect(pair.all.size() == 2 && pair.all[0].half > pair.all[1].half, "a moon is drawn over its planet");
    if (g_failures == 0) std::printf("bodies stand where they are\n");
    return g_failures ? 1 : 0;
}
