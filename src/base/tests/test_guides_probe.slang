// Runs guides_core.slang for test_guides.cpp, translated to C++.
import guides_core;
import pbr;
import pbr_sample;
import random;

// Must match Query and Answer in test_guides.cpp.
struct Query {
    float4 base_metal;      // base colour, metalness
    float4 v_roughness;     // direction to the viewer, roughness
    float4 normal;          // shading normal
    float4 geometric;       // the triangle's own
    float4 emission;
};
struct Answer {
    float4 diffuse, specular, normal_roughness;
    float4 mirrored;        // light really mirrored, by sampling the material
    float4 direction;       // where the reflection is looked for
    float4 sky_diffuse, sky_specular, sky_normal_roughness;
};
struct Push {
    Query* queries;
    Answer* answers;
    uint count, samples;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(1, 1, 1)]
void guides_of_surfaces(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Query q = push.queries[id.x];
    Surface s;
    s.base_color = q.base_metal.rgb;
    s.metallic = q.base_metal.a;
    s.roughness = q.v_roughness.w;
    s.n = q.normal.xyz;
    s.finish = kSkin;
    const float3 v = q.v_roughness.xyz;

    Answer a;
    const Guides g = surface_guides(s, v, q.emission.rgb), sky = sky_guides();
    a.diffuse = float4(g.diffuse_albedo, 0);
    a.specular = float4(g.specular_albedo, 0);
    a.normal_roughness = g.normal_roughness;
    a.sky_diffuse = float4(sky.diffuse_albedo, 0);
    a.sky_specular = float4(sky.specular_albedo, 0);
    a.sky_normal_roughness = sky.normal_roughness;
    a.direction = float4(mirror_direction(v, s.n, q.geometric.xyz), 0);

    // The same surface with nothing below its boundary, in light of 1 from
    // everywhere: a dielectric with base colour 0 mirrors as before.
    Surface bare = s;
    if (s.metallic == 0) bare.base_color = 0;
    Random random = random_start(uint2(id.x, 0), 7);
    float3 sum = 0;
    for (uint i = 0; i < push.samples; ++i) {
        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(bare, v, u);
        if (b.pdf > 0) sum += b.weight;
    }
    a.mirrored = float4(sum / push.samples, 0);
    push.answers[id.x] = a;
}
