// What DLSS Ray Reconstruction wants to know about the surface in a pixel
// besides its noisy light: the guide images, without the images. Tested by
// numbers in src/base/tests/test_guides.cpp. "Guide" in the comments is
// NVIDIA's DLSS-RR Integration Guide, SDK 310.9.16.
module guides_core;

import pbr;

public struct Guides {
    public float3 diffuse_albedo;     // linear
    public float3 specular_albedo;    // linear
    public float4 normal_roughness;   // xyz: in the world, w: roughness as painted
};

public static const float kNoReflection = 65504;   // base/dlss_rr.h

// book-begin: environment-brdf
// The share of light from everywhere that a surface mirrors towards the
// viewer, at the cosine nv: f0 * scale + bias. A fitted formula (Ray Tracing
// Gems, chapter 32, equation 4; the guide's appendix) for the material model
// of pbr.slang: GGX, Smith, Schlick. alpha = roughness squared.
//
// The guide multiplies `bias` by saturate(50 * f0.g), for materials that use
// f0 = 0 to say "no reflection". Ours never do, and a pure blue metal, whose
// f0.g is 0, still mirrors everything at grazing angles. So that is left out.
float3 environment_brdf(float3 f0, float nv, float alpha)
{
    const float4 x = float4(1, nv, nv * nv, nv * nv * nv);
    const float4 y = float4(1, alpha, alpha * alpha, alpha * alpha * alpha);
    const float2x2 m1 = float2x2(0.99044, -1.28514, 1.29678, -0.755907);
    const float3x3 m2 = float3x3(1, 2.92338, 59.4188, 20.3225, -27.0302, 222.592, 121.563, 626.13, 316.627);
    const float2x2 m3 = float2x2(0.0365463, 3.32707, 9.0632, -9.04756);
    const float3x3 m4 = float3x3(1, 3.59685, -1.36772, 9.04401, -16.3174, 9.22949, 5.56589, 19.7886, -20.2123);
    const float bias = dot(mul(m1, x.xy), y.xy) / dot(mul(m2, x.xyw), y.xyw);
    const float scale = dot(mul(m3, x.xy), y.xy) / dot(mul(m4, x.xzw), y.xyw);
    return f0 * max(scale, 0) + max(bias, 0);
}

// Our surfaces also return light that meets several facets (brdf_multiple).
// It is mirrored light too, so it belongs in here.
public float3 specular_albedo(Surface s, float nv)
{
    nv = saturate(abs(nv));
    return saturate(environment_brdf(surface_f0(s), nv, ggx_alpha(s.roughness)) + multiple_scattering_albedo(s, nv));
}
// book-end: environment-brdf

// book-begin: guides
// Light that enters a surface and comes out again; nothing in a metal.
//
// A glowing surface is often black otherwise: a screen, a sign, a flame. The
// guides would then say "nothing here", and what is written on the sign could
// be taken for noise. NVIDIA's guide says nothing about it. Its path tracing
// sample (RTXPT) mixes the glow, tone-mapped, into the diffuse albedo; here
// it counts where it is the larger of the two. Without glow nothing changes.
public float3 diffuse_albedo(Surface s, float3 emission)
{
    const float brightest = max(emission.x, max(emission.y, emission.z));
    return max(s.base_color * (1 - s.metallic), emission / (1 + brightest));
}

// v: direction to the viewer.
public Guides surface_guides(Surface s, float3 v, float3 emission)
{
    Guides g;
    g.diffuse_albedo = diffuse_albedo(s, emission);
    g.specular_albedo = specular_albedo(s, dot(s.n, v));
    // Not both black, whatever the material: light divided by its surface's
    // colour has to stay a number (RTXPT uses the same floor).
    g.diffuse_albedo = max(g.diffuse_albedo, 1e-4);
    // As painted: the guide's appendix squares it itself to get alpha.
    g.normal_roughness = float4(s.n, s.roughness);
    return g;
}

// The values the guide names for pixels in which there is only sky.
public Guides sky_guides()
{
    Guides g;
    g.diffuse_albedo = 0.5;
    g.specular_albedo = 0;
    g.normal_roughness = 0;
    return g;
}
// book-end: guides

// book-begin: mirror-direction
// Where the viewer looks by way of the surface. v: direction to the viewer.
// A normal map can turn the mirror so far that this points into the surface;
// then the triangle itself is the mirror.
public float3 mirror_direction(float3 v, float3 n, float3 geometric_normal)
{
    const float3 r = reflect(-v, n);
    return dot(r, geometric_normal) > 0 ? r : reflect(-v, geometric_normal);
}
// book-end: mirror-direction
