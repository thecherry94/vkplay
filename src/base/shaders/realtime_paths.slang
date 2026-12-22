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
import noise_pattern;
import path_surface;
import pathtrace;       // mis_weight, broken, add_to; not its bindings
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
static const uint SHORTEN_FROM = 2;             // paths may be ended by chance from this surface on
static const float SKY_DISTANCE = 60000;        // kSkyDistance in realtime_paths.h

// Must match FastFeature in fast_paths.h. Fixed when the pipeline is created;
// only a test on the CPU asks at run time.
static const uint kCompactHits = 2, kTextureCones = 4;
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

float brightness(float3 light) { return dot(light, float3(0.2126, 0.7152, 0.0722)); }

// The directions a ray towards a light may take, and what it would bring if
// nothing is in the way.
struct LightRay {
    float3 direction;
    float3 light;
};

LightRay sun_ray(RealtimeFrame* f, PathSurface p, float3 v, float2 u)
{
    LightRay ray = {f->paths.to_sun.xyz, float3(0)};
    if (f->paths.to_sun.w > 0) ray.direction = towards_sun(ray.direction, f->paths.to_sun.w, u);
    const float cosine = dot(p.surface.n, ray.direction);
    if (cosine > 0 && dot(p.geometric_normal, ray.direction) > 0) ray.light = brdf(p.surface, v, ray.direction) * f->paths.sun_light.rgb * cosine;
    return ray;
}

// book-begin: light-rays
// Light from the sun and the sky at a surface that a path has reached. With
// one ray for both, the one that promises more is chosen more often, and
// what it brings is divided by its chance: right on average.
float3 light_at(RealtimeFrame* f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    LightRay sun = sun_ray(f, p, v, float2(random_next(random), random_next(random)));
    LightRay sky = {float3(0, 1, 0), float3(0)};
    const uint rays = f->options.w;
    if (rays > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(p.surface, v, e.direction));
            sky.direction = e.direction;
            sky.light = brdf(p.surface, v, e.direction) * e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
        }
    }
    const float from_sun = brightness(sun.light), from_sky = brightness(sky.light);
    if (rays == 1 && from_sun > 0 && from_sky > 0) {
        const float share = clamp(from_sun / (from_sun + from_sky), 0.1, 0.9);
        const bool to_sun = random_next(random) < share;
        sun.light *= to_sun ? 1 / share : 0;
        sky.light *= to_sun ? 0 : 1 / (1 - share);
    }
    float3 light = 0;
    if (any(sun.light > 0) && !is_blocked(f, origin, sun.direction, gave_up)) light += sun.light;
    if (any(sky.light > 0) && !is_blocked(f, origin, sky.direction, gave_up)) light += sky.light;
    return light;
}
// book-end: light-rays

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
    bool sky_ray_too = f->options.z > 0;    // from the surface the path leaves, a ray was sent to the sky as well

    for (uint i = 1; i <= bounces; ++i) {   // i surfaces lie behind it, the visible one included
        Hit hit = {};
        bool missed;
        if (i < bounces) {
            bool too_many;
            hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many);
            gave_up += too_many ? 1 : 0;
            missed = !hit.found && !too_many;
        } else {
            missed = !is_blocked(f, origin, direction, gave_up);    // after the last surface only the sky counts
        }
        if (missed) {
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
        light += through * p.emission;
        const float3 v = -direction;
        origin = p.position + p.geometric_normal * leaving_offset(p.position, origin);
        light += through * light_at(f, p, v, origin, random, gave_up);
        sky_ray_too = f->options.w > 0;

        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;
        through *= b.weight;
        found = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);
        if (i + 1 >= SHORTEN_FROM) {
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
    for (uint i = 0; i < 7; ++i) {
        u[i] = f->options.y == 0 ? random_next(random) : pattern(pixel, frame + f->paths.options.y * 4096, i);
    }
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
    if (f->options.z > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(u[5], u[6]));
        const float cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(g.geometric_normal, e.direction) > 0 && !is_blocked(f, origin, e.direction, gave_up)) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(s, v, e.direction));
            const float3 light = e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
            diffuse += (brdf_diffuse(s, v, e.direction) + brdf_multiple(s, v, e.direction)) * light;
            specular += brdf_specular(s, v, e.direction) * light;
        }
    }
    const bool mirrored = u[4] < specular_share(s, dot(s.n, v));    // as brdf_sample decided
    diffuse_light[pixel] = float4(usable(f, diffuse / shares.diffuse), distance_to_hit);
    specular_light[pixel] = float4(usable(f, specular / shares.specular), mirrored ? distance_to_hit : 0);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: signals
