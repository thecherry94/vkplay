// How a surface turns incoming light into outgoing light: glTF's
// metallic-roughness material. Used by every renderer in this project, and
// tested by numbers in src/base/tests/test_pbr.cpp.
//
// n: surface normal, v: direction to the viewer, l: direction to the light,
// h: halfway between v and l. All unit vectors pointing away from the surface.
module pbr;

static const float kPi = 3.14159265358979;
static const float kDielectricF0 = 0.04;     // reflectance of non-metals seen straight on
static const float kMinRoughness = 0.045;    // below this a highlight is too narrow for 32-bit floats

public struct Surface {
    public float3 base_color;   // linear
    public float metallic;      // 0 or 1, in between only at texture edges
    public float roughness;     // perceptual, as artists paint it
    public float3 n;
};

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
    if (nl <= 0 || nv <= 0) return 0;
    const float3 h = normalize(v + l);
    const float alpha = ggx_alpha(s.roughness);
    return f_schlick(surface_f0(s), dot(v, h)) * (d_ggx(s.n, h, alpha) * v_smith(nv, nl, alpha));
}

// Light that entered, scattered inside and came out again; never in metals,
// which absorb it. It has to pass the boundary twice, on the way in and on
// the way out, and each time only 1 - F gets through. (The idea is that of
// Ashikhmin and Shirley, 2000; their formula differs in form.) The factor 21/20 makes a white, perfectly smooth surface return
// exactly what it receives. The simpler 1 - F(v.h) of the glTF specification
// returns up to half as much again at grazing angles.
public float3 brdf_diffuse(Surface s, float3 v, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    if (nl <= 0 || nv <= 0) return 0;
    const float enter = 1 - f_schlick(float3(kDielectricF0), nl).x;
    const float leave = 1 - f_schlick(float3(kDielectricF0), nv).x;
    return s.base_color * ((1 - s.metallic) * enter * leave * 21 / (20 * kPi * (1 - kDielectricF0)));
}

// Outgoing light per incoming light, without the cosine at the surface.
public float3 brdf(Surface s, float3 v, float3 l)
{
    return brdf_diffuse(s, v, l) + brdf_specular(s, v, l);
}
// book-end: brdf
