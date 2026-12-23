// The path tracer once more, made fast. pathtrace.slang stays the reference:
// everything here must give the same mean. What is switched on is told by
// base/fast_paths.h; the parts that other path tracers can use as well are in
// path_surface.slang.
//
// `f` is an address here, not a copy: what a shader holds in registers while a
// ray is under way slows it down, and the frame's data are 272 bytes.
import compact;
import environment;
import pathtrace;       // PathFrame, the bindings, and whatever is the same
import pbr;
import pbr_sample;
import radiance_cache;
import random;
import raytrace;
import scene_data;
import sun_ray;         // leaving_offset

// Must match FastFeature in fast_paths.h. The others concern the C++ side.
static const uint kCompactHits = 2, kTextureCones = 4, kEarlyRoulette = 8, kMovingHits = 1024, kDeformingHits = 2048;
static const uint kLampsInShader = 256;     // pathtracer.h: lamps are chosen on purpose
static const uint kWetInShader = 8192;      // likewise: rain has made something wet
static const uint kReadCache = 65536;       // likewise: paths may end in the radiance cache

// A deliberate mistake (--set break=N; the others are in pathtrace.slang): the
// cone takes the whole angle a direction stands for, twenty times too much.
static const uint kConeTooWide = 90;

// book-begin: features
// Fixed when the pipeline is created, so the compiler removes what is
// switched off. Only a test on the CPU asks at run time.
[[vk::constant_id(0)]] const uint pipeline_features = 0;

bool has(PathFrame* f, uint feature)
{
    __target_switch
    {
    case cpp: return (uint(f->limits.y) & feature) != 0;
    default: return (pipeline_features & feature) != 0;
    }
}
// book-end: features

// The surface that a ray from `origin` has met, wet if it has rained.
PathSurface fast_surface(PathFrame* f, Hit hit, float3 origin, float3 direction, inout Cone cone)
{
    PathSurface p;
    if (has(f, kCompactHits)) {
        p = compact_surface(f->scene, f->triangles, f->first_triangles, hit, origin, direction, has(f, kTextureCones),
                            has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) ? kWetCloseBy : kDry);
    } else {
        p = surface_at(f->scene, hit, direction, has(f, kWetInShader) ? kWetCloseBy : kDry);
    }
    rain_on(p, f->rain, direction, 0, has(f, kWetInShader));
    if (f->options.w != 0) {    // the furnace
        p.surface.base_color = 1;
        p.surface.metallic = 1;
        p.emission = 0;
    }
    return p;
}

// trace_path in pathtrace.slang, step by step, with the faster parts put in.
float3 fast_path(PathFrame* f, uint2 pixel, inout Random random, inout uint gave_up)
{
    const uint mistake = f->options.z;
    const uint bounces = clamp(f->options.x, 1, MAX_BOUNCES);
    // book-begin: early-roulette
    // In a building most of what a path finds is found early, and most walls
    // swallow half of the light. So let chance end paths from the second
    // surface on. More noise per path, but many more paths in the same time.
    const uint roulette_from = has(f, kEarlyRoulette) ? 2 : ROULETTE_FROM;
    // book-end: early-roulette

    float2 jitter = float2(random_next(random), random_next(random));
    if (f->limits.z != 0) jitter = 0.5;   // the picture as a whole is shifted instead
    const float2 at = (float2(pixel) + jitter) / float2(f->view.size.xy) * 2 - 1;
    const float3 ray = f->view.forward.xyz + at.x * f->view.right.xyz + at.y * f->view.down.xyz;

    float3 light = 0;
    float3 through = 1;
    float3 origin = f->view.camera.xyz, direction = normalize(ray);
    float found_by_bounce = 0;
    // What the camera sees is read at full resolution, as in the reference:
    // the cone opens at the first bounce.
    Cone cone = {0, 0};

    for (uint i = 0; i <= bounces; ++i) {
        Hit hit = {};
        bool too_many;
        if (i == 0) hit = trace_drawn(world, f->scene, origin, ray, f->view.camera.w, 1e9, too_many);
        else hit = trace_closest_checked(world, f->scene, origin, direction, 0, 1e9, too_many);
        gave_up += too_many ? 1 : 0;
        if (!hit.found && !too_many && f->sun_light.w > 0) {
            float weight = 1;
            if (i > 0 && mistake != kNoMisWeight) weight = mis_weight(found_by_bounce, environment_pdf(f->environment, direction));
            light += through * surroundings(*f, direction) * weight;
        }
        if (!hit.found) break;

        PathSurface p = fast_surface(f, hit, origin, direction, cone);
        if (has(f, kLampsInShader)) p.emission *= lamp_weight(f->lights, hit, p, origin, found_by_bounce, mistake);
        light += through * p.emission;

        const float3 v = -direction;
        // book-begin: read-cache
        // Others have been here: what they found stands for the rest of the path.
        // The surface's own glow is not in it; it was added above. Asked at the
        // last surface too: there the light would be lost otherwise.
        if (has(f, kReadCache) && i > 0) {
            float3 rest;
            if (cache_ends_path(f->cache, p.position, p.geometric_normal, p.surface.roughness, distance(p.position, origin), found_by_bounce, rest)) {
                light += through * rest;
                if (f->cache->options.y == kCacheGlowLost) light -= through * p.emission;
                break;
            }
        }
        // book-end: read-cache
        if (i == bounces) break;

        const float offset = mistake == kNoOffset ? 0 : leaving_offset(p.position, origin);
        origin = p.position + p.geometric_normal * offset;

        light += through * direct_light(*f, p, v, origin, random, gave_up);
        if (has(f, kLampsInShader)) light += through * lamp_light(*f, p, v, origin, random, gave_up);

        Surface s = p.surface;
        if (mistake == kColorlessBounce) s.base_color = 1;
        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        BrdfSample b = brdf_sample(s, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;
        const float cosine = max(dot(s.n, b.direction), 1e-3);
        if (mistake == kNoCosine) b.weight /= cosine;
        if (mistake == kWrongPdf) b.weight *= b.pdf * kPi / cosine;
        through *= b.weight;
        found_by_bounce = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf) * (mistake == kConeTooWide ? 20 : 1);

        if (i + 1 >= roulette_from) {
            const float survive = min(max(through.x, max(through.y, through.z)), 0.95);
            if (!(random_next(random) < survive)) break;
            if (mistake != kRouletteUnpaid) through /= survive;
        }
    }
    return light;
}

// As cs_trace in pathtrace.slang.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_fast(uint3 id : SV_DispatchThreadID)
{
    PathFrame* f = push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= f->view.size.xy) || id.y >= push.row_count) return;

    Random random = random_start(pixel, push.sample + f->options.y * 0x9E3779B9u);
    uint gave_up = 0;
    float3 light = fast_path(f, pixel, random, gave_up);
    if (gave_up > 0) add_to(&f->counters->gave_up, gave_up);

    float4 total = push.sample == 0 ? float4(0) : sum[pixel];
    if (broken(light)) {
        add_to(&f->counters->dropped, 1);
    } else {
        const float brightest = max(light.x, max(light.y, light.z));
        if (f->limits.x > 0 && brightest > f->limits.x) light *= f->limits.x / brightest;
        total += float4(light, 1);
    }
    sum[pixel] = total;
}
