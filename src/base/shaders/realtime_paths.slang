// Light for real-time pictures: starts at the surfaces the rasterizer found
// and sends one ray to the sun and one path of a few bounces from each. What
// comes out is noisy, and made for a filter: diffuse and specular light
// apart, without the colour of the material. Formats and meaning of the
// images: base/realtime_paths.h. The reference is pathtrace.slang, from which
// everything the two have in common is taken.
//
// Set 0 is the texture table, set 1 the G-buffer and what is declared here.
import environment;
import gbuffer;
import material_split;
import path_surface;
import pathtrace;       // mis_weight, lamp_weight, broken, add_to; not its bindings
import pbr;
import pbr_sample;
import random;
import raytrace;
import realtime_frame;
import scene_data;
import sun_ray;

struct PathsPush {
    RealtimeFrame* frame;
    uint first_row, row_count;      // this dispatch's band
};
[[vk::push_constant]] ConstantBuffer<PathsPush> band;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure scene_world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_light;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_light;
[[vk::binding(9, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> sun_visibility;

static const uint MAX_REALTIME_BOUNCES = 16;     // kMaxRealtimeBounces in realtime_paths.h
static const uint LATE_ROULETTE = 4;            // paths may be ended by chance from this surface on: only long ones, for tests
static const float SKY_DISTANCE = 60000;        // kSkyDistance in realtime_paths.h

// Must match FastFeature in fast_paths.h. Fixed when the pipeline is created;
// only a test on the CPU asks at run time.
static const uint kCompactHits = 2, kTextureCones = 4, kEarlyRoulette = 8;
static const uint kLampsInShader = 256;     // pathtracer.h: lamps are chosen on purpose
[[vk::constant_id(0)]] const uint pipeline_features = 0;

bool has(RealtimeFrame* f, uint feature)
{
    __target_switch
    {
    case cpp: return (uint(f->paths.limits.y) & feature) != 0;
    default: return (pipeline_features & feature) != 0;
    }
}

bool is_blocked(RealtimeFrame* f, float3 origin, float3 direction, inout uint gave_up)
{
    bool too_many;
    const bool result = ray_blocked_checked(scene_world, f->paths.scene, origin, direction, 0, 1e9, too_many);
    gave_up += too_many ? 1 : 0;
    return result;
}

// book-begin: light-rays
// Light at a surface that a path has reached: a ray to the sun and, if
// wanted, one to the sky. Without that one the path finds the sky by itself,
// when it leaves in the direction of a gap.
float3 light_at(RealtimeFrame* f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    float3 light = 0;
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(random_next(random), random_next(random)));
    const float height = dot(p.surface.n, to_sun);
    if (any(f->paths.sun_light.rgb > 0) && height > 0 && dot(p.geometric_normal, to_sun) > 0 && !is_blocked(f, origin, to_sun, gave_up)) {
        light += brdf(p.surface, v, to_sun) * f->paths.sun_light.rgb * height;
    }
    if (f->options.z > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0 && !is_blocked(f, origin, e.direction, gave_up)) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(p.surface, v, e.direction));
            light += brdf(p.surface, v, e.direction) * e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
        }
    }
    return light;
}
// book-end: light-rays

// book-begin: lamps
// The list of lamps as the visible surface uses it, or as later ones do, which
// look at fewer candidates.
LightListRef lamps_for(RealtimeFrame* f, bool visible)
{
    LightListRef lamps = f->paths.lights;
    if (!visible) lamps.candidates = f->options.w;
    return lamps;
}

// A lamp chosen on purpose, as in lamp_light of pathtrace.slang: its light
// times the cosine and the weight, or 0 if something is in the way. Not yet
// scattered, because the visible surface wants its diffuse and its specular
// part apart. The path that leaves the same surface brings the other half.
ChosenLight lamp_from(RealtimeFrame* f, LightListRef lamps, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    const uint mistake = f->paths.options.z;
    ChosenLight chosen = choose_light(lamps, f->paths.scene, p, v, origin, mistake, random);
    if (!any(chosen.light > 0)) return chosen;
    bool too_many;
    const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, chosen.ray, 0, 1, too_many);
    gave_up += too_many ? 1 : 0;
    if (blocked) chosen.light = 0;
    else if (mistake != kNoLampWeight) chosen.light *= mis_weight(chosen.claim, brdf_pdf(p.surface, v, chosen.direction));
    return chosen;
}

// The same for a surface that the picture shows, by itself or in a mirror:
// what the lamp adds to its diffuse and to its specular light, without the
// material's share (material_shares). A path that leaves this surface in
// arriving_light must be weighted against it, and is: it assumes that the
// surface it starts from has asked for lamps here, and only here.
void add_lamp(RealtimeFrame* f, Surface s, float3 position, float3 geometric_normal, float3 v, float3 origin, inout Random random,
              inout float3 diffuse, inout float3 specular, inout uint gave_up)
{
    if (!has(f, kLampsInShader) || f->paths.lights.candidates == 0) return;
    const PathSurface here = {s, position, geometric_normal, float3(0)};
    const ChosenLight lamp = lamp_from(f, lamps_for(f, true), here, v, origin, random, gave_up);
    if (!any(lamp.light > 0)) return;
    diffuse += (brdf_diffuse(s, v, lamp.direction) + brdf_multiple(s, v, lamp.direction)) * lamp.light;
    specular += brdf_specular(s, v, lamp.direction) * lamp.light;
}
// book-end: lamps

// book-begin: arriving
// The light that arrives at the visible surface from `direction`, along one
// random path. `found`: the probability with which the direction was chosen.
// distance: to the first thing met, SKY_DISTANCE if there is none, 0 if that
// is not known.
float3 arriving_light(RealtimeFrame* f, float3 origin, float3 direction, float found, inout Random random,
                      out float distance_to_hit, inout uint gave_up)
{
    const uint bounces = clamp(f->paths.options.x, 1, MAX_REALTIME_BOUNCES);
    const SceneRef scene = f->paths.scene;
    const float sky_strength = f->paths.sun_light.w;
    float3 light = 0, through = 1;
    distance_to_hit = 0;
    Cone cone = {0, cone_from(found)};
    bool sky_ray_too = f->options.y > 0;    // from the surface the path leaves, a ray was sent to the sky as well
    LightListRef lamps = lamps_for(f, true);        // that surface has chosen among these

    for (uint i = 1; i <= bounces; ++i) {   // i surfaces lie behind it, the visible one included
        bool too_many;
        const Hit hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many);
        gave_up += too_many ? 1 : 0;
        if (!hit.found && !too_many) {
            if (i == 1) distance_to_hit = SKY_DISTANCE;
            float weight = 1;
            if (sky_ray_too && f->paths.options.z != kSkyTwice) weight = mis_weight(found, environment_pdf(f->paths.environment, direction));
            if (sky_strength > 0) light += through * environment_light(f->paths.environment, direction) * (sky_strength * weight);
        }
        if (!hit.found) break;

        PathSurface p;
        if (has(f, kCompactHits)) {
            p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones), cone);
        } else {
            p = surface_at(scene, hit, direction);
        }
        if (i == 1) distance_to_hit = min(distance(p.position, origin), SKY_DISTANCE);
        if (has(f, kLampsInShader)) p.emission *= lamp_weight(lamps, hit, p, origin, found, f->paths.options.z);
        light += through * p.emission;
        if (i == bounces) break;    // beyond the last surface only the sky counts, and what glows
        const float3 v = -direction;
        origin = p.position + p.geometric_normal * leaving_offset(p.position, origin);
        light += through * light_at(f, p, v, origin, random, gave_up);
        lamps = lamps_for(f, false);
        if (has(f, kLampsInShader) && lamps.candidates > 0) {
            const ChosenLight lamp = lamp_from(f, lamps, p, v, origin, random, gave_up);
            if (any(lamp.light > 0)) light += through * brdf(p.surface, v, lamp.direction) * lamp.light;
        }
        sky_ray_too = f->options.z > 0;

        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;
        through *= b.weight;
        found = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);
        if (i + 1 >= (has(f, kEarlyRoulette) ? 2 : LATE_ROULETTE)) {
            const float survive = min(max(through.x, max(through.y, through.z)), 0.95);
            if (!(random_next(random) < survive)) break;
            through /= survive;
        }
    }
    return light;
}
// book-end: arriving

// Damaged numbers count as darkness: a filter would carry a NaN to all
// neighbours and into all later frames.
float3 usable(RealtimeFrame* f, float3 light)
{
    if (!broken(light)) return min(light, 65000);
    add_to(&f->paths.counters->dropped, 1);
    return 0;
}

// Light brighter than the limit is dimmed to it, if there is a limit.
float3 limited(RealtimeFrame* f, float3 light)
{
    const float most = f->paths.limits.x, brightest = max(light.x, max(light.y, light.z));
    return most > 0 && brightest > most ? light * (most / brightest) : light;
}

// book-begin: signals
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_paths(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = band.frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;

    const GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists) {
        diffuse_light[pixel] = 0;
        specular_light[pixel] = 0;
        sun_visibility[pixel] = 0;
        return;
    }
    const uint frame = f->paths.options.z == kFrozenNoise ? 0 : f->options.x;
    Random random = random_start(pixel, frame + f->paths.options.y * 0x9E3779B9u);
    float u[7];
    for (uint i = 0; i < 7; ++i) u[i] = random_next(random);
    const float3 v = normalize(f->paths.view.camera.xyz - g.position);
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, f->paths.view.camera.xyz);
    uint gave_up = 0;

    // The sun: only whether it is seen. Its light needs no random numbers
    // and is added where the picture is put together.
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(u[0], u[1]));
    const bool sunny = any(f->paths.sun_light.rgb > 0) && dot(g.geometric_normal, to_sun) > 0 && !is_blocked(f, origin, to_sun, gave_up);
    sun_visibility[pixel] = sunny ? 1 : 0;

    // Everything else. A direction chosen for one part of the material tells
    // something about the other part too, so each path counts for both.
    const Surface s = g.surface;
    const MaterialShares shares = material_shares(s, v);
    float3 diffuse = 0, specular = 0;
    float distance_to_hit = 0;
    const BrdfSample b = brdf_sample(s, v, float3(u[2], u[3], u[4]));
    if (b.pdf > 0 && dot(g.geometric_normal, b.direction) > 0) {
        const float3 light = limited(f, arriving_light(f, origin, b.direction, b.pdf, random, distance_to_hit, gave_up)) * (dot(s.n, b.direction) / b.pdf);
        diffuse = (brdf_diffuse(s, v, b.direction) + brdf_multiple(s, v, b.direction)) * light;
        specular = brdf_specular(s, v, b.direction) * light;
    }
    if (f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(u[5], u[6]));
        const float cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(g.geometric_normal, e.direction) > 0 && !is_blocked(f, origin, e.direction, gave_up)) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(s, v, e.direction));
            const float3 light = e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
            diffuse += (brdf_diffuse(s, v, e.direction) + brdf_multiple(s, v, e.direction)) * light;
            specular += brdf_specular(s, v, e.direction) * light;
        }
    }
    add_lamp(f, s, g.position, g.geometric_normal, v, origin, random, diffuse, specular, gave_up);
    const bool mirrored = u[4] < specular_share(s, dot(s.n, v));    // as brdf_sample decided
    diffuse_light[pixel] = float4(usable(f, diffuse / shares.diffuse), distance_to_hit);
    specular_light[pixel] = float4(usable(f, specular / shares.specular), mirrored ? distance_to_hit : 0);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: signals
