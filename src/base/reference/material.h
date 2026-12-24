// The material of shaders/pbr.slang, written a second time from the formulas
// (docs/book/02-real-scenes/03-physically-based-materials.md) in double
// precision. Shares no code with the shader, on purpose: the two are
// compared.
//
// Directions point away from the surface. n: normal, v: to the viewer,
// l: to the light, h: halfway between.
#pragma once

#include <glm/glm.hpp>

namespace ref {

using glm::dvec2;
using glm::dvec3;

constexpr double kPi = 3.14159265358979323846;

// Light that bounces between microfacets more than once is missing from the
// formula and makes rough metals too dark. Usual corrections, the first two
// for the metallic part only:
enum class MultiScatter {
    None,
    KullaConty,   // Kulla and Conty 2017: a second, wide lobe with exactly the missing energy; reciprocal
    Turquin,      // Turquin 2019: the first lobe made brighter; not reciprocal
    Renderer,     // What shaders/pbr.slang defines: Kulla and Conty for every surface, the missing share
                  // from a fitted polynomial, faded out below roughness 0.35. To compare the two path
                  // tracers, both must mean the same material. How good the fit is, gpu_pbr tests
                  // against the integral, and a comparison of the furnaces with white.
};

struct Surface {
    dvec3 base = dvec3(1.0);
    double metallic = 0.0, roughness = 1.0;
    dvec3 n = {0, 1, 0};
    double leaf = 0.0;              // of the light that gets into it, this share comes out on the far side,
    dvec3 leaf_tint = dvec3(1.0);   //   in the base colour times this
    bool bare = false;              // it has no skin: nothing on it mirrors
};

// What of the material is used. The defaults are the real thing.
struct MaterialRules {
    MultiScatter multi_scatter = MultiScatter::None;
    bool lambert = false;               // base / pi and nothing else: for scenes with a textbook answer
    bool roughness_not_squared = false; // deliberate mistakes, see tracer.h
    bool pdf_without_masking = false;
    bool leaf_opaque = false;           // no light goes through leaves
    bool leaf_untinted = false;         // and what does is as green as what comes back
};

double alpha_of(double roughness, const MaterialRules& rules);

// Outgoing per incoming light, without the cosine. Of a leaf also if l is on the far side.
dvec3 brdf(const Surface& s, dvec3 v, dvec3 l, const MaterialRules& rules);

// Choosing a direction to follow. Two ways, each used half the time (metals
// without a second lobe need only the first): towards where the boundary
// reflects, and spread like the cosine. The density returned is that of the
// mixture, per solid angle, so the choice made does not matter afterwards.
bool sample_direction(const Surface& s, dvec3 v, dvec3 u, const MaterialRules& rules, dvec3& l);
double sample_density(const Surface& s, dvec3 v, dvec3 l, const MaterialRules& rules);

// Thin glass: the share of light its two faces throw back, all bounces between
// them included. The rest goes straight on. By Snell's law, unlike glass.slang.
double pane_mirrors(double cosine, double refraction, bool one_face = false);

// One face of a clear body, by angles and Fresnel's formulas for their sums and differences.
// `cosine`: to the normal, on the side the light comes from; from, to: the
// indices of refraction on both sides.
struct FaceShares {
    double mirrors;     // share of the light that is thrown back
    double cosine_on;   // of the angle behind the face; 0 if all light is thrown back
};
FaceShares face_shares(double cosine, double from, double to);

// Two directions that form a right-handed system with n.
void frame_of(dvec3 n, dvec3& x, dvec3& y);

// Share of uniform light a perfectly reflecting rough boundary returns after
// one bounce, seen under the cosine nv; and its average over all directions.
double single_scatter_albedo(double nv, double alpha);
double single_scatter_average(double alpha);

}   // namespace ref
