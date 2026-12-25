// Choosing a direction for light to come from, more often where the material
// of pbr.slang reflects much. Tested in src/base/tests/test_pbr_sample.cpp.
module pbr_sample;

import pbr;

public struct BrdfSample {
    public float3 direction;
    public float3 weight;       // brdf * cosine / pdf
    public float pdf;           // per solid angle; 0: no direction, the path ends here
};

// Two directions at right angles to n and each other, without a square root
// or a special case (Duff et al., "Building an Orthonormal Basis, Revisited",
// 2017).
public void basis(float3 n, out float3 t, out float3 b)
{
    const float side = n.z >= 0 ? 1 : -1;
    const float a = -1 / (side + n.z), c = n.x * n.y * a;
    t = float3(1 + side * n.x * n.x * a, side * c, -side * n.x);
    b = float3(c, side + n.y * n.y * a, -n.y);
}

// book-begin: visible-normals
// A microfacet, each as likely as the area of it that v can see. For a
// hemisphere those are found by mirroring v in every direction, which spreads
// evenly over a cap of the sphere; stretching turns GGX into that hemisphere
// and back. (Dupuy and Benyoub, "Sampling Visible GGX Normals with Spherical
// Caps", 2023; the idea of visible normals is Heitz', 2018.) The normal is +z.
public float3 visible_normal(float3 v, float alpha, float2 u)
{
    const float3 stretched = normalize(float3(v.xy * alpha, v.z));
    const float phi = 2 * kPi * u.x;
    const float z = (1 - u.y) * (1 + stretched.z) - stretched.z;
    const float r = sqrt(saturate(1 - z * z));
    const float3 h = float3(r * cos(phi), r * sin(phi), z) + stretched;
    // Rounding can put a facet exactly upright, or make h vanish.
    return normalize(float3(h.xy * alpha, max(h.z, 1e-7)));
}

// How likely the direction mirrored by such a facet is, per solid angle:
// G1(v) D(h) / (4 n.v), in which n.v cancels.
public float specular_pdf(float3 n, float3 h, float nv, float alpha)
{
    const float a2 = alpha * alpha;
    return d_ggx(n, h, alpha) * 0.5 / (nv + sqrt(a2 + (1 - a2) * nv * nv));
}
// book-end: visible-normals

// book-begin: choose-lobe
// How often to follow the mirrored part rather than the scattered one: by
// what each is expected to return towards v. Means over the colours, not
// brightness as the eye sees it: that would leave strong blues to rare
// samples of great weight.
public float specular_share(Surface s, float nv)
{
    if (s.finish != kSkin) return 0;
    const float mirrored = dot(f_schlick(surface_f0(s), nv), float3(1.0 / 3));
    const float enters = 1 - f_schlick(float3(kDielectricF0), nv).x;
    const float scattered = dot(s.base_color * ((1 - s.metallic) * enters) + multiple_scattering_albedo(s, nv), float3(1.0 / 3));
    const float both = mirrored + scattered;
    return both > 0 ? mirrored / both : 1;   // a black metal seen straight on returns nothing
}
// book-end: choose-lobe

// The probability with which brdf_sample chooses l, per solid angle. Adds up
// to less than 1: some facets mirror below the surface.
public float brdf_pdf(Surface s, float3 v, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    if (!(nl > kMinCosine && nv > kMinCosine)) return 0;
    const float share = specular_share(s, nv);
    return share * specular_pdf(s.n, normalize(v + l), nv, ggx_alpha(s.roughness)) + (1 - share) * nl / kPi;
}

// book-begin: brdf-sample
// u: three random numbers from [0, 1).
public BrdfSample brdf_sample(Surface s, float3 v, float3 u)
{
    BrdfSample result = {};
    const float nv = dot(s.n, v);
    if (!(nv > kMinCosine)) return result;

    float3 t, b;
    basis(s.n, t, b);
    float3 l;
    if (u.z < specular_share(s, nv)) {
        const float3 local = visible_normal(float3(dot(v, t), dot(v, b), nv), ggx_alpha(s.roughness), u.xy);
        const float3 h = local.x * t + local.y * b + local.z * s.n;
        l = reflect(-v, h);
    } else {
        // Evenly over a disc, then up to the hemisphere: the cosine's distribution.
        const float r = sqrt(u.x), phi = 2 * kPi * u.y;
        l = r * cos(phi) * t + r * sin(phi) * b + sqrt(1 - u.x) * s.n;
    }
    l = normalize(l);

    // Whichever part chose l, its probability is that of both together.
    const float pdf = brdf_pdf(s, v, l);
    if (!(pdf > 0)) return result;   // below the surface
    result.direction = l;
    result.pdf = pdf;
    result.weight = brdf(s, v, l) * (dot(s.n, l) / pdf);
    return result;
}
// book-end: brdf-sample
