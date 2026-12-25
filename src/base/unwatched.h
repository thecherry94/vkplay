// Who need not be bent in this frame, because nobody could notice.
//
// Twenty people walk about in a town, and most of them behind the camera or
// round the next corner. Joints cost the processor little, vertices and
// structures cost the graphics card a tenth of a millisecond, wherever they are.
// So whoever is out of sight stays as they were: a statue, at the place where
// they were last seen. In the frame in which they could be seen again they are
// where they should be, and everything else knows how they have come.
#pragma once

#include "base/frustum.h"
#include "base/moving.h"

#include <vector>

// book-begin: onlooker
struct Onlooker {
    Frustum view;
    glm::vec3 place = {};
    glm::vec3 to_sun = {};                 // or to the moon; 0: neither shines
};
// Whoever is as near as that is always bent: lamps throw their shadow into the
// picture, and shop windows mirror them.
constexpr float kNoticedWithin = 20.0f;    // metres
// Whether anything in this box can be noticed: it is near or in view, its image in a puddle is, or its shadow.
bool could_notice(const Onlooker& who, glm::vec3 min, glm::vec3 max, int mistake = 0);
// book-end: onlooker

// Decides for each deformed object, after moving_step and moving_draws and before skinning_record. nullptr: all are bent.
void leave_unwatched(MovingScene& scene, const std::vector<ModelDraw>& draws, const Onlooker* who, int mistake = 0);

// What is left to do for the shader: the jobs of those who are bent.
std::vector<SkinJob> jobs_now(const MovingScene& scene, const std::vector<SkinJob>& all, uint32_t mistake = 0);

// Deliberate mistakes (--set break=N).
constexpr int kBreakStatuesSeen = 560;     // nobody looks whether the statue is in view, only whether the one it stands for would be
constexpr int kBreakWokenJump = 561;       // whoever wakes up has come from where the statue stood
constexpr int kBreakPuddlesForgotten = 562;    // what stands in puddles is not thought of
constexpr int kBreakShadowsForgotten = 563;    // nor how far a low sun throws a shadow
constexpr int kBreakNobodyWakes = 567;     // whoever has been left alone once stays a statue for ever
