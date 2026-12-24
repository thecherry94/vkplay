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

using alley::Hole, alley::Part, alley::Parts;
using alley::box, alley::plank, alley::rod, alley::pipe, alley::picture, alley::put, alley::anywhere, alley::kPi;
using glm::mat4, glm::vec2, glm::vec3;

inline ModelFile& file() { return alley::file; }
extern Rng dice;                                    // decides about the town; parts use alley::rng

// The plan. Streets are named from house to house.
inline constexpr float kPave = 0.112f;              // how high one stands beside a street, as in the lane
struct Street {
    const char* name;
    vec2 from, to;                                  // x and z of its two corners
};
inline constexpr float kWestB = -44, kSquareX0 = 24, kSquareX1 = 52, kSquareZ0 = -36, kSquareZ1 = -6;
inline constexpr float kLongX0 = 33.4f, kLongX1 = 42.6f, kLongEnd = -200;
inline constexpr float kBackZ0 = -98, kBackZ1 = -92, kWestX0 = -50, kWestX1 = -44;
inline constexpr float kTrainZ0 = -136, kTrainZ1 = -128, kTrainHigh = 6.6f;

// ---- Shapes ----------------------------------------------------------------------

// Twelve triangles whose texture is as large on every side; `uv`: metres it covers. For what is far or small.
MeshData cuboid(vec3 size, float uv = 1.0f);
// Four walls and a lid, open below and, if wanted, in front (+Z): from y = 0 up, centred in x and z.
MeshData shell(vec3 size, float uv, bool front = true, bool lid = true);
MeshData ball(float radius, int around = 10, int high = 6);
// A cloth that hangs from its upper edge, folded; its top left corner is at the origin, it hangs to -y.
MeshData curtain(float width, float height, int folds, float depth, uint32_t seed, vec2 uv0 = {0, 0}, vec2 uv1 = {1, 1});

// ---- Pictures --------------------------------------------------------------------

inline constexpr int kUprights = 8, kLongSigns = 8; // signs lit from behind: narrow and tall ones (1 : 4), and wide ones (4 : 1)
MeshData sign_picture(int number, float width, float height);        // number < kUprights: tall; from there on wide
inline constexpr int kBoards = 8;                   // painted boards, 4 : 1
MeshData board_picture(int number, float width, float height);
inline constexpr int kWindowPictures = 16;
MeshData window_picture(int number, float width, float height);
inline constexpr float kRoadWide = 5.6f, kRoadLong = 11.2f, kSettsWide = 11.2f;      // metres that the pictures of the ground cover
void materials();
bool write_textures(const std::filesystem::path& sources, const std::filesystem::path& out);

// ---- Parts, each stored once ---------------------------------------------------------

// Calls `make` the first time only.
int once(const std::string& name, const std::function<void(Parts&)>& make);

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

// Roofs. A gable of tiles covers width x depth, its ridge along x, its eaves at y = 0.
int tile_roof(float width, float depth, int tint);
float tile_roof_height(float depth);
enum class OnRoof { Tank, Cisterns, Stairhouse, Antenna, Dish, Vents, Coolers, Laundry, Garden, Shed, Skylight, Billboard, Pipes, Count };
int on_roof(OnRoof what, int variant);
vec2 on_roof_size(OnRoof what);

// ---- The streets --------------------------------------------------------------------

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
    int wall, back, roof, style, windows;           // numbers of tables in houses.cpp
    std::vector<int> shops;                         // of Shop, from left to right; empty: a bare wall
    bool open_left = false, open_right = false;     // stands at a corner
    bool signs = true, plain = false;               // plain: nobody comes near; only what one sees from above
    uint64_t seed = 0;
};
struct Placed {                                     // for the checks, and to see what may stand beside what
    House house;
    float height;
};
extern std::vector<Placed> houses;
float house(const House& h);                        // returns how high it is
void quarter();                                     // all of them

}   // namespace town
