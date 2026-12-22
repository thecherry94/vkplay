// Which surfaces count as mirrors that one can look through (cs_mirrors in
// realtime_paths.slang), and what is left of their light then.
module mirrors;

import pbr;
import pbr_sample;

// Up to this roughness, as painted, one ray stands for all the directions a
// surface mirrors to, and the rest is a matter of blurring the picture a
// little (realtime_compose.slang). Water, puddles, glazed tiles, polished
// metal. Measured with a moving camera in the dyer's court on 2026-12-22:
// 0.2, which takes in the brass and the copper, makes the picture worse.
static const float kMirrorRoughness = 0.1;

public bool is_mirror(float roughness) { return roughness <= kMirrorRoughness; }
public bool is_mirror(Surface s) { return is_mirror(s.roughness); }

// One of the tiny facets the surface is made of, as brdf_sample chooses them.
public float3 facet_normal(Surface s, float3 v, float2 u)
{
    float3 t, b;
    basis(s.n, t, b);
    const float3 local = visible_normal(float3(dot(v, t), dot(v, b), max(dot(s.n, v), 1e-4)), ggx_alpha(s.roughness), u);
    return normalize(local.x * t + local.y * b + local.z * s.n);
}

// How much of the light from l such a facet returns to v, seen or hidden by
// others. The mean over all facets is what the mirror as a whole returns:
// no fitted formula needed (material_shares has one, which is a sixth too low
// for water seen flat).
public float3 facet_returns(Surface s, float3 v, float3 h, float3 l)
{
    const float nl = dot(s.n, l), nv = dot(s.n, v);
    if (!(nl > kMinCosine && nv > kMinCosine)) return 0;
    const float alpha = ggx_alpha(s.roughness), a2 = alpha * alpha;
    return f_schlick(surface_f0(s), dot(v, h)) * (v_smith(nv, nl, alpha) * nl * 2 * (nv + sqrt(a2 + (1 - a2) * nv * nv)));
}

// The probability, per solid angle, with which scattered_sample finds a direction.
public float scattered_pdf(Surface s, float3 direction) { return max(dot(s.n, direction), 0) / kPi; }

// A direction for the scattered part alone.
public BrdfSample scattered_sample(Surface s, float3 v, float2 u)
{
    BrdfSample result = {};
    if (!(dot(s.n, v) > kMinCosine)) return result;
    float3 t, b;
    basis(s.n, t, b);
    const float r = sqrt(u.x), phi = 2 * kPi * u.y;
    const float height = sqrt(1 - u.x);
    if (!(height > kMinCosine)) return result;
    result.direction = normalize(r * cos(phi) * t + r * sin(phi) * b + height * s.n);
    result.pdf = dot(s.n, result.direction) / kPi;
    return result;
}
