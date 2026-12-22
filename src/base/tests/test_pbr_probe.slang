// Runs the material module on the GPU for test_pbr.cpp.
import pbr;

struct Query {
    float4 v_roughness;     // xyz: to the viewer, w: roughness
    float4 l_metallic;      // xyz: to the light, w: metallic
    float4 base_color;
    float4 n;
};
struct Push {
    Query* queries;
    float4* results;
    uint count;             // evaluate: queries; furnace: samples per axis
};
[[vk::push_constant]] ConstantBuffer<Push> push;

static const float PI = 3.14159265358979;

Surface surface_of(Query q)
{
    Surface s;
    s.base_color = q.base_color.rgb;
    s.metallic = q.l_metallic.w;
    s.roughness = q.v_roughness.w;
    s.n = q.n.xyz;
    return s;
}

// One BRDF value per query.
[shader("compute")]
[numthreads(64, 1, 1)]
void evaluate(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Query q = push.queries[id.x];
    push.results[id.x] = float4(brdf(surface_of(q), q.v_roughness.xyz, q.l_metallic.xyz), 1);
}

// How much of uniform light from everywhere the surface sends towards v:
// the integral of brdf * cosine over the hemisphere, by stratified samples.
// The diffuse part uses directions spread by the cosine, the specular part
// half vectors spread like the microfacets.
[shader("compute")]
[numthreads(1, 1, 1)]
void furnace(uint3 id : SV_DispatchThreadID)
{
    const Query q = push.queries[id.x];
    const Surface s = surface_of(q);
    const float3 v = q.v_roughness.xyz;
    const float alpha = ggx_alpha(s.roughness);
    const uint n = push.count;

    float3 diffuse = 0, specular = 0;
    for (uint i = 0; i < n; ++i) {
        float3 row_d = 0, row_s = 0;
        for (uint j = 0; j < n; ++j) {
            const float u1 = (i + 0.5) / n, phi = 2 * PI * (j + 0.5) / n;

            const float r = sqrt(u1);
            const float3 l1 = float3(r * cos(phi), r * sin(phi), sqrt(1 - u1));
            row_d += brdf_diffuse(s, v, l1) * PI;

            const float c2 = (1 - u1) / (1 + (alpha * alpha - 1) * u1);
            const float c = sqrt(c2), sn = sqrt(1 - c2);
            const float3 h = float3(sn * cos(phi), sn * sin(phi), c);
            const float3 l2 = reflect(-v, h);
            if (l2.z > 0 && dot(v, h) > 0) {
                row_s += brdf_specular(s, v, l2) * l2.z * 4 * dot(v, h) / (d_ggx(s.n, h, alpha) * c);
            }
        }
        diffuse += row_d / n;
        specular += row_s / n;
    }
    push.results[id.x] = float4((diffuse / n).x, (specular / n).x, 0, 1);
}
