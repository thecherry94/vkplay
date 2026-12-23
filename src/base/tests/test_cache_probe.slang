// Runs the table of radiance_cache.slang for test_radiance_cache.cpp: on a
// GPU, or translated to C++ on the CPU, where several threads run it at once.
import pbr;
import radiance_cache;

// Must match Sample and Answer in test_radiance_cache.cpp.
struct Sample {
    float4 position_rough;      // where; roughness of the surface
    float4 normal_u;            // the triangle's normal; random number for rounding
    float4 light;               // that the surface sends back
    float4 base_travelled;      // base colour; how far the path came
    float4 v_pdf;               // direction to where it came from; how sure the bounce was of it
};
struct Answer {
    float4 light;               // of cache_read; w: 1 = known
    float4 at_end;              // of cache_ends_path; w: 1 = the path may end
    float4 cell;                // size
};
struct ProbePush {
    CacheFrame* cache;
    Sample* samples;
    Answer* answers;
    uint count;                 // of samples; thread i takes sample i % count
    uint threads;               // that add something
};
[[vk::push_constant]] ConstantBuffer<ProbePush> probe;

Surface surface_of(Sample s)
{
    Surface surface;
    surface.base_color = s.base_travelled.rgb;
    surface.metallic = 0;
    surface.roughness = s.position_rough.w;
    surface.n = s.normal_u.xyz;
    return surface;
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cache_add_samples(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= probe.threads || probe.count == 0) return;
    const Sample s = probe.samples[id.x % probe.count];
    cache_add(probe.cache, surface_of(s), s.v_pdf.xyz, s.position_rough.xyz, s.normal_u.xyz, s.light.rgb, s.normal_u.w);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cache_resolve_all(uint3 id : SV_DispatchThreadID)
{
    const uint used = cache_resolve(probe.cache, id.x);
    if (used > 0) cache_atomic_add(&probe.cache->counters->filled, used);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cache_read_samples(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= probe.count) return;
    const Sample s = probe.samples[id.x];
    const Surface surface = surface_of(s);
    Answer a;
    float3 light;
    const bool known = cache_read(probe.cache, surface, s.v_pdf.xyz, s.position_rough.xyz, s.normal_u.xyz, probe.cache->rules.z, light);
    a.light = float4(light, known ? 1 : 0);
    const bool ends = cache_ends_path(probe.cache, surface, s.v_pdf.xyz, s.position_rough.xyz, s.normal_u.xyz, s.base_travelled.w, s.v_pdf.w, light);
    a.at_end = float4(light, ends ? 1 : 0);
    a.cell = float4(cache_cell_size(probe.cache, s.position_rough.xyz), 0, 0, 0);
    probe.answers[id.x] = a;
}
