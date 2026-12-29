#include "scenes/space/cockpit.h"
#include "scenes/space/steering.h"

#include <algorithm>
#include <cmath>

using glm::vec3;

// book-begin: screens
// The same numbers as SCREENS in tools/space/cockpit.py: middle, width, height. Each looks at the eyes.
Glass screen_glass(Screen screen)
{
    constexpr struct { vec3 at; float wide, high; } kScreens[] = {{{0, 0.765f, -4.700f}, 0.330f, 0.190f}, {{-0.345f, 0.780f, -4.640f}, 0.245f, 0.190f}, {{0.345f, 0.780f, -4.640f}, 0.245f, 0.190f},
                                                                  {{-0.545f, 0.700f, -4.180f}, 0.150f, 0.115f}, {{0.545f, 0.700f, -4.180f}, 0.150f, 0.115f}};
    const auto& s = kScreens[std::min(static_cast<size_t>(screen), std::size(kScreens) - 1)];
    const vec3 n = glm::normalize(vec3(kEyes) - s.at), right = glm::normalize(glm::cross(vec3(0, 1, 0), n)), up = glm::cross(n, right);
    return {s.at + 0.0046f * n, right * s.wide * 0.5f, up * s.high * 0.5f};
}
// book-end: screens

StickAndThrottle hands(const CockpitState& s)
{
    const glm::mat4 stick = glm::translate(glm::mat4(1), vec3(0.500f, 0.668f, -4.470f)) * glm::mat4_cast(glm::quat(vec3(0.24f * s.turn.x, 0.10f * s.turn.y, 0.20f * std::clamp(s.turn.z + 0.7f * s.turn.y, -1.0f, 1.0f))));
    const glm::mat4 throttle = glm::translate(glm::mat4(1), vec3(-0.500f, 0.668f, -4.470f)) * glm::mat4_cast(glm::quat(vec3(0.50f - 0.92f * std::clamp(s.throttle, 0.0f, 1.0f), 0, 0)));
    return {stick, throttle};
}

// book-begin: beam-turns
vec3 beam_turns_at(vec3 barrel, vec3 end)
{
    constexpr float kAhead = 0.7f, kBeside = 1.6f;              // metres from the eyes: outside of the canopy, and of a picture that is twice and a half as wide as high
    const vec3 eyes = vec3(kEyes);
    const float z = eyes.z - kAhead, share = end.z < z && barrel.z > z ? (barrel.z - z) / (barrel.z - end.z) : 0.5f;
    vec3 at = glm::mix(barrel, end, share);
    const float side = barrel.x < 0 ? -1.0f : 1.0f;
    at.x = side * std::max(side * at.x, kBeside);
    return at;
}
// book-end: beam-turns

std::vector<FreeLamp> cockpit_lamps(const CockpitState& s)
{
    std::vector<FreeLamp> out;
    if (s.power > 0) {
        for (const Screen k : {Screen::Middle, Screen::Left, Screen::Right}) {
            const Glass g = screen_glass(k);
            const vec3 n = glm::normalize(glm::cross(g.right, g.up));
            out.push_back({.place = g.middle + 0.03f * n, .radius = 0.05f, .light = s.power * 0.34f * vec3(0.30f, 0.66f, 1.0f), .ahead = n, .cone = 85, .edge = 30});
        }
        // Behind the head, for whoever looks for a switch.
        out.push_back({.place = {0, 1.54f, -3.60f}, .radius = 0.04f, .light = s.power * 0.80f * vec3(1.0f, 0.80f, 0.58f), .ahead = {0, -1, -0.45f}, .cone = 75, .edge = 25});
    }
    if (s.alarm > 0.5f) {                                       // it swells and fades, once in a second
        const auto beat = static_cast<float>(0.5 + 0.5 * std::sin(6.2831853 * 1.1 * s.clock));
        out.push_back({.place = {0, 1.53f, -4.52f}, .radius = 0.03f, .light = (s.alarm * 2 - 1) * beat * beat * 2.4f * vec3(1, 0.07f, 0.03f), .ahead = {0, -1, 0.2f}, .cone = 88, .edge = 40});
    }
    return out;
}
