// Asks free_lamps.slang many times over what a surface gets, for test_free_lamps.
import free_lamps;
import pbr;
import random;

struct Asked {
    float4 origin;              // w: number of draws
    float4 normal;              // w: roughness
    float4 viewer;              // the direction to them; w: metallic
    float4 color;               // w: 0: free_choose, 4: the same with two lamps that have a ray each, 1: free_one, 2: rays to the first lamp, 3: free_any and free_point, as the reference
};
struct Answer {
    float4 mean, squares;       // of what is drawn: light that arrives times the cosine, over the draws; w: how often anything was
};
struct Probe {
    FreeLampsRef lamps;
    Asked* asked;
    Answer* answers;
    uint mistake, count;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

float3 arrives(uint lamp, float counts, float3 origin, float3 n, float3 plane, uint mistake)
{
    if (lamp == NO_FREE_LAMP) return 0;
    const FreeLight l = free_light(probe.lamps.lamps[lamp], origin, mistake);
    return l.light * (max(dot(n, l.direction), 0) * counts);
}

[shader("compute")]
[numthreads(1, 1, 1)]
void ask_free(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= probe.count) return;
    const Asked a = probe.asked[id.x];
    const float3 n = a.normal.xyz, origin = a.origin.xyz;
    Surface s = {a.color.rgb, a.viewer.w, a.normal.w, n, kSkin};
    Random random = random_start(uint2(id.x, 5), probe.mistake);
    float4 sum = 0, squares = 0, some = 0, some_squares = 0;     // in two steps, or 32 bits round away what is asked for
    for (uint i = 0; i < uint(a.origin.w); ++i) {
        float4 got = 0;
        if (a.color.w == 0 || a.color.w == 4) {
            const FreeChoice c = free_choose(probe.lamps, s, n, a.viewer.xyz, origin, a.color.w == 4 ? 2 : 1, probe.mistake, random);
            for (uint k = 0; k < 3; ++k) got.rgb += arrives(c.lamps[k], k == 2 ? c.counts : 1, origin, n, n, probe.mistake);
            got.w = c.lamps[0] == NO_FREE_LAMP ? 0 : 1;
        } else if (a.color.w == 1) {
            const FreeOne one = free_one(probe.lamps, n, n, origin, probe.mistake, random);
            if (one.lamp != NO_FREE_LAMP) got = float4(one.light, 1);
        } else if (a.color.w == 3) {
            float counts;
            const uint lamp = free_any(probe.lamps, s, a.viewer.xyz, origin, probe.mistake, random, counts);
            const float2 u = float2(random_next(random), random_next(random));
            if (lamp != NO_FREE_LAMP) {
                const FreePoint at = free_point(probe.lamps.lamps[lamp], origin, u, probe.mistake);
                got = float4(at.light * (max(dot(n, at.direction), 0) * counts), 1);
            }
        } else {
            // How far before the ball's surface the ray ends, 1 - the cosine to its middle, and how long it is.
            const FreeLamp l = probe.lamps.lamps[0];
            const float3 ray = ray_to_ball(l, origin, float2(random_next(random), random_next(random)));
            got = float4(distance(origin + ray, l.place) / l.radius - 1, 0.5 * dot(normalize(ray) - normalize(l.place - origin), normalize(ray) - normalize(l.place - origin)), length(ray), 1);
        }
        some += got;
        some_squares += got * got;
        if ((i & 255) != 255 && i + 1 < uint(a.origin.w)) continue;
        sum += some;
        squares += some_squares;
        some = some_squares = 0;
    }
    probe.answers[id.x] = {sum / a.origin.w, squares / a.origin.w};
}
