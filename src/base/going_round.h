// People who go round somebody who stands in their way, as people do, and who wait where they cannot.
//
// Where people walk follows from the clock alone (people.h). This adds what the clock cannot know: a visitor, such as the camera of somebody on foot. His place
// is noticed when somebody comes within a few steps of him, and remembered. From then on their way swings out around that place, by as much as is
// missing to pass him, and comes back. Footprints lie beside the way as far as the way does, and what is decided once stays: a print on which a foot stands, or
// to which one is on its way, never moves, because a detour only begins behind it.
//
// What if there is no room, or no time?
//   - He stands in a doorway or a gap that is too narrow: they stop before him, let their arms hang, look about, and wait until he is gone.
//   - He runs across their way, or steps into it from the side: they stop, too, in the middle of a step, and go on when he is past. Nobody walks through him.
//   - Whoever has waited is late. They catch up by walking a tenth faster than the others, and meanwhile those behind them go round them as well.
//   - He stands where somebody else stands, sits or turns: nothing happens. Those do not come towards him.
// All of it follows from the clock and from the visitor's way: the same two make the same film. While the clock stands, nothing here moves.
#pragma once

#include "base/people.h"

#include <glm/glm.hpp>

#include <vector>

// book-begin: going-round-numbers
// Metres, seconds.
constexpr float kSeesAhead = 5.0f;           // along the way: so far ahead somebody in the way is noticed
constexpr float kPasses = 0.68f;             // from the middle of one to the middle of the other, when they pass
constexpr float kTouches = 0.52f;            // closer than that nobody comes: rather they stand still
constexpr float kSwingsOut = 2.3f;           // metres along the way for each metre aside
constexpr float kStops = 0.4f;               // seconds until somebody stands
constexpr float kCatchesUp = 0.1f;           // of the speed that whoever is late walks faster
constexpr float kShortestSteps = 0.7f, kLongestSteps = 1.35f;    // of their usual length, on a detour
// book-end: going-round-numbers

struct GoingRound {
    std::vector<Going> each;                 // what people_poses is told
    struct Mind {
        float brakes = 0;                    // 0: walks, 1: stands
        double waits = 0;                    // seconds
        int side = 0;                        // on which they passed last: whoever hesitates looks silly
    };
    std::vector<Mind> minds;
    double clock = -1e9;
    glm::vec3 was = {}, moves = {};          // the visitor's feet in the last step, and how fast they are
};
GoingRound going_round(const People& people, const FreeGround* ground);

// `visitor`: the ground below him. Somebody high above the street is in nobody's way: do not call it for them, or with a place that is far off.
void going_round_step(GoingRound& round, const People& people, double time, glm::vec3 visitor, uint32_t mistake = 0);

// Deliberate mistakes (--set break=N).
constexpr uint32_t kBreakNobodyWaits = 905;      // whoever cannot go round walks on
constexpr uint32_t kBreakPrintsMove = 906;       // a detour may begin under a foot that stands
constexpr uint32_t kBreakThroughWalls = 907;     // nobody asks whether there is room
constexpr uint32_t kBreakAlwaysLate = 908;       // whoever has waited never catches up
