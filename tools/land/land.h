// What the parts of the scene generator "open land" share.
//
// Seen from above, x to the east and z to the south, in metres. A path comes up a slope through a meadow, passes a lime
// tree that stands by itself, and goes on to the edge where the land falls away to a valley. On the other side hills, one behind the
// other. How high the ground is, water has decided (relief.cpp); near the path it is ours (ground.cpp).
//
// A plant is made of parts that are stored once: shoots with their leaves, tufts of grass. A tree is its wood and a list of
// places for shoots; a piece of meadow is a list of places for tufts and flowers. Rays want each of them in one piece (docs/superpowers/research/plants.md),
// so the lists are worked out to triangles before the file is written.
#pragma once

#include "../mesh_builder.h"
#include "../model_file.h"

#include <glm/gtc/constants.hpp>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace land {

using glm::mat4, glm::vec2, glm::vec3;
inline constexpr float kPi = 3.14159265f;

ModelFile& file();

// ---- Shapes of plants (shapes.cpp) ---------------------------------------------------

mat4 frame(vec3 at, vec3 forward, vec3 up, float size = 1);      // +X becomes `forward`, +Y as near to `up` as it can be
vec3 anywhere_on_ball(Rng& rng);
// A flat strip along a curve, as wide as `width(t)` says and across `side(t)`. Seen from both sides; its texture runs from v = 0 at the root to 1 and from u0 to u1 across.
MeshData ribbon(const std::vector<vec3>& path, const std::vector<vec3>& sides, const std::vector<float>& widths, float u0, float u1);
// The same folded along its middle, which lies lower by `deep` times its width: a blade of grass, a leaf.
MeshData folded(const std::vector<vec3>& path, const std::vector<vec3>& sides, const std::vector<float>& widths, float deep, float u0, float u1);
void triangle(MeshData& m, vec3 a, vec3 b, vec3 c, vec2 ta, vec2 tb, vec2 tc);
void flat_normals(MeshData& m);         // each vertex gets the mean of its triangles

// ---- Trees (trees.cpp) -----------------------------------------------------------------

enum class Habit { Broad, Weeping, Conifer, Bush };
struct TreeKind {
    const char *name, *bark;            // a material
    Habit habit;
    float height, crown_from, radius;   // metres; the crown's lower edge, and how far it reaches
    float widest;                       // where it is widest, 0 at its lower edge to 1 at the top
    int lobes, tips;                    // boughs that carry a cloud of leaves each, and how many ends each of them has
    float lobe;                         // radius of such a cloud
    float leaf;                         // length of a leaf
    int outline;                        // of a leaf, a number of kOutlines in trees.cpp
    float stalk;                        // that a leaf hangs on
    int per_shoot;                      // leaves
    float shoot;                        // length of a shoot
    float droop;                        // how far leaves hang, 0 to 1
    int shade;                          // tufts of large leaves inside each cloud: they make it dark there, and the sky stays outside
    float thick;                        // radius of the trunk
    int picture, tones, far_picture;    // the first of its leaves in the picture of all leaves, how many there are from sunny to shady, and that for afar
};
extern const TreeKind kLime, kOak, kBirch, kSpruce, kBush, kApple;

// A shoot stands in the sun, in half light or in the shade.
struct Shoot { mat4 at; int shape, light; vec3 from = vec3(0); };        // from: of a tuft, the wood it hangs on
struct Tree {
    TreeKind kind;
    std::vector<vec3> nodes;            // of its wood; the first one is the foot
    std::vector<int> below;             // the node each has grown from, -1 for the foot
    std::vector<float> radius;
    std::vector<Shoot> shoots;
};
inline constexpr int kShapes = 16;      // different shoots of each kind; the last four are those tufts
Tree grow(const TreeKind& kind, uint64_t seed);

// How finely a tree is drawn. `share` of its leaves are kept and the others' area given to them, so that a crown stays as dense as it is
// (Cook and others, "Stochastic Simplification of Aggregate Detail", 2007).
struct Detail {
    bool folded = true;                 // leaves have their outline and hang on stalks; otherwise they are two triangles
    float fine_below = 0, folded_below = 0;     // metres above the ground: up to the first one stands so close that leaves are curled as well, and bark has ridges; above the second they are two triangles again
    float share = 1;
    float thinnest = 0;                 // wood thinner than this is left out, radius in metres
    int most_sides = 12;
    bool from_afar = false;             // all leaves have one colour, that of the whole crown
};
extern const Detail kDetails[4];        // from the track, from the next field, from the other side of the valley, from the hills
std::vector<Part> tree_parts(const Tree& tree, const Detail& detail);
MeshData wood(const Tree& tree, const Detail& detail);
// Leaves, and into `stalks`, if it is wanted, the twigs and stalks that they hang on. How the wind turns a leaf (base/sway.h) needs its corners in this order: the end of its stalk,
// its tip, and then the others.
MeshData foliage(const Tree& tree, const Detail& detail, MeshData* stalks = nullptr);
MeshData shoot_mesh(const TreeKind& kind, int shape, int light, const Detail& detail, uint64_t seed, bool fine = false, MeshData* stalks = nullptr);
float bark_height(vec2 uv);             // 0 in the furrows to 1 on the ridges; a metre each way, and it repeats (pictures.cpp)
inline constexpr float kBarkDeep = 0.014f;      // metres

// What a crown looks like in numbers: square metres of leaves above one of ground, and how much sky one sees through its middle from the side, 0 to 1.
struct CrownNumbers { size_t leaves; float leaf_area_index, sky; };
CrownNumbers crown_numbers(const Tree& tree, const Detail& detail);
bool write_tree(const std::string& name, const std::filesystem::path& dir);     // one of each detail in a row, to be looked at

// ---- Meadow (meadow.cpp) ----------------------------------------------------------------

// A square of meadow around the origin, `size` metres wide. Tufts stand up to its edge and lean over it, so squares side by side leave no gap.
enum class Sward { Tall, Flowers, Lush, Dry, Buttercups, Sorrel, Short, Count };
enum class Look { Close, Near, Far };       // from one metre, from the track, and from further away
void sward(std::vector<Part>& parts, Sward kind, float size, uint64_t seed, float density = 1, Look look = Look::Near);
// What grows by itself where wheels leave room for it, a hand's breadth wide. Beside: grass that hangs over towards +X, onto the track.
// Tall: what the mower and the cattle leave beside a stone or a trunk.
enum class Clump { Rye, Turf, Plantain, Clover, Dandelion, Beside, Tall, Count };
int clump_mesh(Clump kind, uint64_t any);          // one of a few of them, made when it is first asked for
MeshData clump(Clump kind, uint64_t seed);
MeshData strewn(uint64_t seed, int straws, int leaves, float radius);       // dry stalks and brown leaves that lie on the ground

// ---- The land ------------------------------------------------------------------------------------

// As water has made it (relief.cpp): 12.6 km on each side. x east, y south; metres.
float carved_height(vec2 at);
float gathered_water(vec2 at);          // square metres that drain through this place
std::vector<std::vector<vec2>> streams(float least);    // where at least so much of it runs, from springs downwards
bool write_map(const std::filesystem::path& dir);       // map.png: a picture from above, to choose a place

// From here on places are counted from the middle of our meadow (ground.cpp).
inline constexpr vec2 kPlace(-120, 720);    // on the carved land: a slope above the main valley
inline constexpr vec2 kHamlet(-95, -770), kLookout(-146, -892);      // the middle of the hamlet, and where one stands to look back from it
struct Beside { float across, along; };     // metres from the middle of the track, to its right > 0, and from its beginning
Beside beside_track(vec2 at);
vec2 on_track(float along, vec2& way);
float track_length();
float inside_meadow(vec2 at);               // metres to the edge of our meadow, outside it below 0
float from_people(vec2 at);                 // metres to the nearest place where somebody walks or stands
float from_ways(vec2 at);                   // likewise, but for what lies at one's feet: all of the track and the lookout count. Outside of our meadow it grows faster
inline constexpr float kFieldsReach = 110;  // so far from the ways fields are more than a picture
float ground_height(vec2 at);
float track_height(vec2 at, const Beside& b);        // of the track, with its ruts
float mesh_height(vec2 at);                 // of the triangles that are drawn. Coarse as they are far away, they are what things stand on
float wooded(vec2 at);                      // 0 open land to 1 wood
bool in_spruces(vec2 at);                   // a wood was planted here

// Fields: cells of a grid that lies askew, each with a crop, and rows along one of its sides.
enum class Crop { Meadow, Mown, Hay, Barley, Wheat, Maize, Count };
struct Acre {
    uint32_t number, neighbour;
    Crop crop;
    float edge;                             // metres to the neighbour, about
    float across;                           // metres across the rows
    bool hedge;                             // grows between the two
    bool crosses;                           // its rows run across those of most others
};
inline constexpr vec2 kRowsRun(0.90230f, 0.43110f);      // rows of most fields
inline constexpr float kSwathsApart = 8;             // of hay, in metres
Acre field_at(vec2 at);
inline constexpr vec3 kMeadowSheet(0.056f, 0.075f, 0.028f);      // of all six kinds together (sheet_color)
vec3 field_color(vec2 at);

inline constexpr float kNearCover = 1600, kFarCover = 13400;    // metres that the pictures of the land from above are wide
void grounds();
inline int g_ground_mesh = 0;               // which mesh of the file it is
MeshData track_mesh();
float on_track_mesh(const Beside& b);       // how high its triangles are there, for what lies on them

// ---- The track (track.cpp) ----------------------------------------------------------------------------

inline constexpr float kTrackWide = 3.2f, kTrackRepeats = 6.4f, kRut = 0.78f;      // its picture, in metres; how far from the middle its two ruts are
void track();                               // the track itself, stones, what lies on it, and what grows in it

// ---- Roads (road.cpp) ----------------------------------------------------------------------------------

// A country road of asphalt: its middle line (smooth() it first) and how wide the asphalt is, 4 to 5.5 metres. Say so before grounds(): fields, grass and the picture of the land from above
// keep away from it. on_foot: somebody walks there, so what lies on it and grows beside it is made for eyes close by. A road may begin or end on one that was there before.
void road(const std::vector<vec2>& way, float wide, bool on_foot = false);
const std::vector<vec2>& valley_road();     // the one through the hamlet, from west to east; it is always there
float beside_roads(vec2 at, float within = 1e9f);       // metres to the nearest rim, or `within` if there is none so close; on the asphalt below 0
void beside_walked_roads(float out, float step, const std::function<void(vec2 at, vec2 way)>& each);      // places on both sides of those on which somebody walks, `out` metres from the rim
float from_open_yards(vec2 at);             // to where people go in a yard that they may enter (farm.cpp)
float from_walked_roads(vec2 at);           // metres to the middle of the nearest one on which somebody walks
void roads();                               // lays all of them, with their verges
int gravel_mesh(uint64_t any);              // a handful of it (track.cpp)
MeshData river_stone(uint64_t seed, int fine);       // one that water has rolled round, its longest side 1; the part that is always in the ground is left out

// ---- Parts of farms, for whoever builds something beside a way (home.h) ------------------------------------------
//
// `tend(spot, low, high, what)` before grounds() keeps grass and fields away. A Spot is a place and a turn: +X to the right, +Z towards whoever looks at it. All of these find the ground by themselves:
//   fence(from, to)                        laths 1.1 m high between posts, grass below; at the end of a street, around a garden
//   garden_gate(at, turn, opens)           in a gap of kGate = 1.12 m that two fences leave
//   hedge(from, to, high)                  clipped, 0.7 m thick, 1.35 m high if nothing is said; between plots
//   bed(middle, length, kind)              1.1 m deep: lettuce, cabbage, onions, carrots, potatoes, beans on poles of 2.3 m
//   flower_bed(middle, length, tall)       0.85 m deep: peonies, larkspur and daisies, or low marigolds
//   washing_line(middle)                   7.6 m long and 1.9 m high, seven things on it; it wants 9 x 2 m of short grass
//   shed(spot, wide, deep)                 a roof of corrugated iron on posts, 3.3 m high at the wall behind it
//   build_barn(spot, kind)                 with a gate that stands open, 8 to 18 m wide; build_house(spot, kind): with its door, windows and gutters
// and these are meshes, to be placed with stand(name, mesh, spot.place({x, y, z})), their origin on the ground, their back at z = 0:
//   firewood(0 or 1) 2.4 x 1.5 x 0.35 m    against a wall      bench() 1.7 x 0.5 m                barrel() 0.6 m, below a downpipe      cans() 0.8 m
//   trailer() 2.7 x 2.0 m, bar 1.3 m       in a shed, a yard   compost() 1.3 x 1.3 m              flower_pot(0 to 3) 0.3 m
//   wire_pole(with a lamp?) 8.3 m high     its cable leaves at kCable, cable(a, b, sags) hangs one between two such places

// ---- What stands on it -----------------------------------------------------------------------------

// Things are collected and written together: a mesh and all its places.
void stand(const std::string& name, int mesh, const Place& place, float sways = 0);      // sways: how far it gives way to the wind
void all_stand();
glm::quat turned(float degrees);            // to the left, seen from above
MeshData strip(const std::vector<vec2>& way, float wide, int across, float step, const std::function<float(vec2, float)>& height);       // of a road or a brook; height(at, across)
std::vector<vec2> smooth(const std::vector<vec2>& points);

void meadow();                              // places.cpp
int short_grass(uint64_t any);              // a square metre of it, one of a few
void crops();                               // crops.cpp: fields beside the ways
Place on_slope(vec2 at, float size, float turn, float tall, vec2 lean = {});      // of a flat square laid on the ground: feet follow it, plants stay upright
void rocks();
MeshData boulder(uint64_t seed, int fine);     // about 1 m wide, round its origin
// Earth and tall grass around something that comes out of the ground, `reach` metres wide in each direction: soil has washed against it, and nobody mows there.
void settle(vec2 at, const std::function<float(float)>& reach, uint64_t seed);
void woods();                               // woods.cpp: trees, woods, hedges
int tree_for(const TreeKind& kind, float away, Rng& rng);    // a mesh of such a tree, as fine as it has to be from so far
float tree_sways(const TreeKind& kind, float away);
void valley();                              // valley.cpp: the hamlet, its road, brooks, bales of hay
bool clear_of_buildings(vec2 at, float margin);
bool clear_of_houses(vec2 at, float margin);        // of buildings, all that belongs to a farm, and roads
bool write_life(const std::filesystem::path& dir);      // farm.cpp: steam.txt, people.txt and hamlet.txt, a walk into it
// Sites for a town (world.cpp). Without begin_world there are none, and all of these do nothing.
void begin_world();
float with_sites(vec2 at, float height);        // the ground, flat where a quarter stands
float from_sites(vec2 at);                      // metres to the nearest one, 0 in it
bool clear_of_sites(vec2 at, float margin);
float road_on_land(vec2 at, float above);       // how high a road lies that is `above` the ground there: it begins as high as the street that it comes from
void site_lines(std::vector<float>& xs, std::vector<float>& zs);        // more lines for the grid of the ground
void site_rims();                               // gravel around each quarter
bool write_world(const std::filesystem::path& dir);
// A lake in the valley (lake.cpp). Without begin_lake there is none, and all of these do nothing.
void begin_lake();
float with_lake(vec2 at, float height);         // the ground: a bank of gravel, and a moraine that dams the valley
float on_moraine(vec2 at);                      // 0 to 1: a wood stands on it
bool under_water(vec2 at, float margin = 0.35f);        // or so little above it, metres, that nothing grows
vec3 lake_floor(vec2 at, vec3 color);
void lake_lines(std::vector<float>& xs, std::vector<float>& zs);        // more lines for the grid of the ground
float below_bank(vec2 at);
bool too_deep(vec2 at);                         // nobody sees the ground there
void lake();                                    // the water, its bank and its stones. After everything else: it takes away what would stand in it
bool write_lake(const std::filesystem::path& dir);      // water.txt, depths.png, poses.txt and walk.txt
bool write_poses(const std::filesystem::path& dir);     // poses.txt: where to stand; walk.txt: a way along the track
void materials(bool of_a_tree = false);
bool write_pictures(const std::filesystem::path& out, bool all = true, bool gravel = false);      // gravel: also what lies around a town, and at a lake

// ---- What covers the ground in squares (growing.cpp) --------------------------------

// Kinds: the first six of Sward, lawn, and then the crops from Mown to Maize.
inline constexpr int kGrowing = 12, kLawn = 6, kFirstCrop = 7;
struct GrownSize { float metres, density; Look look; int different; };
const char* grown_name(int kind);
vec3 sheet_color(int kind);                         // the light that a field of it gives back as a whole
GrownSize grown_size(int kind, int size);           // 0: all of it, from close by; 1 and 2: larger and thinner, from afar
std::vector<Part> grown_square(int kind, int size, int which, int wheel = 0);       // wheel: 1 or 2, one has gone beside its middle or at its edge
std::vector<Part> crop_square(Crop kind, float size, uint64_t seed, float density, int wheel = 0);       // crops.cpp
int grown_mesh(int kind, int size, int which, int wheel = 0);       // in the model, made when it is first asked for
// What the meadow is like at a place (places.cpp).
inline constexpr float kMeadowHigh[] = {0.78f, 0.71f, 0.86f, 0.48f, 0.62f, 0.71f};      // metres, of each kind on the whole
Sward growing_at(vec2 at);                  // in this very square metre
float meadow_height(vec2 at);               // metres, whatever kind it is: where two of them meet both are as high
vec2 laid_down(vec2 at);                    // which way rain and wind have laid it, in metres for each metre of height
bool write_growing(const std::filesystem::path& dir);       // growth.cpp: a small scene with such a map, for tests
bool write_growth(const std::filesystem::path& dir);        // land.growth, a map of all of it for the engine, and what `stand` has collected of small things. Before all_stand
void forget_standing(const std::function<bool(const std::string& name)>& which);
size_t forget_places(const std::function<bool(const Place& place)>& which);      // how many
void each_standing(const std::function<void(const std::string& name, int mesh, const Place& place, float sways)>& each);
bool write_field(int kind, int size, vec3 ground, const std::filesystem::path& dir);        // to measure how much light it gives back (tools/measure/canopy.py)

// ---- Trials (trial.cpp): the forms among which was chosen --------------------------------------

bool write_trial(const std::string& form, const std::filesystem::path& dir);
bool write_patch(const std::filesystem::path& dir);     // a small scene for tests of the wind

}   // namespace land
