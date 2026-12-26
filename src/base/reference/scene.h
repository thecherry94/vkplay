// A glTF scene prepared for the reference path tracer: triangles in world
// space, double precision, and a tree of boxes to find hits quickly.
#pragma once

#include "base/model_data.h"
#include "base/reference/material.h"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace ref {

struct Corner {
    dvec3 position, normal, tangent, bitangent;
    dvec2 uv;
};

struct Triangle {
    Corner corners[3];
    dvec3 normal;             // of its plane, towards the side its winding faces
    uint32_t material = 0;
    bool coarse = false;      // of a mesh with too few triangles for its roundness (base/roundness.h)
};

struct Node {
    dvec3 lo, hi;
    uint32_t first = 0;       // of its triangles, or its two children
    uint32_t count = 0;       // triangles; 0: has children
};

struct Scene {
    std::vector<Triangle> triangles;   // in the order of the tree's leaves
    std::vector<MaterialData> materials;
    std::vector<TextureData> textures;
    std::vector<Node> nodes;           // [0] is the root
};

constexpr uint32_t kNothing = ~0u;

struct Hit {
    double t = 0.0;
    uint32_t triangle = kNothing;
    double b = 0.0, c = 0.0;   // weights of the second and third corner
};

// What the tracer needs to know at a hit, turned to the side the ray came from.
struct SurfacePoint {
    dvec3 position;
    dvec3 plane_normal;        // of the triangle
    Surface surface;           // with the shading normal
    dvec3 emission;
    double pane = 0.0;         // thin glass: its index of refraction; surface.base is the tint then
    double clear = 0.0;        // a clear body: likewise; surface.base is what a centimetre leaves
    bool front = true;         // the side its winding faces
};

struct SceneRules {            // deliberate mistakes, see tracer.h
    bool colour_squared = false, back_not_flipped = false, normal_map_ignored = false, holes_filled = false;
    bool one_face = false, panes_block = false;
    bool straight_on = false, no_absorption = false, radiance_kept = false;
    bool nothing_round = false;
};

void scene_from_model(const ModelData& model, Scene& out);
bool scene_from_file(const std::filesystem::path& file, Scene& out);

// The nearest hit. backs: also the backs of one-sided parts, which only the
// camera cannot see (the rasterizer leaves them out).
Hit closest_hit(const Scene& scene, dvec3 origin, dvec3 direction, bool backs, const SceneRules& rules);
// The same without the tree, to test the tree.
Hit closest_hit_slow(const Scene& scene, dvec3 origin, dvec3 direction, bool backs, const SceneRules& rules);
// The share of light that arrives from that way: none if there is anything but
// thin glass. Each pane takes what it throws back, and its tint.
dvec3 light_through(const Scene& scene, dvec3 origin, dvec3 direction, const SceneRules& rules);

SurfacePoint surface_at(const Scene& scene, const Hit& hit, dvec3 origin, dvec3 direction, const SceneRules& rules);
// From where the sun is asked for at that point: the point itself, but on a coarse mesh that the sun grazes the smooth surface above it.
// False: the sun stands behind it, for its triangle and for that surface.
bool sun_start(const Scene& scene, const Hit& hit, const SurfacePoint& p, dvec3 to_sun, const SceneRules& rules, dvec3& start);

}   // namespace ref
