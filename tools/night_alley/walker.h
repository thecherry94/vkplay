// What the walk (walker.cpp) and the raincoat (raincoat.cpp) share.
#pragma once

#include "alley.h"

#include <algorithm>
#include <array>

namespace alley {

// ---- The skeleton ---------------------------------------------------------------
// Standing, looking along -Z, the right side at +X, feet on y = 0.
enum Bone { Hips, Spine, Chest, Head, RightArm, RightHand, LeftArm, LeftHand, LeftThigh, LeftShin, LeftFoot, LeftToes, RightThigh, RightShin, RightFoot, RightToes, CoatFrontLeft, CoatFrontRight, CoatBackLeft, CoatBackRight, HemFrontLeft, HemFrontRight, HemBackLeft, HemBackRight, kBones };

struct Rest {
    const char* name;
    int above;
    glm::vec3 at;
};
inline constexpr float kLegApart = 0.088f;
inline const std::array<Rest, kBones> kRest = {{
    {"hips", -1, {0, 0.905f, 0}}, {"spine", Hips, {0, 1.03f, 0.005f}}, {"chest", Spine, {0, 1.20f, 0.01f}}, {"head", Chest, {0, 1.47f, 0.005f}},
    {"right arm", Chest, {0.175f, 1.385f, 0.005f}}, {"right hand", RightArm, {0.250f, 1.135f, -0.020f}},       // from the elbow on
    {"left arm", Chest, {-0.175f, 1.385f, 0.005f}}, {"left hand", LeftArm, {-0.262f, 1.130f, 0.066f}},
    {"left thigh", Hips, {-kLegApart, 0.905f, 0}}, {"left shin", LeftThigh, {-kLegApart, 0.485f, 0}}, {"left foot", LeftShin, {-kLegApart, 0.085f, 0}}, {"left toes", LeftFoot, {-kLegApart, 0, -0.125f}},
    {"right thigh", Hips, {kLegApart, 0.905f, 0}}, {"right shin", RightThigh, {kLegApart, 0.485f, 0}}, {"right foot", RightShin, {kLegApart, 0.085f, 0}}, {"right toes", RightFoot, {kLegApart, 0, -0.125f}},
    {"coat, front left", Hips, {0, 0.93f, 0}}, {"coat, front right", Hips, {0, 0.93f, 0}}, {"coat, back left", Hips, {0, 0.93f, 0}}, {"coat, back right", Hips, {0, 0.93f, 0}},
    {"hem, front left", CoatFrontLeft, {0, 0.61f, 0}}, {"hem, front right", CoatFrontRight, {0, 0.61f, 0}}, {"hem, back left", CoatBackLeft, {0, 0.61f, 0}}, {"hem, back right", CoatBackRight, {0, 0.61f, 0}},
}};
inline const glm::vec3 kGrip(0.115f, 1.275f, -0.235f), kPocket(-0.215f, 0.935f, -0.055f);   // the hands
inline const glm::vec3 kHeel(0, -0.085f, 0.062f);                                           // seen from the ankle: where it touches the ground
inline constexpr float kHem = 0.365f;

inline float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); }

// ---- The raincoat -----------------------------------------------------------------
// How wide it is, to the side and to the front, below the waist.
glm::vec2 coat_size(float y);
// How much of it hangs on the four coat bones instead of the hips, and how
// much of that on the lower four: a knee pushes the cloth away, and below the
// knee it hangs down again.
float loose_coat(float y);
float lower_coat(float y);
// The share of one of them in a direction (x right, y back): 1 at its own corner, 0 at the next.
float corner_share(int corner, glm::vec2 direction);
inline constexpr float kCoatTone = 0.80f;   // in its picture: the coat's own colour
// All of it but the buttons, with places in its pictures; what it hangs on; where its back is.
MeshData raincoat();
Hold hold_coat(glm::vec3 p);
float coat_back(float x, float y);

// The way through the lane: a place on it, so many metres after the start, and where one looks there (degrees around Y).
glm::vec3 way_place(float metres);
float way_heading(float metres);
// The shape of a rubber boot around its ankle, on the ground at y = -0.085; `top`: how high it reaches.
float boot(glm::vec3 p, float top = 0.235f);

}   // namespace alley
