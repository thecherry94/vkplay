// What the parts of the scene generator "the umbrella mender's lane" share:
// the plan of the lane, the file being written, and small helpers.
//
// Looking along -Z, the way the camera looks at first; x to the right:
//
//      z -21.5  ===== far houses: shop front, moon sign =====
//               cross street
//      z -16    +----------+                    +-----------+
//               | brick,   |   umbrellas on     | tiles,    |
//               | stairs   |   ropes overhead   | pole      |
//      z  -9.6  |          |                    +-----------+
//      z  -6.3  +----------+                    | umbrella  |
//               | noodle   | lanterns    sign > | mender    |
//      z  -3.9  | bar      |                    +-----------+
//      z  -0.8  +----------+                    | vending   |
//               | plaster, |     puddle         | machine,  |
//               | bicycle  |    umbrella        | shutter   |
//      z   6    +----------+===== gate =========+-----------+
//               x -2.2                           x 2.2
//
// The ground is flat; puddles and stones are in its pictures (textures.cpp).
#pragma once

#include "../mesh_builder.h"
#include "../model_file.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace alley {

inline constexpr float kPi = 3.14159265f;
inline constexpr float kHalf = 2.2f;                              // the houses stand at x = -kHalf and kHalf
inline constexpr float kNearEnd = 6.0f, kMouth = -16.0f;          // where the lane begins and meets the cross street
inline constexpr float kFoot = 0.112f;                            // where things stand on the paving beside the lane
inline constexpr float kFarWall = -21.5f, kCross = 11.0f;         // the houses across; half the length of that street
inline constexpr float kGroundWide = 5.5f, kGroundLong = 22.0f;   // what the ground's pictures cover

extern ModelFile file;
extern Rng rng;

using Parts = std::vector<Part>;

// Adds a mesh in its place, with normals.
void put(Parts& to, const char* material, MeshData mesh, const glm::mat4& where = glm::mat4(1), float crease = 60);
// Afterwards the random numbers go on as if nothing had been made meanwhile: for
// parts added later, so that they do not move every leaf in the lane.
struct SpareChance {
    Rng before = rng;
    ~SpareChance() { rng = before; }
};
inline constexpr glm::vec3 kSheet{0.72f, 0.72f, 0.70f};            // acrylic with tubes behind it, by day: so much of its picture's colour
glm::vec2 anywhere();                                             // a random offset for textures
MeshData box(glm::vec3 size, float bevel = 0.004f, float uv = 1.0f);
MeshData block(glm::vec3 size);                                   // twelve triangles, no more: for lamps
MeshData plank(glm::vec3 size, float bevel = 0.004f, float uv = 1.1f);   // the texture's planks and fibres run along v
MeshData rod(glm::vec3 a, glm::vec3 b, float radius, int sides = 8);
MeshData pipe(const std::vector<glm::vec3>& points, float radius, int sides = 8, int steps = 4);   // smooth bends
// The surface where `distance` is 0 (negative inside), for grown shapes; it must lie well inside the box.
MeshData grown(const std::function<float(glm::vec3)>& distance, glm::vec3 low, glm::vec3 high, float step);
// Distances for it, about right near the surface: a rod with round ends, a stretched ball, both of two bodies without a crease.
float capsule(glm::vec3 p, glm::vec3 a, glm::vec3 b, float ra, float rb);
float egg(glm::vec3 p, glm::vec3 centre, glm::vec3 radii);
float both(float a, float b, float soft);
MeshData disc(float radius, int sides);                           // faces +Y
MeshData ring(float radius, float thick, int around = 32, int sides = 6);   // around the Y axis

// A flat picture in the x-y plane, facing +Z, showing a part of its texture.
MeshData picture(float width, float height, glm::vec2 top_left = {0, 0}, glm::vec2 bottom_right = {1, 1});

// Side of the lane: 1 right, -1 left. A place on a house's front: x runs
// along the wall, y up, z out of the wall into the lane.
glm::mat4 on_wall(int side, float z, float y = 0, float setback = 0);

// Invented letters: strokes in a square of size 1 around the origin.
inline constexpr int kGlyphs = 14;
const std::vector<std::vector<glm::vec2>>& glyph(int number);
// Pictures for signs, as strokes in the same square.
std::vector<std::vector<glm::vec2>> umbrella_picture();
std::vector<std::vector<glm::vec2>> bowl_picture();
std::vector<std::vector<glm::vec2>> fish_picture();
// The strokes as glowing tubes in the x-y plane.
MeshData neon(const std::vector<std::vector<glm::vec2>>& strokes, float size, float radius);

// Where water stands: 0 dry .. 1 under water, and the ground's height in millimetres.
struct Wet {
    float height, water;
};
Wet wet_ground(float x, float z);

void materials();
void street();
void houses();
void shops();
void signs();
void things();
int crate(const std::string& colour, bool old, bool full);       // red, yellow, blue, green; full of bottles. crates.cpp
MeshData can(int kind, float radius, float high, int sides);           // eight kinds; material "cans"
void crate_materials();
void crate_pictures();
bool write_textures(const std::filesystem::path& sources, const std::filesystem::path& out);
bool write_sky(const std::filesystem::path& out);

// A wall in the frame of on_wall(): x0 .. x1 along the lane, holes in it, and
// behind its upper floors a dark body, so that nobody sees through the house.
struct Hole {
    float x0, x1, y0, y1;
};
inline constexpr Hole kAdvert = {8.75f, 11.25f, 0.80f, 3.05f};   // on the stair house, as on_wall() counts
struct House {
    glm::mat4 place;
    float x0, x1, height;
    const char* wall;
    float uv;                          // metres its texture covers
    std::vector<Hole> holes;
    const char* foot = nullptr;        // the material of its lowest 0.8 m, which the rain wets
    Hole painted = {};                 // no hole: a picture painted on the wall, its material covers it once
    const char* paint = nullptr;
};
void house(const char* name, const House& h);
enum class Pane { Dark, Curtain, Paper, Blind, Lamp };
// clear: real glass, and behind it a niche with things on the sill, in which the lit
// picture hangs. Otherwise the glass is a dark plate, and the picture hangs on it.
void window(const glm::mat4& where, const Hole& hole, Pane pane, const char* frame, int columns, int rows, bool sill = true, bool clear = false);

// What moves, only in night_alley_moving.gltf (wind.cpp). Each thing hangs from
// or turns about its own origin.
struct Sway {
    glm::vec3 blown;                   // where the wind carries its lower end
    float lean, swing, aside;          // degrees: with the wind, to and fro, and across
    int swings;                        // to and fro within 24 seconds, or up to two more
    bool one_way = false;              // there is something behind it
    bool together = false;             // in the rhythm of the thing before it
};
void sways(const std::string& name, int mesh, const glm::mat4& place, const Sway& s);
// A point that sways, to hang things from: file.node(..., pivot.node).
struct Pivot {
    int node;
    glm::mat4 place;
    std::function<glm::quat(float)> turn;   // out of its rest, for any time
};
Pivot sways_about(const std::string& name, const glm::mat4& place, const Sway& s);
// Hangs from such a point and does as it does, `late` seconds later and `more` times as far.
void follows(const std::string& name, int mesh, const glm::mat4& place, const Pivot& above, float late, float more);
struct Stop {
    float time, degrees;
};
void turns(const std::string& name, int mesh, const glm::mat4& place, glm::vec3 axis, const std::vector<Stop>& stops);
void write_movements();
void walker();   // last: starts a third file
void raincoat_pictures();
// Instead of `walker`: a real person, from files in `from`: person.fbx, walk.fbx and pictures (person_walks.cpp). Pictures go to `textures`.
struct PersonOptions {
    float step = 0.0165f;              // metres between two points of the coat as it is drawn,
    float fine = 0.011f;               // and as it falls
    int coat_joints = 150;
    float falls = 1000;                // seconds; from then on the coat keeps its shape: for trying things
    bool only_walk = false;            // checks how he walks, and stops
    uint32_t mistake = 0;              // deliberate ones: feet bend with the hips' part of the way (325), soles are not held (326)
};
bool person_walks(const std::filesystem::path& from, const std::filesystem::path& textures, const PersonOptions& options);

// Things that others place too.
int umbrella_mesh(const char* cloth, const char* trim, float longer = 0);     // open, its stick along -Y, the tip at the origin; no cloth: bare ribs; longer: metres of stick below them
void lantern(const glm::mat4& place, float wind);                 // hangs from the origin; `wind`: 1 as at the bar
extern std::vector<int> open_umbrellas;                           // meshes in five colours: red, mustard, teal, plum, cream; the tip is the origin
int stool_mesh();

}   // namespace alley
