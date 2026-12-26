// People who go round somebody who stands in their way, as people do, and who wait where they cannot.
//
// Where people walk follows from the clock alone (people.h). This adds what the clock cannot know: a visitor, such as the camera of somebody on foot. His place
// is noticed when somebody comes within a few steps of him, and remembered. From then on their way swings out around that place, by as much as is
// missing to pass him, and comes back. Footprints lie beside the way as far as the way does, and what is decided once stays: a print on which a foot stands, or
// to which one is on its way, never moves, because a detour only begins behind it.
//
// What if there is no room, or no time?
//   - He stands in a doorway or a gap that is too narrow: they stop before him, let their arms hang, look about, and wait until he is gone.
//   - He stands before them, nose to nose, or pushes against them: after a moment they step aside, on the spot, one foot after the other, and walk on past him. If there is no room
//     for that they go back a step or two, and then again. Nobody whom he pushes stands still for longer than three seconds.
//   - He runs across their way, or steps into it from the side: they stop, too, in the middle of a step, and go on when he is past. Nobody walks through him.
//   - He comes towards them, at a walk or a run: they work out where they will meet, and step aside there, some steps before. Whoever is run into from behind has not seen him.
//   - Whoever has waited is late. They catch up by walking a tenth faster than the others, and meanwhile those behind them go round them as well.
//   - Two who walk side by side go round him together, and wait for each other.
//   - He stands where somebody else stands, sits or turns: nothing happens. Those do not come towards him.
// All of it follows from the clock and from the visitor's way: the same two make the same film. While the clock stands, nothing here moves.
#pragma once

#include "base/people.h"

#include <glm/glm.hpp>

#include <vector>

// book-begin: going-round-numbers
// Metres, seconds.
constexpr float kSeesAhead = 5.0f;           // along the way: so far ahead somebody in the way is noticed
constexpr float kThinksAhead = 3.0f;         // seconds: so early somebody who comes towards them is noticed
constexpr float kPasses = 0.68f;             // from the middle of one to the middle of the other, when they pass
constexpr float kTouches = 0.52f;            // closer than that nobody comes: rather they stand still
constexpr float kBesideEachOther = 0.62f;    // two who walk together stay so far apart when one has to go round somebody
constexpr float kSwingsOut = 2.3f;           // metres along the way for each metre aside
constexpr float kStops = 0.4f;               // seconds until somebody stands
constexpr float kStepsAsideAfter = 0.35f;    // seconds of waiting, and how long each step to the side takes
constexpr float kSideStepTakes = 0.55f;
constexpr float kPushedWithin = 0.85f, kNearWithin = 1.3f;      // metres: closer than that he is a nuisance,
constexpr float kGoesBackAfter = 1.5f, kGoesBackLater = 2.2f;   //   and after so many seconds they go back,
constexpr float kGoesBackFor = 0.9f;         //   for so long,
constexpr float kGoesBackAt = 0.8f;          //   at this part of the speed they walk with
constexpr float kCatchesUp = 0.1f;           // of the speed that whoever is late walks faster
constexpr float kShortestSteps = 0.7f, kLongestSteps = 1.35f;    // of their usual length, on a detour
// book-end: going-round-numbers

struct GoingRound {
    std::vector<Going> each;                 // what people_poses is told
    struct Mind {
        float brakes = 0;                    // 0: walks, 1: stands
        double waits = 0;                    // seconds
        double back_until = -1e9;            // of the clock: they go back, and the clock of their legs with them
        float back = 0;                      // 0 to 1
        float still_speed = 0;               // of Going::still, per second
        int side = 0;                        // on which they passed last: whoever hesitates looks silly
        bool stops = false, at_once = false; // somebody is in their way now; and so close that the foot in the air stays there
        uint32_t with = kNoNode;             // whoever walks beside them, all the time: the two go round him together, and wait together
        double far_until = -1e9;             // before that nobody can have come close
    };
    std::vector<Mind> minds;
    double clock = -1e9;
    glm::vec3 was = {}, moves = {};          // the visitor's feet in the last step, and how fast they are
};
// `people` must stay where it is: its map is used.
GoingRound going_round(const People& people);

// `visitor`: the ground below him, for which visitor_below asks the map. nullptr: nobody is there, and those who are late catch up.
void going_round_step(GoingRound& round, const People& people, double time, const glm::vec3* visitor, uint32_t mistake = 0);

// Where somebody stands whose eyes are there. False: nobody could, such as a camera high above the street.
bool visitor_below(const People& people, glm::vec3 eyes, glm::vec3& ground);

// Deliberate mistakes (--set break=N).
constexpr uint32_t kBreakNobodyWaits = 905;      // whoever cannot go round walks on
constexpr uint32_t kBreakPrintsMove = 906;       // a detour may begin under a foot that stands
constexpr uint32_t kBreakThroughWalls = 907;     // nobody asks whether there is room
constexpr uint32_t kBreakAlwaysLate = 908;       // whoever has waited never catches up
constexpr uint32_t kBreakFrozen = 909;           // whoever stands nose to nose with him stays there: no step to the side, none back
