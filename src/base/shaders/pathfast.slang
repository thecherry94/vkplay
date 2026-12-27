// The path tracer once more, made fast. pathtrace.slang stays the reference:
// everything here must give the same mean. What is switched on is told by
// base/fast_paths.h; the parts that other path tracers can use as well are in
// path_surface.slang.
//
// `f` is an address here, not a copy: what a shader holds in registers while a
// ray is under way slows it down, and the frame's data are 272 bytes.
import air_near;
import clear;
import compact;
import environment;
import path_features;
import pathtrace;       // PathFrame, the bindings, and whatever is the same
import pbr;
import pbr_sample;
import random;
import raytrace;
import scene_data;
import sun_ray;         // leaving_offset
import water;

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
    // Of clear bodies, as in the reference. Without any, these three never change, and the compiler drops them.
    const bool clear = has(f, kClearInShader);
    float3 medium = 1;
    uint faces = 0;
    bool bent = false;

    for (uint i = 0; i <= bounces; ++i) {
        const bool camera = i == 0 && !bent;
        Hit hit = {};
        Way way = {float3(1), false, false};
        if (has(f, kPanesInShader) || clear) {
            hit = next_thing(f->scene, camera, origin, camera ? ray : direction, camera ? f->view.camera.w : 0, f->options.w == 0, mistake, random, way);
            through *= way.through;
        } else if (camera) hit = trace_drawn(world, f->scene, origin, ray, f->view.camera.w, 1e9, way.lost);
        else hit = trace_closest_checked(world, f->scene, origin, direction, 0, 1e9, way.lost);
        gave_up += way.lost ? 1 : 0;
        if (!hit.found && !way.lost && f->sun_light.w > 0) {
            float weight = 1;
            if (i > 0 && !bent && mistake != kNoMisWeight) weight = mis_weight(found_by_bounce, environment_pdf(f->environment, direction));
            if (camera) light += through * sky_behind_all(*f, direction);
            else light += through * surroundings(*f, direction) * weight;
        }
        if (!hit.found && !way.lost && bent && (i == 0 || sun_by_chance_only(*f))) light += through * sun_by_chance(*f, direction);
        if (!hit.found) break;
        if (clear && any(medium < 1)) {
            through *= absorbed(medium, hit.t, mistake);
        } else if (f->air.lost.w > 0) {
            const float metres = hit.t * (camera ? length(ray) : 1);
            light += through * air_adds(f->air, direction, metres, f->to_sun.xyz, mistake);
            through *= air_leaves(f->air, metres);
        }

        PathSurface p;
        if (has(f, kCompactHits)) {
            p = compact_surface(f->scene, f->triangles, f->first_triangles, hit, origin, direction, has(f, kTextureCones),
                                has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
        } else {
            p = surface_in_cone(f->scene, hit, origin, direction, has(f, kTextureCones), cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
        }
        bool foamy = false;
        if (clear && is_clear(f->scene, hit.instance)) {
            if (++faces > MAX_FACES) break;
            if (has_pool(*f)) {
                const float white = hit.front && on_pool(f->water, p.surface.n, p.position) ? foam_at(f->water, p.position.xz) : 0;
                foamy = white > 0 && random_next(random) < white;
                p.surface.n = waved(f->water, p.surface.n, p.position, 0, mistake);
            }
            if (!foamy) {
                cross_face(f->scene, hit, p, mistake, origin, direction, through, medium, random);
                bent = true;
                found_by_bounce = 0;
                --i;                // that was no bounce
                continue;
            }
        }
        if (has(f, kAgedInShader)) age_on(p, f->age, hit.instance, direction);
        if (!way.mirrored) rain_on(p, f->rain, direction, 0, has(f, kWetInShader));     // panes stay dry
        if (f->options.w != 0 || way.mirrored) {
            p.surface.base_color = 1;
            p.surface.metallic = 1;
            p.emission = 0;
        }
        if (foamy) p.surface = foam_surface();
        if (has(f, kLampsInShader) || has(f, kFreeInShader)) p.emission *= lamp_weight(f->lights, hit, p, origin, found_by_bounce, has(f, kFreeInShader), mistake);
        light += through * p.emission;
        if (i == bounces) break;

        float3 v = -direction;
        if (has(f, kLeavesInShader) && f->options.w == 0 && !way.mirrored && !foamy) {
            const Leaf leaf = leaf_or_wrong(p.leaf, p.surface, mistake);
            if (leaf.share > 0) {       // one side by chance, for both
                leaf_side(p.surface, p.geometric_normal, v, leaf, random_next(random) < 0.5);
                through *= 2;
            }
        } else p.surface.finish = kSkin;
        const float offset = mistake == kNoOffset ? 0 : leaving_offset(p.position, origin);
        origin = p.position + p.geometric_normal * offset;

        const bool in_water = clear && has_pool(*f) && any(medium < 1) && in_pool(f->water, p.position.xz) && p.position.y < f->water.level.x;
        light += through * direct_light(*f, p, v, origin, random, gave_up, in_water);
        if (has(f, kLampsInShader)) light += through * lamp_light(*f, p, v, origin, random, gave_up);
        if (has(f, kFreeInShader)) light += through * free_lamp_light(*f, p, v, origin, random, gave_up);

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
        bent = false;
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
void trace_pixel(uint3 id)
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

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_fast(uint3 id : SV_DispatchThreadID)
{
    trace_pixel(id);
}

// book-begin: small-groups
// The same for kSmallGroups. An NVIDIA GPU runs 32 threads in step, and a group
// of 64 is two such bundles. The driver gives its threads fewer registers (96
// instead of 125 on an RTX 3080), and what does not fit is put aside in memory
// before each ray and fetched afterwards. --shader-stats tells how much.
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_fast_small(uint3 id : SV_DispatchThreadID)
{
    trace_pixel(id);
}
// book-end: small-groups
