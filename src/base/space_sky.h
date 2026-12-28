// What surrounds a ship: black, a planet that the sun lights from one side, and the faint light of all stars together. As a picture of light from all directions, like the
// night (night_sky.h), so rocks and hulls are lit by the planet as by anything else. The sun is not in it, since every surface sends its own ray there, and neither are single stars and the sun's
// disc: they are smaller than a texel, and are drawn over the finished picture (effects.h).
#pragma once

#include "base/environment.h"

struct SpaceSky {
    glm::vec3 to_sun = {0, 1, 0};       // of length 1, as is the next
    float sun = 3;                      // what arrives from it on a surface that faces it
    glm::vec3 to_planet = {0, -1, 0};
    float planet_degrees = 60;          // how wide it looks; 0: none
    float stars = 1;                    // strength of the light of all stars together
    bool operator==(const SpaceSky&) const = default;
};
SpaceSky space_sky_checked(const SpaceSky& wanted);

// The light that comes from direction d, of length 1.
glm::vec3 space_light(const SpaceSky& sky, glm::vec3 d);
// The planet stands before the sun.
bool space_sun_hidden(const SpaceSky& sky);
bool environment_build_space(const SpaceSky& sky, EnvironmentData& out);   // 2048 x 1024
