// What the parts of the scene generator "the quarter around the mender's lane" share.
//
// The lane of tools/night_alley is one street of it, unchanged. Around it, seen from above, x to the right and
// z down, in metres:
//
//        x -50  -44                                33.4   42.6
//             |  |                                   | D  |                 z -200  the tower at its end
//             |  |                                   |    |
//             |  |            viaduct ===============|====|==============   z -132
//             |  |                                   |    |
//             |  +-----------------------------------+    |                 z  -98
//             |              F, a back street             |
//             |  +-----------------------------------+    |                 z  -92
//             |  |                                   |    |
//             |G |      houses behind houses         |    |
//             |  |                                   |    +---+
//             |  |                         +---------+        |             z  -36
//             |  +-------------------------+                  +-------
//             |     B, the cross street          square         E
//             |  +------------+ lane +-----+                  +-------
//             |  |            |      |     |                  |
//             |  |            +------+     +----------+  S +--+             z   -6
//             |  |
//
// A house is put together from parts: a ground floor that is a shop, a workshop or a closed shutter (fronts.cpp),
// windows (windows.cpp), balconies, signs (signs.cpp), a roof and what has gathered on it (roofs.cpp). The parts are
// stored once and placed often. Only the walls between them are made for each house (houses.cpp), so that no
// two houses need to have their windows in the same places.
#pragma once

#include "../night_alley/alley.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace town {

using alley::Hole, alley::Parts;
using alley::box, alley::plank, alley::rod, alley::pipe, alley::picture, alley::put, alley::anywhere, alley::kPi;
using glm::mat4, glm::vec2, glm::vec3;

inline ModelFile& file() { return alley::file; }
extern Rng dice;                                    // decides about the town; parts use alley::rng
extern bool in_a_world;                             // stands on a land that is another model (make_town --world): no hills, no ground to the horizon, and the southern street leads out

// The plan. Streets are named from house to house.
inline constexpr float kPave = 0.112f;              // how high one stands beside a street, as in the lane
inline constexpr float kSquareX0 = 24, kSquareX1 = 52, kSquareZ0 = -36, kSquareZ1 = -6;
inline constexpr float kLongX0 = 33.4f, kLongX1 = 42.6f, kLongEnd = -200;
inline constexpr float kBackZ0 = -98, kBackZ1 = -92, kWestX0 = -50, kWestX1 = -44;
inline constexpr float kTrainZ0 = -136, kTrainZ1 = -128, kTrainHigh = 6.6f;

// ---- Shapes ----------------------------------------------------------------------

// Twelve triangles whose texture is as large on every side; `uv`: metres it covers. For what is far or small.
MeshData cuboid(vec3 size, float uv = 1.0f);
// Four walls and a lid, open below and, if wanted, in front (+Z): from y = 0 up, centred in x and z.
MeshData shell(vec3 size, float uv, bool front = true, bool lid = true);
MeshData ball(float radius, int around = 10, int high = 6);
MeshData blade(float width, float height);          // a leaf: two triangles from y = 0 up, for materials that are seen from both sides
// What Blender has let fall (blender/crumpled.py): cloth, by its name in crumpled.txt.
bool read_crumpled(const std::filesystem::path& file);
MeshData crumpled(const std::string& name);
// A cloth that hangs from its upper edge, folded; its top left corner is at the origin, it hangs to -y.
MeshData curtain(float width, float height, int folds, float depth, uint32_t seed, vec2 uv0 = {0, 0}, vec2 uv1 = {1, 1});

// ---- Pictures --------------------------------------------------------------------

inline constexpr int kUprights = 36, kLongSigns = 16;       // signs lit from behind: narrow and tall ones (1 : 4), and wide ones (4 : 1)
MeshData sign_picture(int number, float width, float height);        // number < kUprights: tall; from there on wide
MeshData sign_ground(int number, float width, float height);         // only the colour of a wide one, for the rest of its board
inline constexpr int kBoards = 16;                  // painted boards, 4 : 1
MeshData board_picture(int number, float width, float height);
MeshData window_picture(int number, float width, float height);       // 16 of them
inline constexpr float kRoadWide = 5.6f, kRoadLong = 11.2f, kSettsWide = 11.2f;      // metres that the pictures of the ground cover
// Fronts of things on shelves: the first 32 are backs of books, tall and narrow, the others packets. A box of that size around
// the origin, whose sides have the colour of its front.
inline constexpr int kBooks = 32, kGoods = 64;
MeshData goods(int number, vec3 size);
void materials();
bool write_sky(const std::filesystem::path& out);
bool write_textures(const std::filesystem::path& sources, const std::filesystem::path& out);

// ---- Parts, each stored once ---------------------------------------------------------

// Calls `make` the first time only.
int once(const std::string& name, const std::function<void(Parts&)>& make);
int repainted(const std::string& name, int mesh, const char* from, const char* to);     // the same in another colour, also once
int streaked(int mesh, const std::vector<Streak>& streaks);                             // the mesh itself, which from now on leaves these on walls; also once
int combined(const std::string& name, const std::vector<int>& of);                      // several as one, also once; none of them is stored again

int lane_mesh(const std::string& name, size_t which = 0);      // one of the lane's own things, to be used again

// Stands in a hole of a wall: x along it, y up, z out of it; the wall's front is z = 0.
struct Front {
    int mesh;
    float width, height;                            // of the hole
    float depth;                                    // how far it reaches into the house
    bool lights = true;                             // the ground before it
};
enum class Shop { Noodles, Grocer, Laundry, Lamps, Books, Garage, Arcade, Chemist, Tea, Shutter, ShutterPair, Stairs, Bar, Door, Count };
Front front(Shop shop, int variant);
int front_variants(Shop shop);                      // so many of them differ

enum class Opening { Sliding, Narrow, Tall, Caged, Strip, Lattice, Count };
vec2 opening_size(Opening kind);
// fill: 0 dark, 1 to 4 dark with something behind the glass, 5 to 16 lit curtains, papers and blinds, 17 to 20 rooms one looks into
inline constexpr int kFills = 21, kFirstLit = 5, kFirstRoom = 17;
int window(Opening kind, int fill, int frame);

int balcony(int variant);                           // for an Opening::Tall; its slab is as high as the window's foot
int awning(int variant, float width);               // hangs on a wall, its upper edge at y = 0
int hung_sign(int number, int variant);             // stands out from a wall, its foot at y = 0; z out of the wall
int neon_sign(int number);                          // the same, of glowing tubes
int fascia(int number, bool lit, float width);      // a board flat on a wall, 0.62 m high, its middle at the origin
float sign_height(int variant);

int cooler();                                       // an air conditioner on its brackets, its back at z = 0
int meters(int variant);                            // boxes and pipes for a bare piece of wall
int bracket_lamp(int variant);                      // on a wall, shining down
int downpipe(float height);
int front_wires(int variant);                       // along 6 m of a wall, above the shops

// Roofs. A gable of tiles covers width x depth, its ridge along x, its eaves at y = 0. In two parts: one slope, which is
// placed twice, and the ridge with the gables.
int tile_slope(float width, float depth, int tint);
int tile_ridge(float width, float depth, int tint);
float tile_roof_height(float depth);
enum class OnRoof { Tank, Cisterns, Stairhouse, Antenna, Dish, Vents, Coolers, Laundry, Garden, Shed, Skylight, Billboard, Pipes, Terrace, Count };
int on_roof(OnRoof what, int variant);
vec2 on_roof_size(OnRoof what);

// ---- The streets --------------------------------------------------------------------

int vending(int variant);                           // its back at z = 0, 1.02 m wide
int signboard(int variant, bool lit);               // stands on the pavement, before a shop
// Notices, prices, stickers, litter (small.cpp). place: the middle of a front, or of a house, on the wall, z out of it.
void small_pictures();
void small_materials();
void dress_front(const mat4& place, Shop shop, int variant, float width);
void dress_wall(const mat4& place, float x0, float x1);        // a bare piece between two fronts
bool read_people(const std::filesystem::path& file);        // before small_things_in_the_street: whom nothing may stand in the way of
void small_things_in_the_street();
extern std::vector<vec3> standing;                  // what stands before the houses: x, z, and how much room it takes around that
extern std::vector<vec3> posts;                     // poles of concrete: x, z, and how they are turned
int sacks(int variant);
int tarpaulin(int variant);                         // over something that waits for the morning
int scooter(int variant);                           // its line on the ground at z = 0, along x
int garland(float length, int variant);             // bulbs on a wire along x
void passage(const mat4& place, float width, float depth);      // between two houses; z out of it
void wire(Parts& parts, vec3 a, vec3 b, float sag, float radius, int pieces = 12);
void grounds();
void furniture();
void square();
void train();
void far_town();

// ---- The houses ----------------------------------------------------------------------

struct House {
    mat4 place;                                     // x along the front, z out of it, y = 0 the ground
    float width, depth;
    int floors;                                     // with the ground floor
    int wall, roof, style, windows;                 // numbers of tables in houses.cpp
    std::vector<int> shops;                         // of Shop, from left to right; empty: a bare wall
    bool open_left = false, open_right = false;     // stands at a corner
    bool signs = true, plain = false;               // plain: nobody comes near; only what one sees from above
    uint64_t seed = 0;
};
extern int house_count;
struct ShopPlaced {
    int shop;                                       // of Shop
    vec2 stand;                                     // x and z of somebody who looks at it
    float yaw;
};
extern std::vector<ShopPlaced> shops_placed;
void house(const House& h);
void under_the_railway(const House& h);             // only its front and its walls: the railway is its roof
void quarter();                                     // all of them

}   // namespace town
