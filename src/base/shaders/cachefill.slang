// Fills the radiance cache (radiance_cache.slang), once per frame: a few
// paths from the camera leave light in the cells they pass (cs_fill), then
// every cell works it into what it knew (cs_resolve). Driven by
// base/radiance_cache.cpp.
import environment;
import pathfast;        // fast_surface, has()
import pathtrace;       // PathFrame, the bindings, direct_light
import pbr;
import pbr_sample;
import radiance_cache;
import random;
import raytrace;
import scene_data;
import sun_ray;

// `push` of pathtrace.slang: frame, a band of rows, and in cs_show_cells the
// view as `sample`. Rows are rows of blocks here.

// Surfaces whose light one path stores, if it meets so many.
static const uint FEWEST_STOPS = 3;
static const uint MOST_STOPS = 7;       // kCacheMostStops in radiance_cache.h

// book-begin: fill
// One surface on the way. What it sends back is its direct light, and what it
// passes on from the next one.
struct Stop {
    float3 position, normal;
    float roughness;
    float3 light;
    float3 passes_on;               // of the light that the bounce ray brings
};

// Light straight from the sun, the surroundings and the lamps.
float3 light_at(PathFrame* f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    float3 light = direct_light(*f, p, v, origin, random, gave_up);
    if (has(f, kLampsInShader)) light += lamp_light(*f, p, v, origin, random, gave_up);
    return light;
}

// From the camera to a first surface, which is not stored; from there over
// three surfaces that are; and to one more, where the path ends in the cache
// itself. If the cache knows nothing there, it goes on, up to seven. Only when
// it is over is known how much light went back at each surface, so the cells
// are written from its end to its start.
//
// Why not the first one: the camera sees it from one side, and what is read
// from the cache is seen from anywhere. Surfaces send more light in some
// directions than in others, rough ones too. The rest of this path goes where
// the paths of the picture go that will read it, and sees what they see.
void fill_path(PathFrame* f, uint2 pixel, inout Random random, inout uint gave_up)
{
    CacheFrame* cache = f->cache;
    const uint mistake = f->options.z;
    const float2 jitter = float2(random_next(random), random_next(random));
    const float2 at = (float2(pixel) + jitter) / float2(f->view.size.xy) * 2 - 1;
    const float3 ray = f->view.forward.xyz + at.x * f->view.right.xyz + at.y * f->view.down.xyz;
    float3 origin = f->view.camera.xyz, direction = normalize(ray);
    float found_by_bounce = 0;
    Cone cone = {0, 0};

    Stop stops[MOST_STOPS] = {};
    uint count = 0;
    float3 arriving = 0;            // light that arrives at the last stop from what comes after it
    for (uint i = 0; i < MOST_STOPS + 2; ++i) {
        Hit hit = {};
        bool too_many;
        if (i == 0) hit = trace_drawn(world, f->scene, origin, ray, f->view.camera.w, 1e9, too_many);
        else hit = trace_closest_checked(world, f->scene, origin, direction, 0, 1e9, too_many);
        gave_up += too_many ? 1 : 0;
        if (!hit.found) {
            if (!too_many && f->sun_light.w > 0) {
                const float weight = mistake == kNoMisWeight ? 1 : mis_weight(found_by_bounce, environment_pdf(f->environment, direction));
                arriving = surroundings(*f, direction) * weight;
            }
            break;
        }
        PathSurface p = fast_surface(f, hit, origin, direction, cone);
        if (has(f, kLampsInShader)) p.emission *= lamp_weight(f->lights, hit, p, origin, found_by_bounce, mistake);
        const float3 v = -direction;
        origin = p.position + p.geometric_normal * leaving_offset(p.position, origin);
        // The end: what older paths left here stands for all that would follow,
        // however few they were, since many ends like this one average it out.
        // No end is a smooth surface, which has no cell, one that found no
        // place in the table, or any after the light has jumped: the light of
        // all later bounces would be lost.
        float3 rest = 0;
        const bool known = i > FEWEST_STOPS && cache->rules.y > 0 && cache_read(cache, p.position, p.geometric_normal, 0, rest);
        if (known || i == MOST_STOPS + 1) {
            if (!known) rest = light_at(f, p, v, origin, random, gave_up);      // at least the direct light
            if (cache->options.y == kCacheEndsDark) rest = 0;
            arriving = rest + p.emission;
            break;
        }

        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, v, u);
        const bool goes_on = b.pdf > 0 && dot(p.geometric_normal, b.direction) > 0;
        if (i > 0) {
            // Its glow is light for the stop before, not part of what it
            // sends back.
            if (count > 0) stops[count - 1].light += stops[count - 1].passes_on * p.emission;
            Stop stop;
            stop.position = p.position;
            stop.normal = p.geometric_normal;
            stop.roughness = p.surface.roughness;
            stop.light = light_at(f, p, v, origin, random, gave_up);
            if (cache->options.y == kCacheGlow) stop.light += p.emission;
            stop.passes_on = goes_on ? b.weight : float3(0);
            stops[count++] = stop;
        }
        if (!goes_on) break;
        found_by_bounce = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);
    }

    for (uint i = count; i > 0; --i) {
        const Stop stop = stops[i - 1];
        arriving = stop.light + stop.passes_on * arriving;      // what it sends to the one before
        cache_add(cache, stop.position, stop.normal, stop.roughness, arriving, random_next(random));
    }
}
// book-end: fill

// One path from a random pixel of each block.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_fill(uint3 id : SV_DispatchThreadID)
{
    PathFrame* f = push.frame;
    if (id.y >= push.row_count) return;
    const uint2 block = uint2(id.x, id.y + push.first_row);
    const uint every = f->cache->options.w;
    // Other random numbers than the paths of the picture: those will read
    // what is written here, and must not depend on it.
    Random random = random_start(block + 0x10000, f->cache->options.z * 0x9E3779B9u + f->options.y);
    const uint2 pixel = block * every + uint2(float2(random_next(random), random_next(random)) * every);
    if (any(pixel >= f->view.size.xy)) return;
    uint gave_up = 0;
    fill_path(f, pixel, random, gave_up);
}

// One thread per bucket.
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_resolve(uint3 id : SV_DispatchThreadID)
{
    CacheFrame* cache = push.frame->cache;
    const uint used = cache_resolve(cache, id.x);
    if (used > 0) cache_atomic_add(&cache->counters->filled, used);
}

// What the camera sees of the cache: 1 the cells, 2 the light in them.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_show_cells(uint3 id : SV_DispatchThreadID)
{
    PathFrame* f = push.frame;
    if (any(id.xy >= f->view.size.xy)) return;
    const float2 at = (float2(id.xy) + 0.5) / float2(f->view.size.xy) * 2 - 1;
    const float3 ray = f->view.forward.xyz + at.x * f->view.right.xyz + at.y * f->view.down.xyz, direction = normalize(ray);
    bool too_many;
    const Hit hit = trace_drawn(world, f->scene, f->view.camera.xyz, ray, f->view.camera.w, 1e9, too_many);
    float3 color = 0;
    if (hit.found) {
        const PathSurface p = surface_at(f->scene, hit, direction);
        if (push.sample == 1) color = cache_cell_color(f->cache, p.position, p.geometric_normal);
        else cache_read(f->cache, p.position, p.geometric_normal, f->cache->rules.z, color);
    }
    hdr[id.xy] = float4(min(color, 65000), 1);
}
