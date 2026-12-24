#include "base/wind.h"

#include <algorithm>

// book-begin: wind-at
glm::vec2 wind_at(glm::vec2 strongest, double clock, float z)
{
    const float wave = wind_wave(static_cast<float>(std::fmod(std::max(clock, 0.0), 24.0)) + z / kGustWalks);
    return strongest * glm::smoothstep(0.1f, 0.7f, -wave);
}

void plumes_find_wind(std::vector<Plume>& plumes, const RainMap& map)
{
    for (Plume& p : plumes) p.outside = !map.squares.empty() && open_to_sky(map, p.base + glm::vec3(p.lean.x, p.height, p.lean.y));
}

std::vector<Plume> plumes_blown(std::vector<Plume> plumes, glm::vec2 strongest, double clock, uint32_t mistake)
{
    constexpr float kFollows = 0.3f;        // metres at the top, for each metre of height and each metre per second
    for (Plume& p : plumes) {
        if (p.outside || mistake == kBreakWindIndoors) p.lean += kFollows * p.height * wind_at(strongest, clock, p.base.z);
    }
    return plumes;
}

glm::vec2 rain_leans(glm::vec2 wind, uint32_t mistake)
{
    constexpr float kFalls = 8;             // metres per second, as in shaders/rain.slang
    return glm::vec2(0.045f, -0.02f) + (mistake == kBreakRainAgainst ? -wind : wind) / kFalls;
}
// book-end: wind-at
