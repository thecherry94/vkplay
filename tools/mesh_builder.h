// Shapes for the programs that generate models: bevelled boxes, turned
// bodies, tubes, sheets. Sizes in metres; counter-clockwise from outside.
// Generators leave the normals empty; finish() computes them.
#pragma once

#include "base/mesh.h"

#include <glm/gtc/matrix_transform.hpp>

#include <functional>
#include <vector>

// The same numbers on every machine, unlike the standard library's.
struct Rng {
    uint64_t state;
    explicit Rng(uint64_t seed) : state(seed * 0x9E3779B97F4A7C15ull + 1) { next(); }
    uint32_t next();
    float unit();                                   // 0 <= x < 1
    float in(float lo, float hi) { return lo + (hi - lo) * unit(); }
};

// Smooth noise, about -1 .. 1. `period` > 0 makes it repeat after so many
// units, for textures that tile.
float noise3(glm::vec3 p, uint32_t seed = 0);
float noise2(glm::vec2 p, int period_x, int period_y, uint32_t seed = 0);
float fbm2(glm::vec2 p, int period_x, int period_y, int octaves, uint32_t seed = 0);

inline glm::mat4 at(float x, float y, float z) { return glm::translate(glm::mat4(1), {x, y, z}); }
inline glm::mat4 turn(float degrees, glm::vec3 axis) { return glm::rotate(glm::mat4(1), glm::radians(degrees), axis); }
inline glm::mat4 turn_y(float degrees) { return turn(degrees, {0, 1, 0}); }

// Numbers from `from` to `to` about `size` apart, with all of `also` among them.
std::vector<float> steps(float from, float to, float size, std::vector<float> also = {});

void append(MeshData& to, const MeshData& mesh);
MeshData moved(MeshData mesh, const glm::mat4& by);
void displace(MeshData& mesh, const std::function<glm::vec3(glm::vec3)>& offset);

// Normals from the triangles, smooth across edges flatter than `crease`
// degrees. Large triangles count more, so flat sides stay flat next to a
// bevel and the bevel alone looks round.
MeshData finish(MeshData mesh, float crease = 60.0f);
// Only the normals; vertices keep their numbers.
void set_normals(MeshData& mesh, float crease = 60.0f);

enum class Grain { None, AlongU, AlongV };          // which way a wood texture's fibres run
struct BoxUv {
    float size = 1.0f;                              // metres one repetition covers
    Grain grain = Grain::None;                      // fibres follow the longest side
    glm::vec2 offset = {0, 0};
};
// Closed box around the origin with rounded edges. `cuts` splits the sides
// so that they can be displaced.
MeshData rounded_box(glm::vec3 size, float bevel, const BoxUv& uv, glm::ivec3 cuts = {1, 1, 1});

// Flat tile facing +Y, its rim bevelled, open below. The top is at y = 0.
MeshData tile(float width, float depth, float height, float bevel, const BoxUv& uv);

// A body turned around the Y axis. `outline`: (radius, height) from the
// bottom centre along the outside; follow the inside back for hollow ones.
struct OutlinePoint {
    float radius, height;
    bool corner = false;                            // otherwise the curve runs smoothly through it
};
MeshData turned(const std::vector<OutlinePoint>& outline, int segments, int steps, float u_repeats, float v_size);
// How far a round thing of 6 cm and more may be from round, in metres: whatever a program turns gets as many sides as
// that takes, if it asked for fewer. 0: as many as it asked for.
extern float g_round_within;
int enough_sides(float radius, int asked);

MeshData tube(const std::vector<glm::vec3>& path, const std::function<float(float)>& radius, int sides, bool closed,
              float uv_size = 1.0f);
// A smooth curve through the points, `steps` pieces between each pair.
std::vector<glm::vec3> curve(const std::vector<glm::vec3>& points, int steps, bool closed = false);

// f(u, v) with u, v in 0..1 -> position; its front is on the side of du x dv.
MeshData sheet(int nu, int nv, const std::function<glm::vec3(float, float)>& f,
               const std::function<glm::vec2(float, float)>& uv);

// Upright wall in the x-y plane around z = 0 with holes and bevelled edges:
// cells between the given lines, solid where solid(i, j).
MeshData wall_panel(const std::vector<float>& xs, const std::vector<float>& ys, const std::function<bool(int, int)>& solid,
                    float thickness, float bevel, float uv_size);

// Wall with one arched opening, centred at x = 0: `half_width` of the wall
// piece, from y = bottom to top. The opening follows `arch`, points from its
// foot at the left over the top to the right, symmetrical.
MeshData arch_bay(const std::vector<glm::vec2>& arch, float spring, float half_width, float top, int rings,
                  float thickness, float bevel, float uv_size);

// Cloth over a pole: down in front, over the pole, down behind. Folds are
// born at the pole and grow deeper on the way down.
MeshData hung_cloth(float width, float front, float behind, float pole, uint32_t seed, float u_size, float v_size,
                    bool whole_picture = false);
