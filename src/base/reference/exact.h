// Scenes whose light can be worked out without tracing a single path: by a
// formula, or by adding up over a fine regular grid. The path tracer is
// proven on them before anything is judged by it.
//
// The shapes of tools/make_reference_scenes.cpp are described here a second
// time, and the material formula is written a second time too, by angles
// instead of vectors. Change both together.
#pragma once

#include "base/reference/tracer.h"

#include <string>
#include <vector>

namespace ref {

// One line of sight, and the light that must come along it.
struct Probe {
    std::string name;
    dvec3 origin, direction;
    dvec3 expected;
    double slack = 0.0;   // relative; where the answer itself is only known so well
};

struct ExactScene {
    std::string file;     // <file>.gltf
    Settings settings;
    std::vector<Probe> probes;
};

// One of kExactScenes; false: no such scene. "_lambert" replaces the material
// by the plainest one, for which textbooks know the answer.
bool exact_scene(const std::string& name, ExactScene& out);
extern const std::vector<std::string> kExactScenes;

struct Look {
    dvec3 base = dvec3(1.0);
    double metallic = 0.0, roughness = 1.0;
    bool lambert = false;
    bool kulla_conty = false;   // with the light that bounces between microfacets of metals
};
// The material by the cosines of the three angles between n, v and l.
dvec3 brdf_by_angles(const Look& look, double nv, double nl, double vl);

// Share of uniform light sent on towards nv, one scattering.
dvec3 uniform_albedo(const Look& look, double nv);

// Lower and upper of two parallel squares of side 1 at distance 1, each a
// diffuse or rough surface that glows. The light seen at each place on the
// lower one from its direction. points: nodes per side of the grid.
struct FacingSquares {
    Look lower, upper;
    dvec3 lower_glow, upper_glow;
    int points = 10;
};
struct SquareSpot {
    dvec2 at;
    dvec3 v;   // z: up
};
std::vector<dvec3> lower_square_light(const FacingSquares& s, const std::vector<SquareSpot>& spots);

// Share of the light leaving one square that arrives at the other: known in
// closed form, 0.1998.
double facing_squares_form_factor(int points);

// Inside a closed sphere that glows evenly: light leaving its wall under the
// cosine nv.
dvec3 inside_sphere_light(const Look& look, dvec3 glow, double nv);

}   // namespace ref
