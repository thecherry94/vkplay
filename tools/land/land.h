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
    int per_shoot;                      // leaves
    float shoot;                        // length of a shoot
    float droop;                        // how far leaves hang, 0 to 1
    int shade;                          // tufts of large leaves inside each cloud: they make it dark there, and the sky stays outside
    float thick;                        // radius of the trunk
    int picture, tones, far_picture;    // the first of its leaves in the picture of all leaves, how many there are from sunny to shady, and that for afar
};
extern const TreeKind kLime, kOak, kBirch, kSpruce, kBush;

// A shoot stands in the sun, in half light or in the shade.
struct Shoot { mat4 at; int shape, light; };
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
    bool folded = true;                 // leaves have their outline; otherwise they are two triangles
    float share = 1;
    float thinnest = 0;                 // wood thinner than this is left out, radius in metres
    int most_sides = 12;
    bool from_afar = false;             // all leaves have one colour, that of the whole crown
};
extern const Detail kDetails[4];        // from the track, from the next field, from the other side of the valley, from the hills
std::vector<Part> tree_parts(const Tree& tree, const Detail& detail);
MeshData wood(const Tree& tree, const Detail& detail);
MeshData foliage(const Tree& tree, const Detail& detail);
MeshData shoot_mesh(const TreeKind& kind, int shape, int light, const Detail& detail, uint64_t seed);

// What a crown looks like in numbers: square metres of leaves above one of ground, and how much sky one sees through its middle from the side, 0 to 1.
struct CrownNumbers { size_t leaves; float leaf_area_index, sky; };
CrownNumbers crown_numbers(const Tree& tree, const Detail& detail);
bool write_tree(const std::string& name, const std::filesystem::path& dir);     // one of each detail in a row, to be looked at

// ---- Meadow (meadow.cpp) ----------------------------------------------------------------

// A square of meadow around the origin, `size` metres wide. Tufts stand up to its edge and lean over it, so squares side by side leave no gap.
enum class Sward { Tall, Flowers, Short, Count };
void sward(std::vector<Part>& parts, Sward kind, float size, uint64_t seed, float density = 1, int blade_pieces = 4);

// ---- The land ------------------------------------------------------------------------------------

// As water has made it (relief.cpp): 12.6 km on each side. x east, y south; metres.
float carved_height(vec2 at);
float gathered_water(vec2 at);          // square metres that drain through this place
bool write_map(const std::filesystem::path& dir);       // map.png: a picture from above, to choose a place

// From here on places are counted from the middle of our meadow (ground.cpp).
struct Beside { float across, along; };     // metres from the middle of the track, to its right > 0, and from its beginning
Beside beside_track(vec2 at);
vec2 on_track(float along, vec2& way);
float ground_height(vec2 at);
float track_height(vec2 at, const Beside& b);        // the same with its ruts
float wooded(vec2 at);                      // 0 open land to 1 wood
inline constexpr float kNearCover = 1600, kFarCover = 13400;    // metres that the pictures of the land from above are wide
void grounds();
void meadow();
void trees();
void rocks();
bool write_poses(const std::filesystem::path& dir);     // poses.txt: where to stand; walk.txt: a way along the track
void materials(bool of_a_tree = false);
bool write_pictures(const std::filesystem::path& out, bool all = true);

// ---- Trials (trial.cpp): the forms among which was chosen --------------------------------------

bool write_trial(const std::string& form, const std::filesystem::path& dir);

}   // namespace land
