// How a surface turns incoming light into outgoing light: glTF's
// metallic-roughness material. Used by every renderer in this project, and
// tested by numbers in src/base/tests/test_pbr.cpp.
//
// n: surface normal, v: direction to the viewer, l: direction to the light,
// h: halfway between v and l. All unit vectors pointing away from the surface.
module pbr;

public static const float kPi = 3.14159265358979;
public static const float kDielectricF0 = 0.04;     // reflectance of non-metals seen straight on
static const float kMinRoughness = 0.045;    // below this a highlight is too narrow for 32-bit floats
// Directions closer to the surface than this neither give nor receive light:
// v + l could vanish, and with it the half vector.
public static const float kMinCosine = 1e-6;

public struct Surface {
    public float3 base_color;   // linear
    public float metallic;      // 0 or 1, in between only at texture edges
    public float roughness;     // perceptual, as artists paint it
    public float3 n;
    public uint finish;         // kSkin and so on
};
// Most things have a skin that mirrors, and light that gets through it is scattered inside. On the far side of a leaf
// light comes out of such a skin that has got in on the other one, where it can mirror nothing to us. And what is bare has no skin at all: a meadow
// far away, drawn as one sheet, does not mirror the horizon at a flat angle as a sheet would.
public static const uint kSkin = 0, kFarSide = 1, kBare = 2;

// book-begin: leaf-side
// A leaf is two surfaces in one. Of the light that gets into it, `share` comes out on the far side, in its colour times `tint`.
public struct Leaf {
    public float share;         // 0: no leaf
    public float3 tint;
};
// Whoever follows light chooses one of the two by chance, `behind`, and goes on with that alone, for twice the light. For the far side
// the leaf is turned over, and the direction to the viewer with it: from here on it is a surface like any other.
public void leaf_side(inout Surface s, inout float3 plane, inout float3 v, Leaf leaf, bool behind)
{
    s.base_color *= behind ? leaf.share * leaf.tint : float3(1 - leaf.share);
    if (!behind) return;
    v -= 2 * dot(v, s.n) * s.n;
    s.n = -s.n;
    plane = -plane;
    if (s.finish == kSkin) s.finish = kFarSide;
}
// book-end: leaf-side

// book-begin: seen-normal
// A bump in a normal map is only painted on. Seen flat, the far side of a real
// bump would be hidden behind it; the painted one is seen, and mirrors into
// the ground, where the light is lost: black specks, and half of the light of
// a bumpy road. So the direction that n mirrors to must rise a little from the
// triangle. If it does not, n is turned towards the triangle's own normal, just
// far enough. A little is a quarter of the viewer's height for a viewer who is
// low, and nothing for one who looks straight down: what is seen from there and
// does not mirror into the ground stays as it was painted.
// A normal that points into the triangle is first folded out of it. Turned
// back straight away it would jump: close to -plane, only rounding says to
// which side it leans.
// plane: that normal, on the side of v, the direction to the viewer.
public float3 seen_normal(float3 n, float3 v, float3 plane)
{
    const float viewer = dot(plane, v), least = 0.25 * viewer * (1 - viewer);
    float upright = dot(plane, n);
    if (upright < 0) {
        n -= 2 * upright * plane;
        upright = -upright;
    }
    if (2 * dot(n, v) * upright - viewer >= least) return n;
    const float3 across = n - upright * plane;          // the way n leans
    const float length2 = dot(across, across);
    if (!(length2 > 1e-12)) return plane;
    const float3 lean = across / sqrt(length2);
    // Leaning by an angle a, a normal mirrors to a height of
    // viewer * cos(2a) + dot(lean, v) * sin(2a). Solved for cos(2a):
    const float along = dot(lean, v), size2 = viewer * viewer + along * along;
    const float cos2 = (least * viewer - along * sqrt(max(size2 - least * least, 0))) / max(size2, 1e-12);
    return sqrt(saturate((1 + cos2) * 0.5)) * plane + sqrt(saturate((1 - cos2) * 0.5)) * lean;
}
// book-end: seen-normal

// Width of the microfacet distribution. Squared so that equal steps in
// roughness look like equal steps.
public float ggx_alpha(float roughness)
{
    const float r = max(roughness, kMinRoughness);
    return r * r;
}

// book-begin: specular-terms
// D: how many microfacets face along h (GGX). 1 - (n.h)^2 is taken from the
// cross product: subtracting two numbers close to 1 would lose the digits a
// smooth surface's narrow highlight is made of.
public float d_ggx(float3 n, float3 h, float alpha)
{
    const float nh = dot(n, h);
    const float3 nxh = cross(n, h);
    const float a = nh * alpha;
    const float k = alpha / (dot(nxh, nxh) + a * a);
    return k * k / kPi;
}

// V: how many of those are neither hidden nor in shadow (Smith, height-
// correlated), already divided by 4 (n.l)(n.v).
public float v_smith(float nv, float nl, float alpha)
{
    const float a2 = alpha * alpha;
    return 0.5 / (nl * sqrt(nv * nv * (1 - a2) + a2) + nv * sqrt(nl * nl * (1 - a2) + a2));
}

// F: how much a facet reflects, rising to everything at grazing angles.
public float3 f_schlick(float3 f0, float vh)
{
    const float m = 1 - saturate(vh);
    const float m2 = m * m;
    return f0 + (1 - f0) * (m2 * m2 * m);
}
// book-end: specular-terms

// Colour reflected straight on: little and grey for non-metals, the base
// colour for metals.
public float3 surface_f0(Surface s)
{
    return lerp(float3(kDielectricF0), s.base_color, s.metallic);
}

// book-begin: brdf
// Light reflected by the surface boundary.
public float3 brdf_specular(Surface s, float3 v, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    if (!(nl > kMinCosine && nv > kMinCosine) || s.finish != kSkin) return 0;
    const float3 h = normalize(v + l);
    const float alpha = ggx_alpha(s.roughness);
    return f_schlick(surface_f0(s), dot(v, h)) * (d_ggx(s.n, h, alpha) * v_smith(nv, nl, alpha));
}

// book-begin: multiple-scattering
// The share of light that brdf_specular loses, for a facet that reflects
// everything: light that meets a second facet on its way out, which the
// formula takes for gone. A polynomial fitted to the integral over all
// directions; for roughness 0.35 and above it is 0 to 0.011 too small, never
// too large, so that no surface returns more than it receives.
float lost_share(float cosine, float roughness)
{
    const float t = cosine / (cosine + roughness * roughness), r = roughness;
    const float c0 = -0.26 + r * (2.443 + r * (-6.238 + r * (9.497 - r * 1.498)));
    const float c1 = -0.766 + r * (15.567 + r * (-48.078 + r * (45.915 - r * 29.408)));
    const float c2 = 5.226 + r * (-33.144 + r * (60.0 + r * (3.27 + r * 32.103)));
    const float c3 = -13.21 + r * (60.0 + r * (-57.079 + r * (-60.0 - r * 50.188)));
    const float c4 = 8.461 + r * (-36.724 + r * (16.91 + r * (37.86 + r * 60.0)));
    return max(t * (1 - t) * (c0 + t * (c1 + t * (c2 + t * (c3 + t * c4)))), 0);
}

// Its mean over all directions, weighted by the cosine.
float mean_lost_share(float roughness)
{
    const float r = roughness, r2 = r * r;
    return r2 * r2 * (3.947 + r * (-5.25 + r * 1.891));
}

// How much of the lost light to put back: none on smooth surfaces. They lose
// little, and only at grazing angles, where the second reflection goes on
// forwards and not in all directions as assumed here.
float multiple_strength(float roughness)
{
    return smoothstep(0.15, 0.35, roughness);
}

// What is left of the lost light after the reflections it took to get out,
// each coloured by the surface: F^2 E / (1 - F (1 - E)), with F the mean
// reflectance and E the mean share that gets out at each attempt.
float3 multiple_color(Surface s, float mean_lost)
{
    const float3 f = (20 * surface_f0(s) + 1) / 21;
    return f * f * (1 - mean_lost) / (1 - f * mean_lost);
}

// The lost light, returned (Kulla and Conty, "Revisiting Physically Based
// Shading at Imageworks", 2017). A product of one factor for v and the same
// one for l, so swapping them changes nothing.
public float3 brdf_multiple(Surface s, float3 v, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    const float strength = multiple_strength(s.roughness);
    if (!(nl > kMinCosine && nv > kMinCosine) || strength <= 0 || s.finish != kSkin) return 0;
    const float mean_lost = mean_lost_share(s.roughness);
    return multiple_color(s, mean_lost) *
           (strength * lost_share(nv, s.roughness) * lost_share(nl, s.roughness) / (kPi * mean_lost));
}

// The same summed over all l in uniform light: the share of it that reaches
// v by way of several facets.
public float3 multiple_scattering_albedo(Surface s, float nv)
{
    const float strength = multiple_strength(s.roughness);
    if (strength <= 0 || s.finish != kSkin) return 0;
    return multiple_color(s, mean_lost_share(s.roughness)) * (strength * lost_share(saturate(nv), s.roughness));
}
// book-end: multiple-scattering

// Light that entered, scattered inside and came out again; never in metals,
// which absorb it. It has to pass the boundary twice, on the way in and on
// the way out, and each time only 1 - F gets through. (The idea is that of
// Ashikhmin and Shirley, 2000; their formula differs in form.) The factor 21/20 makes a white, perfectly smooth surface return
// exactly what it receives. The simpler 1 - F(v.h) of the glTF specification
// returns up to half as much again at grazing angles.
public float3 brdf_diffuse(Surface s, float3 v, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    if (!(nl > kMinCosine && nv > kMinCosine)) return 0;
    if (s.finish == kBare) return s.base_color * ((1 - s.metallic) / kPi);
    const float enter = 1 - f_schlick(float3(kDielectricF0), nl).x;
    const float leave = 1 - f_schlick(float3(kDielectricF0), nv).x;
    return s.base_color * ((1 - s.metallic) * enter * leave * 21 / (20 * kPi * (1 - kDielectricF0)));
}

// Outgoing light per incoming light, without the cosine at the surface.
public float3 brdf(Surface s, float3 v, float3 l)
{
    return brdf_diffuse(s, v, l) + brdf_specular(s, v, l) + brdf_multiple(s, v, l);
}
// book-end: brdf
