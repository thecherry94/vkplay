// What surrounds a ship: black, a planet that the sun lights from one side, and the faint light of all stars together. As a picture of light from all directions, like the
// night (night_sky.h), so rocks and hulls are lit by the planet as by anything else. The sun is not in it, since every surface sends its own ray there, and neither are single stars and the sun's
// disc: they are smaller than a texel, and are drawn over the finished picture (effects.h).
#pragma once

#include "base/environment.h"
#include "base/space_bodies.h"

struct SpaceSky {
    glm::vec3 to_sun = {0, 1, 0};       // of length 1, as is the next
    float sun = 3;                      // what arrives from it on a surface that faces it
    glm::vec3 to_planet = {0, -1, 0};
    float planet_degrees = 60;          // how wide it looks; 0: none
    float stars = 1;                    // strength of the light of all stars together
    bool ring = true;                   // of ice, around the planet
    float nebulae = 1;                  // how bright they are
    bool operator==(const SpaceSky&) const = default;
};
SpaceSky space_sky_checked(const SpaceSky& wanted);

// The light that comes from direction d, of length 1.
glm::vec3 space_light(const SpaceSky& sky, glm::vec3 d);
// The axis of the planet's ring.
constexpr glm::vec3 kRingAxis = {0.341f, 0.903f, 0.261f};
// The planet stands before the sun.
bool space_sun_hidden(const SpaceSky& sky);
bool environment_build_space(const SpaceSky& sky, EnvironmentData& out);   // 1024 x 512

// The same light again and again while one travels: a smaller picture, made in a few milliseconds by one thread. `behind`: what stars and nebulae send, from space_behind, once.
constexpr uint32_t kSpaceLightWide = 256;
std::vector<glm::vec3> space_behind(const SpaceSky& sky);
bool space_light_of(const SpaceBodies& bodies, std::vector<glm::vec3> behind, EnvironmentData& out);

// For eyes, who look at each pixel (shaders/space_eyes.slang): must match SpaceEyes there.
struct SpaceEyes {
    glm::vec4 to_sun;
    glm::uvec4 size;            // x: texels to a side of the map, y: how many bodies
    StoredBody bodies[kMostBodies];
};                              // and behind it the map
// The one planet of such a sky.
SpaceBodies bodies_of(const SpaceSky& sky);
constexpr uint32_t kNebulaTexels = 2048;        // to a side
// Clouds of gas that glow and of dust that hides them, over all directions folded into a square. 11, 11 and 10 bits a texel, roots of the light.
std::vector<uint32_t> nebula_map(const SpaceSky& sky, uint32_t side);
// The same from a file in this folder, if it has been made before: it takes seconds of all cores.
constexpr uint32_t kNebulaVersion = 1;
std::vector<uint32_t> nebula_map_kept(const SpaceSky& sky, uint32_t side, const std::filesystem::path& folder);
glm::vec3 nebula_light(const SpaceSky& sky, glm::vec3 d);
// The map and what the shader has to know, in one buffer; and `data` told where it lies, before it goes to the card. pixel: the angle that one covers, in radians.
bool space_eyes_upload(Gpu& gpu, const SpaceSky& sky, float pixel, EnvironmentData& data, GpuBuffer& out);
// Other bodies from this frame on: written in the frame's own commands, before anything of it looks at the sky. They have to be bodies_checked.
void space_eyes_say(VkCommandBuffer cmd, const GpuBuffer& eyes, const SpaceBodies& bodies);
