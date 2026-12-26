// Where the town ends in the larger world (make_land world): what stands between the backs of its last houses and the first field.
//
// Nobody plans such a place. Behind each house is a yard as deep as its owner could get, with a fence of what was at hand. Then comes a lane of gravel with garages and things that have no other
// place, then allotments, then a house or two, and then grass. outskirts.cpp says what stands where, yards.cpp has the parts that no farm needs.
#pragma once

#include "home.h"

namespace land {

// ---- Sites (world.cpp) ---------------------------------------------------------------------------------------

struct Site {
    vec2 middle;                            // of the quarter, on our land; places in a quarter are counted from here, x to the east, z to the south
    std::vector<vec2> road;                 // from its way out to our road
};
const std::vector<Site>& sites();           // none in the plain land
float street_height(size_t site);           // of the ends of its streets, in the world; its concrete lies 3 cm deeper
float floor_height(vec2 at);                // what one stands on: concrete, gravel or, everywhere else, the ground (mesh_height)

// ---- Parts (yards.cpp) ---------------------------------------------------------------------------------------------

void yard_materials();
// Their origin is on the ground, in the middle of their front unless something else is said; they look along +Z.
int hut(int which);                         // 0 to 3: of boards, 2.6 m wide and 2.1 deep, with a door and a window
int garage(int which);                      // 0 to 3: 2.95 m wide, 5.6 deep; its door at z = 0
inline constexpr float kGarageWide = 2.95f;
int container(int which);                   // 0 or 1: 6.06 x 2.44 m, its origin in its middle, its doors at +X
int pallets(int which);                     // 0 to 2: 2, 5 and 9 on each other, 1.2 x 0.8 m, origin in the middle
int water_tank();                           // a cube of a metre in a cage, on a pallet; origin in the middle
int crates(int which);                      // 0 or 1: some of them
int tyres(int which);                       // 0 or 1
int planks(int which);                      // 0 or 1: a pile 3.6 m long along X, its back at z = 0
int heap(int which);                        // 0 or 1: of gravel, 1.6 m to each side, origin in the middle
int foil_tunnel();                          // 5 m along Z, 2.4 wide, origin in the middle of its front
int dustbin(int which);                     // 0 or 1: on two wheels, its back at z = 0
// Panels of fences, 2.2 m along X from the left post, as picket_panel is.
enum class Barrier { Laths, Hedge, Iron, Boards, Slabs };
int panel(Barrier kind, int which);
void barrier(Barrier kind, vec2 from, vec2 to);
inline constexpr float kThicket = 11;
int thicket(int which);                     // 0 to 2: a hedge that nobody has cut for twenty years, 11 m along X, 2 to 3 m high, one object; for looks from afar
// On a wall that has no holes: their backs are in its plane, z = 0.
int back_door(int which);                   // 0 to 3: with its frame, a step and a small roof; origin on the ground
int back_window(int which);                 // 0 to 7: 1.0 x 0.95 m, origin in the middle of its lower edge
int climber(int which);                     // 0 or 1: a plant that has grown up it, 2.6 m wide and 3.6 high; origin on the ground
int tall_climber();                         // up to the eaves of a house of two floors: 6.4 m high, 3 m wide above and more below
int old_sign();                             // an advertisement that somebody has painted on a wall long ago, 5.0 x 3.4 m, origin in the middle of its lower edge
void paint_old_sign();                      // its picture
int trace_of_a_shed();                      // where the wall is lighter, since something has stood before it: 3.4 m wide; origin on the ground
int pipe_bracket();                         // holds a downpipe, and rust runs down from it
int boat();                                 // on a trailer, below a cover: 4.6 m along X, origin on the ground in its middle

// ---- What stands where (outskirts.cpp) --------------------------------------------------------------------------------

void outskirts();

}   // namespace land
