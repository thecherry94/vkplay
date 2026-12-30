// Suns' planets and moons as somebody sees them who travels between them: in which direction each stands, how large it looks, what its ground is like. Whoever steers a scene works that
// out with 64 bits and says it anew in every frame; from a distance of 780 million kilometres to one of 200 it is the same few numbers.
//
//     SpaceBodies seen = {.to_sun = ..., .sun = 3};
//     seen.all.push_back(body_seen(ship, moon.place, moon.radius));       // and .ground, .seed, ...
//     stage.bodies(seen);                                                 // once a frame
#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

enum class Ground : uint8_t {
    Seas,       // continents, clouds, towns at night
    Rock,       // craters, no air as a rule
    Gas,        // bands that storms have stirred
    Ice,        // pale, with cracks
};

struct SkyBody {
    glm::vec3 to = {0, -1, 0};          // its middle, a direction of length 1
    float half = 0;                     // the sine of half its width: its radius over the distance to its middle. Below 1: nobody is inside
    float away = 0;                     // metres to its middle: the nearer one hides the farther
    Ground ground = Ground::Seas;
    float seed = 0;                     // another number, another world
    glm::vec3 axis = {0, 1, 0};         // it turns around this one; its bands and its ring lie across it
    float ring = 0;                     // strength; 0: none
    float air = 1;                      // how much of it, 1: as today's planet; 0: none
    glm::vec3 tint = glm::vec3(1);      // of its ground
    glm::vec3 was = {0, 0, 0};          // `to` and `half` a frame ago; 0: nobody knows, and then it has not moved
    float half_was = 0;
};
constexpr uint32_t kMostBodies = 8;

struct SpaceBodies {
    glm::vec3 to_sun = {0, 1, 0};
    float sun = 3;                      // what arrives from it on a surface that faces it
    std::vector<SkyBody> all;
    // What everything around throws back once more, hulls, dust, thousands of lamps: a soft light that nobody sees in the sky, most of it from away from the sun, so that a side in its own shadow has a shape. 0: none, as far out.
    glm::vec3 scattered = glm::vec3(0);
};

// A ball seen from `from`. From its inside it looks as from just above its ground.
SkyBody body_seen(const glm::dvec3& from, const glm::dvec3& middle, double radius);

// Odd numbers become sensible ones; the farthest first, since the nearer ones hide them; of too many the smallest are left out.
SpaceBodies bodies_checked(const SpaceBodies& wanted);

// The share of the sun's disc that no body hides: 1 beside all of them, 0 behind one. sun_half: the sine of half the disc's width.
float sun_left(const SpaceBodies& bodies, float sun_half);
// The same in colours: a sun that sets behind a planet with air turns red before it goes.
glm::vec3 sun_through(const SpaceBodies& bodies, float sun_half);

// As in shaders/space_eyes.slang (StoredBody).
struct StoredBody {
    glm::vec4 to;                       // w: half
    glm::vec4 was;                      // w: half_was
    glm::vec4 axis;                     // w: ring
    glm::vec4 tint;                     // w: air
    glm::vec4 more;                     // x: the ground, y: seed
};
StoredBody body_stored(const SkyBody& body);
