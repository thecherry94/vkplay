// Runs the material modules for test_pbr.cpp and test_pbr_sample.cpp: on the
// GPU, and translated to C++ on the CPU (vkplay_shader_on_cpu in
// cmake/Shaders.cmake).
import pbr;
import pbr_sample;
import random;

struct Query {
    float4 v_roughness;     // xyz: to the viewer, w: roughness
    float4 l_metallic;      // xyz: to the light, w: metallic
    float4 base_color;
    float4 n;
    float4 u;               // sample_given: the random numbers
};
struct Push {
    Query* queries;
    float4* results;
    uint count;             // evaluate: queries; furnace: samples per axis; others: see there
    uint queries_count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

static const float PI = kPi;

Surface surface_of(Query q)
{
    Surface s;
    s.base_color = q.base_color.rgb;
    s.metallic = q.l_metallic.w;
    s.roughness = q.v_roughness.w;
    s.n = q.n.xyz;
    s.finish = kSkin;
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
// The parts without a peak use directions spread by the cosine, the specular part
// half vectors spread like the microfacets. Results: diffuse with the light
// that meets several facets, specular, and the latter light alone by the
// formula instead of the sum (viewer's cosine: v.z).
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
            row_d += (brdf_diffuse(s, v, l1) + brdf_multiple(s, v, l1)) * PI;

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
    push.results[id.x] = float4((diffuse / n).x, (specular / n).x, multiple_scattering_albedo(s, v.z).x, 1);
}

void store(uint at, BrdfSample b, float again)
{
    push.results[2 * at] = float4(b.direction, b.pdf);
    push.results[2 * at + 1] = float4(b.weight, again);
}

// `count` random directions for each query. Two results each: direction and
// pdf; weight and what brdf_pdf says about that direction.
[shader("compute")]
[numthreads(64, 1, 1)]
void sample_many(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count * push.queries_count) return;
    const Query q = push.queries[id.x / push.count];
    const Surface s = surface_of(q);
    Random r = random_start(uint2(id.x % push.count, id.x / push.count), 7);
    const float3 u = float3(random_next(r), random_next(r), random_next(r));
    const BrdfSample b = brdf_sample(s, q.v_roughness.xyz, u);
    store(id.x, b, brdf_pdf(s, q.v_roughness.xyz, b.direction));
}

// One direction per query, from random numbers that are given.
[shader("compute")]
[numthreads(64, 1, 1)]
void sample_given(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Query q = push.queries[id.x];
    const Surface s = surface_of(q);
    const BrdfSample b = brdf_sample(s, q.v_roughness.xyz, q.u.xyz);
    store(id.x, b, brdf_pdf(s, q.v_roughness.xyz, b.direction));
}

// brdf_pdf and brdf * cosine added up over the cells of a grid, 8 in
// cos(theta) by 16 in phi, for normals along +z: 128 results per query, each
// from count * count points.
[shader("compute")]
[numthreads(16, 1, 1)]
void add_up_cells(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= 128 * push.queries_count) return;
    const Query q = push.queries[id.x / 128];
    const Surface s = surface_of(q);
    const uint row = id.x % 128 / 16, column = id.x % 16, n = push.count;
    float pdf = 0;
    float3 light = 0;
    for (uint i = 0; i < n; ++i) {
        float row_pdf = 0;
        float3 row_light = 0;
        for (uint j = 0; j < n; ++j) {
            const float z = (row + (i + 0.5) / n) / 8, phi = 2 * PI * (column + (j + 0.5) / n) / 16;
            const float r = sqrt(1 - z * z);
            const float3 l = float3(r * cos(phi), r * sin(phi), z);
            row_pdf += brdf_pdf(s, q.v_roughness.xyz, l);
            row_light += brdf(s, q.v_roughness.xyz, l) * z;
        }
        pdf += row_pdf / n;
        light += row_light / n;
    }
    push.results[id.x] = float4(light, pdf) * (2 * PI / 128 / n);
}

// The normal of a bump as a viewer sees it. v and the triangle's normal come
// in the places of the two directions.
[shader("compute")]
[numthreads(64, 1, 1)]
void bent(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Query q = push.queries[id.x];
    push.results[id.x] = float4(seen_normal(q.n.xyz, q.v_roughness.xyz, q.l_metallic.xyz), 1);
}

// The first four numbers of the streams of a 256x256 image, sample `count`.
[shader("compute")]
[numthreads(64, 1, 1)]
void numbers(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= 65536) return;
    Random r = random_start(uint2(id.x % 256, id.x / 256), push.count);
    push.results[id.x] = float4(random_next(r), random_next(r), random_next(r), random_next(r));
}
