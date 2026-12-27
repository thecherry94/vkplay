// Somebody on foot: the camera walks, slides along walls, climbs kerbs and falls, instead of flying. Pure
// arithmetic, no Vulkan and no window. What is around comes in as answers to rays (world_ray.h), and those
// may be some frames old: they are places in the world, and a wall is where it is.
//
// In every frame, in this order:
//   walker_learn   the answers to the rays of an earlier frame, if there are any
//   walker_step    turns and moves, and puts the camera where the eyes are
//   walker_rays    the next questions
#pragma once

#include "base/camera.h"
#include "base/camera_path.h"
#include "base/world_ray.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

// book-begin: body
// Metres and seconds.
constexpr float kBodyHeight = 1.75f, kKneelingHeight = 1.20f;
constexpr float kEyeHeight = kBodyHeight - 0.10f;
constexpr float kBodyRadius = 0.30f;       // the near plane's corners are 0.155 away from the eye at 16:9
constexpr float kKneeRadius = 0.24f;       // and below the hips one is slimmer
constexpr float kStepUp = 0.35f;           // the highest step he takes without a jump
constexpr float kWalkSpeed = 1.6f, kRunSpeed = 4.2f;
constexpr float kJumpSpeed = 2.7f;         // upwards: 37 cm high
// book-end: body

// book-begin: questions
// In each of 32 directions: rays outwards at five heights, and rays that fall from the height of the head at
// eight distances. If one of those falls onto something that is too high to step on, such as a table or a rail,
// one more ray goes outwards next time, just below the height where that was, and finds its edge. One falls in
// the middle, and 41 go up from the height of the chest, to see where there is room for a head.
constexpr uint32_t kWalkerDirections = 32;
constexpr std::array<float, 5> kWalkerHeights = {0.40f, 0.70f, 1.05f, 1.40f, 1.65f};
constexpr std::array<float, 8> kWalkerRings = {0.06f, 0.12f, 0.18f, 0.24f, 0.30f, 0.38f, 0.50f, 0.68f};
constexpr uint32_t kWalkerUp = 1 + 8 + 16 + 16;
constexpr uint32_t kWalkerRays = kWalkerDirections * static_cast<uint32_t>(kWalkerHeights.size() + 1 + kWalkerRings.size()) + 1 + kWalkerUp;
// book-end: questions

struct Walker {
    glm::vec3 feet = {};
    glm::vec3 velocity = {};               // metres per second; y only while falling
    bool stands = false;
    float level = 0;                       // the highest thing that he stands on; on a ramp his feet are lower
    float tall = kBodyHeight;              // less while he kneels, or ducks where he has got in under something
    bool kneels = false;                   // because he wants to. Only then he climbs to where he cannot stand
    float thin = 0;                        // by so much his body is less wide, where it is narrow
    // Knees: how far the eyes are above or below where they belong, and how fast that changes.
    float eyes_off = 0, eyes_speed = 0;
    float in_air = 0;                      // seconds since the ground was left
    float wants_jump = 0;                  // seconds for which a press of the key still counts
    bool jumped = false, held_jump = false;
    bool waits = true;                     // nobody has pressed a key yet: the camera stays where somebody put it
    glm::vec3 safe[2] = {};                // where he stood lately; [1] is the older one
    bool has_stood = false;

    // What he knows of his surroundings.
    struct Wall {
        glm::vec2 centre, half;            // a short piece of it, seen from above
        float radius;                      // the closest the body's middle gets to it
        float soft;                        // the last part of that is soft: somebody who comes along
        float top;                         // if it is known how high it is: whoever jumps may get onto it
        float height;                      // where on it the ray was that found it
    };
    struct Ground {
        glm::vec2 at;
        float height, share;               // share: of the area around him that this one stands for
    };
    // Thin things, such as a post, a spoke, somebody's sleeve, slip between the rays from time to time. So he remembers them.
    // Without that he would be held up, get on, and be held up again. Forever what stays, as long as it is close, and for a
    // moment what can move.
    struct Memory {
        Wall wall;
        bool moves;
        double since, seen;                // for the first and the last time, by `clock`
    };
    std::array<Memory, 128> memory;
    uint32_t memory_count = 0;
    double clock = 0;                      // seconds since he began. A float would stand still after a day, and nobody be forgotten any more
    using Walls = std::array<Wall, kWalkerDirections * (kWalkerHeights.size() + 2) + 128>;
    Walls walls, moving;                   // what there is this time, and what he remembers
    glm::vec2 wants = {};                  // metres per second over the ground: what the keys say
    uint32_t wall_count = 0, moving_count = 0;
    std::array<Ground, kWalkerDirections * kWalkerRings.size() + 1> ground;
    uint32_t ground_count = 0;
    float ceiling = 1e9f;                  // the lowest thing above his head
    std::array<float, kWalkerDirections> edges = {};       // in each direction: the height at which to look for an edge; 0: there is none
    glm::vec2 asked_at = {};               // where he was when he asked for all this
    bool knows = false;                    // there has been an answer

    uint32_t mistake = 0;                  // a deliberate one, for tests
};

// Somebody begins to walk where the camera is. If there is ground below within reach of his feet he is standing there
// (or kneels), and the camera does not move until a key is pressed. Otherwise he falls.
Walker walker_begin(const CameraPose& pose);

// What he wants to know, at the place where he is now.
void walker_rays(const Walker& walker, std::span<WorldRay, kWalkerRays> out);

// `rays`: what he asked, from walker_rays, perhaps some frames ago. `hits`: one for each, in the same order.
void walker_learn(Walker& walker, std::span<const WorldRay, kWalkerRays> rays, std::span<const WorldHit> hits);

enum class WalkerFate {
    Fine,
    PutBack,        // he fell out of the world and is back where he stood last: the camera has jumped
    NoGround,       // he fell for just as long and has never stood anywhere: better fly
};
// Turns and moves for `dt` seconds. pose: the camera, moved to his eyes.
WalkerFate walker_step(Walker& walker, const FlyInput& input, CameraPose& pose, float dt);

// The keys somebody would press, at this moment, to be where a flight is (camera_path.h; its height does not matter),
// and to look where it looks. Runs if he has to.
FlyInput walker_follow(const std::vector<CameraKey>& way, float seconds, const CameraPose& pose);

// Deliberate mistakes.
constexpr uint32_t kBreakAnswersAreDistances = 580;    // a wall is as far from where he is now as it was from where he asked
constexpr uint32_t kBreakNoRamp = 581;                 // his feet are on the highest point below them
constexpr uint32_t kBreakSticks = 582;                 // whoever touches a wall stops
constexpr uint32_t kBreakPerFrame = 583;               // speed grows by the same share in every frame, however long that is
constexpr uint32_t kBreakWallsFirst = 584;             // what moves has the last word
constexpr uint32_t kBreakNoHeights = 585;              // walls are only what the rays to the sides meet
constexpr uint32_t kBreakStiffKnees = 586;             // the eyes stop with the feet
constexpr uint32_t kBreakNeverBack = 587;              // whoever falls out of the world goes on falling
constexpr uint32_t kBreakNoSidestep = 913;             // he only slides along whoever is in his way
