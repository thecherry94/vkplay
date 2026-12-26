// What people have built in the hamlet, for the parts of the generator that build it.
//
// A house is put together from parts: windows, a door, gutters, tiles for its ridge (parts.cpp). Each part is stored once and placed often. Only its walls, with
// holes where the windows go, and its roof are its own (houses.cpp). Around it lie a yard, a garden behind a fence, a meadow with fruit trees (farm.cpp).
#pragma once

#include "land.h"

#include <functional>
#include <string>
#include <vector>

namespace land {

// A place with axes of its own: +X to the right and +Z towards whoever stands before it, +Y up.
struct Spot {
    vec3 at;
    float turn;                             // degrees, to the left seen from above
    vec3 world(vec3 p) const { return at + turned(turn) * p; }
    vec2 ground(vec2 p) const { const vec3 w = world({p.x, 0, p.y}); return {w.x, w.z}; }
    Place place(vec3 p, float turns = 0, vec3 scale = vec3(1)) const { return {.at = world(p), .turn = turned(turn + turns), .scale = scale}; }
};

// Lower half of the picture of crops, after what crops.cpp takes: what grows in gardens.
inline constexpr int kLettuce = 9, kRedLeaf = 10, kCabbage = 11, kLeafGreen = 12, kDarkLeaf = 13, kGeranium = 14, kRose = 15;

// ---- Shapes and parts (parts.cpp) ------------------------------------------------------------------------

struct Kit {                                // what a part is made of
    std::vector<Part> parts;
    void add(const char* material, const MeshData& m, const mat4& by = mat4(1));       // its normals are there already
};
int once(const std::string& name, const std::function<void(Kit&)>& make);       // calls `make` the first time only

// From corner to corner. Wood runs along its longest side; `bevel` 0: twelve triangles, for what nobody comes close to. No two show the same piece of their picture.
MeshData bar(vec3 low, vec3 high, float bevel = 0, bool wood = true);
MeshData beam(vec3 from, vec3 to, float wide, float high, float bevel = 0);         // of wood, from one point to the other, `high` upright
MeshData pipe(const std::vector<vec3>& path, float radius, int sides = 8);
MeshData cloth(float wide, float high, float blown, uint64_t seed);                 // hangs from y = 0 down, held by pegs at its corners
MeshData recolored(MeshData m, int color, float from, float to);                    // a plant in one of the colours of crops.cpp, darker below

enum class Window { Tall, Small, Attic, Stable, Count };
vec2 window_size(Window kind);
inline constexpr int kBehind = 8;           // what one sees behind the glass, a picture each (house_pictures.cpp)
int window(Window kind, int behind, bool stone);       // stands in a hole of a wall: its origin is the middle of the hole's lower edge, in the plane of the wall
enum class Paint { Green, Brown, Blue, None };
int shutters(Window kind, Paint color);     // both of them, open
inline constexpr vec2 kDoor(1.14f, 2.52f);  // the hole
int front_door(Paint color);                // None: oak
int door_steps(int count);                  // a landing and steps down from it, its origin before the threshold
int porch();                                // a small roof above the door, at the wall
inline constexpr float kStep = 0.17f;
int vine();                                 // led along a gable of two floors and at least 8 m, its origin on the ground in the middle of it; the lower windows are 2.2 m to each side

int eaves_piece(float steep);               // the ends of three rafters below the eaves, with the iron that holds the gutter; its origin where the lower side of the roof leaves the wall, +Z out
inline constexpr float kEaves = 2.46f, kRidge = 2.07f;          // so long are pieces of the two
int gutter();                               // a metre of it along X, to be stretched
int gutter_end();
int downpipe_top();                         // from the gutter to the wall
int downpipe();                             // a metre of it, upright, to be stretched
int downpipe_foot();
int ridge_piece(const char* roof);
int chimney();                              // from 1 m below the ridge upwards
int snow_guard(float steep);                // 2 m of it
int dish();

int picket_panel(int which);                // 2.2 m of a fence along X, its origin on the ground at the left post
int picket_post(int which);
int picket_gate();                          // hangs on the left; 1.05 m wide
inline constexpr float kPanel = 2.2f;

int bench();
int firewood(int which);                    // 2.4 m along X, 1.5 m high, its back at z = 0
int barrel();
int washing_post();
float washing_wide(int which);              // metres of line that it takes
int washing(int which);                     // 0 to 9: sheets, towels, shirts and so on. Hangs from y = 0 if it is turned over (kHangs)
inline const glm::quat kHangs = glm::angleAxis(kPi, vec3(1, 0, 0));
int trailer();
int cans();                                 // a watering can and a bucket
int compost();                              // 1.2 m wide, of laths
int wire_pole(bool lamp);                   // of wood, for the current: its cable leaves at kCable, along X
inline constexpr vec3 kCable(0, 7.70f, 0.17f);
MeshData cable(vec3 a, vec3 b, float sags);    // four insulated wires twisted into one of 4 cm. Four thin ones were less than a third of a pixel wide and fell into dashes
int flower_box();                           // 1 m wide, on a window sill
int flower_pot(int which);
int lamp_at_door();
int letter_box();

enum class Bed { Lettuce, Cabbage, Onions, Carrots, Potatoes, Beans, Peony, Larkspur, Marigolds, Daisies, Nettles, Count };
int plant_in_bed(Bed kind, uint64_t any);
int flower_piece(int which, bool tall);     // likewise of a bed of flowers, 0.85 m deep
int planted_piece(Bed kind);                // all that grows on it
int bed_piece(int which);                   // 2 m of loosened soil along X, kBedWide deep
inline constexpr int kHedgeEnd = -1;
int hedge_piece(int which);                 // 1.5 m along X, 1.35 m high, its origin on the ground in its middle; kHedgeEnd: 0.22 m, and nothing follows on its +X side
int grass_row(int which, bool nettles);     // 1.5 m along X, for the foot of a wall
int washing_wires();                        // 7.6 m along X

// ---- Houses (houses.cpp) ------------------------------------------------------------------------------------

struct Hole { float x, y, w, h; };          // its lower edge's middle, and its size
struct RoofShape { float wide, deep, eaves, steep, over, verge, tooth = 0.016f; };       // the ridge along X; over, verge: how far it reaches beyond the walls; tooth: how much higher a row begins than it ends
inline constexpr float kThick = 0.15f;      // of a roof
void face(MeshData& m, const vec3 (&p)[4], const vec2 (&t)[4]);         // four corners, counter-clockwise from outside; two of them may be the same
MeshData wall(float half, float low, const std::function<float(float)>& top, const std::vector<Hole>& holes, float uv, vec2 offset);
MeshData tiles(const RoofShape& r, uint32_t seed);
void under_roof(Kit& kit, const RoofShape& r, const char* wood);
void along_the_roof(const Spot& s, const RoofShape& r, const char* roof, uint64_t seed, const std::vector<vec2>& pipes);       // gutters, ridge; pipes: x, and 1 for the front or -1 for the back
void plinth(Kit& kit, Rng& rng, float half, float low, float high, const mat4& by);

struct HouseKind {
    float wide, deep, eaves, steep;         // the ridge runs along X; heights from the floor of the house; steep: rise of the roof per metre
    const char *wall, *roof;
    bool stone;                             // frames of windows are of sandstone; otherwise of white plaster
    Paint shutters, door;
    bool boarded, porch;                    // whether its gables are boarded above the eaves; a small roof above the door
    int steps;                              // up to the door
    float door_at;                          // where on the front, in metres from the middle
    uint64_t seed;
};
struct BarnKind { float wide, deep, eaves, steep; const char* roof; float opens; uint64_t seed; };       // opens: one wing of its gate, in degrees
extern const HouseKind kHouses[7];
extern const BarnKind kBarns[3];
// Their front looks along +Z. Houses of one kind share their walls and their roof, but not what is seen in their windows.
void build_house(const Spot& s, const HouseKind& kind);
void build_barn(const Spot& s, const BarnKind& kind);
float door_height(const HouseKind& kind);   // of the floor above the ground before the steps

// ---- To be put anywhere (around.cpp) -----------------------------------------------------------------------------

// All of these stand on the ground as it is there, whatever its slope, and need no more than a place. `tend` tells grass and fields to stay away; say so before grounds().
enum class Ground { Wild, Lawn, Orchard, Yard, Bed, Built };
void tend(const Spot& s, vec2 low, vec2 high, Ground what);
Ground ground_at(vec2 at);                  // what people have made of it; Wild where they have not
inline constexpr float kGate = 1.12f, kBedWide = 1.10f;
void fence(vec2 from, vec2 to, bool last_post = true);          // laths, 1.1 m high, a post every 2.2 m or so, and what nobody can mow below it
void garden_gate(vec2 at, float turn, float opens);             // in a gap of kGate metres between two posts; it looks where +Z is and opens so many degrees to the inside
void hedge(vec2 from, vec2 to, float high = 1.35f);             // clipped, 0.7 m thick
void bed(const Spot& middle, float length, Bed kind);           // kBedWide deep, its rows along X
void flower_bed(const Spot& middle, float length, bool tall);   // 0.85 m deep, the tall ones behind; it is seen from +Z
void low_wall(vec2 from, vec2 to);                              // of sandstone with a slab on top, 1 m high
void washing_line(const Spot& middle);                          // 7.6 m along X, with seven things on it
void shed(const Spot& s, float wide, float deep);               // a roof of corrugated iron on posts, against a wall at z = 0

// ---- Farms (farm.cpp) ------------------------------------------------------------------------------------------

void farms();

// ---- The middle of the hamlet (church.cpp) ---------------------------------------------------------------------

inline constexpr vec2 kChurch(-118, -745);
inline constexpr float kChurchTurn = 8;
void build_church(const Spot& s);           // its floor 0.34 m above the ground
int churchyard_thing(int which);            // 0 to 3: gravestones, 4: a gate of iron between two pillars, 1.9 m from one to the other
int square_thing(int which);                // 0: a bench around a tree, 1: a trough, 2: a board for notices, 3: a shelter at the bus stop, 4: its sign
void wires();                               // the current for them, on poles along the road

void house_pictures();                      // house_pictures.cpp

}   // namespace land
