// Light and material apart. A filter that averages neighbouring pixels must
// not average the pattern of a carpet with it. So light is stored divided by
// how much the surface returns, filtered, and multiplied again at the end.
// Dividing and multiplying use the same numbers: without a filter in between
// nothing changes.
module material_split;

import pbr;

// Reflection of the surroundings by a surface: an established fit
// (Karis 2014) of what the specular part of the BRDF returns in uniform
// light, as f0 * x + y.
public float2 environment_fit(float roughness, float nv)
{
    const float4 r = roughness * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04);
    const float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    return float2(-1.04, 1.04) * a + r.zw;
}

// book-begin: split
// The share of uniform light that comes back towards the viewer. Diffuse:
// scattered inside, or thrown back and forth between facets, both from all
// directions alike. Specular: mirrored once.
public struct MaterialShares {
    public float3 diffuse, specular;
};

public MaterialShares material_shares(Surface s, float3 v)
{
    const float nv = max(dot(s.n, v), 1e-3);
    const float2 fit = environment_fit(s.roughness, nv);
    MaterialShares m;
    m.specular = surface_f0(s) * fit.x + fit.y;
    m.diffuse = s.base_color * ((1 - s.metallic) * (1 - (kDielectricF0 * fit.x + fit.y))) + multiple_scattering_albedo(s, nv);
    if (s.finish == kBare) m.specular = 0, m.diffuse = s.base_color * (1 - s.metallic);
    // Never 0, so that dividing is safe. Black returns no light anyway.
    m.specular = max(m.specular, 1e-3);
    m.diffuse = max(m.diffuse, 1e-3);
    return m;
}
// book-end: split
