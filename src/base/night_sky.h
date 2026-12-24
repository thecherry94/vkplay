// The sky at night over a city, as a picture of light from all directions:
// blue and very dark above, the warm glow of street lamps on the horizon,
// clouds lit from below, stars. It becomes light like a photograph does,
// through the tables of environment.h. The moon is not in it: a scene has one
// strong light far away, by day the sun and by night the moon.
//
// Real nights are a million times darker than days. These numbers are not:
// they are chosen to go with lamps and signs whose light is around 1, and
// with the computed day, whose horizon is 1.
#pragma once

#include "base/environment.h"

struct NightSky {
    float clouds = 0.0f;         // 0: clear; 1: covered everywhere
    float city = 1.0f;           // strength of the city's light, on the horizon and under the clouds
    float city_azimuth = 180.0f; // where the city centre is, in degrees: 0 is +Z, 90 is +X, like the sun's
    float stars = 0.0f;          // their strength; 0: none
    bool land = false;           // below the horizon: false: one even colour; true: a town's far streets, in haze
    bool operator==(const NightSky&) const = default;
};
NightSky night_sky_checked(const NightSky& wanted);

// The picture, laid out as environment.h describes, twice as wide as high.
std::vector<glm::vec3> night_sky_image(const NightSky& sky, uint32_t width);

// The land around us, seen from 50 metres above it, for the part of such a picture that lies below
// the horizon: 0 trees and fields, 0.5 roofs, 1 light walls; the mean where it is too far away to tell. 0 above.
constexpr float kLandEye = 0.05f;   // kilometres
std::vector<float> land_image(uint32_t width);
bool environment_build_night(const NightSky& sky, EnvironmentData& out);   // 1024 x 512; with stars 2048 x 1024

// Light arriving from the full moon, for a surface that faces it.
glm::vec3 moon_light(float strength);

// Three colours that say how much light falls on a surface with no reflexes,
// for a renderer that does not follow paths. Put into the formula of
// sky.slang at its widest blur they give exactly the light on a floor, on a
// ceiling, and on walls (averaged over the compass).
struct SkyColours {
    glm::vec3 zenith, horizon, ground;
};
SkyColours sky_colours(const EnvironmentData& sky);
