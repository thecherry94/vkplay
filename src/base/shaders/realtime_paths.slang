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
import guides_core;     // mirror_direction
import material_split;
import mirrors;
import path_surface;
import pathtrace;       // mis_weight, lamp_weight, broken, add_to; not its bindings
import pbr;
import pbr_sample;
import random;
import raytrace;
import realtime_frame;
import scene_data;
import sun_ray;
import ways;

struct PathsPush {
    RealtimeFrame* frame;
    uint first_row, row_count;      // this dispatch's band
};
[[vk::push_constant]] ConstantBuffer<PathsPush> band;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure scene_world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_light;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_light;
[[vk::binding(9, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> sun_visibility;
// What smooth mirrors show, see LightSignals in realtime_paths.h.
[[vk::binding(15, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_place;
[[vk::binding(16, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_normals;
[[vk::binding(17, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_color;
[[vk::binding(18, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_direct;
[[vk::binding(19, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_came;      // only with kMirrorsMove
// Shadows of moving things, apart from all other light; only with kMovingShadows.
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> lost_light;
[[vk::binding(25, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> shadow_way;
[[vk::binding(27, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> whole_light;
[[vk::binding(26, 1)]] Texture2D<float4> moved_image;        // a: 1 = the surface belongs to something that can move
static bool told_apart;             // light that something moving stops is not simply gone, but `lost`
static uint seen_things;            // by all rays of a path: kEverything, or kStayingThings, as if nothing else were there
static float3 lost_on_the_way;      // by the path that arriving_light has followed last
static bool met_something_moving;   // that path did, before anything else

static const uint MAX_REALTIME_BOUNCES = 16;     // kMaxRealtimeBounces in realtime_paths.h
static const uint LATE_ROULETTE = 4;            // paths may be ended by chance from this surface on: only long ones, for tests
static const float LONGER_LIFE = 2;             // how many times as likely as its share of light a path lives on
static const float SKY_DISTANCE = 60000;        // kSkyDistance in realtime_paths.h

// Must match FastFeature in fast_paths.h. Fixed when the pipeline is created;
// only a test on the CPU asks at run time.
static const uint kCompactHits = 2, kTextureCones = 4, kEarlyRoulette = 8, kOneLaterRay = 32, kOneVisibleRay = 64,
                  kMovingHits = 1024, kDeformingHits = 2048, kMirrorsMove = 4096;
static const uint kLampsInShader = 256;     // pathtracer.h: lamps are chosen on purpose
static const uint kWetInShader = 8192;      // likewise: rain has made something wet
static const uint kMovingShadows = 32768;   // realtime_paths.h: shadows of moving things are kept apart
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
// What a surface gets from the sun, the sky and a lamp that was chosen, each if
// nothing is in the way. Finding that out costs a ray each, and rays are most
// of the time a frame takes. With `one`, the three share a ray: one of them is
// kept, as likely as the light it promises, and stands for all. Promises are
// added up to divide by the chance, so the mean stays the same whatever they
// are worth; the better they are, the less noise.
static const uint kNoLamp = 0xffffffff;
struct Lights {
    bool one;
    float3 diffuse, specular;   // light that has arrived; a later surface puts all of it into `diffuse`
    float promised, kept;       // brightness of all together, and of the one that is kept
    float3 ray;                 // the kept one: nothing may be between 0 and `end` times this
    float end;
    uint lamp;                  // the instance it leads to, or kNoLamp
    float3 kept_diffuse, kept_specular;
    float3 lost_diffuse, lost_specular;     // to something that can move:
    float3 lost_ray;
    float lost_end;
    Hit blocker;
};
Lights no_light_yet(bool one)
{
    Lights l = {};
    l.one = one;
    return l;
}

// book-begin: arrives
// Adds light that comes along `ray`, if it gets here. If something is in its way
// that can move, and nothing else, it is lost. Not if that is the lamp itself, of
// which only the near side is seen: without it there would be no light either.
void arrive(RealtimeFrame* f, inout Lights l, float3 origin, float3 ray, float end, uint lamp, float3 diffuse, float3 specular, inout uint gave_up)
{
    // A loop, because a second copy of the ray's code would cost time in every
    // pixel, also where no second ray is needed.
    uint things = seen_things;
    bool lost = false;
    Hit mover;
    for (uint rays = 0; rays < (has(f, kMovingShadows) ? 2 : 1); ++rays) {
        bool too_many;
        float unused;
        Hit blocker;
        const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, ray, 0, end, too_many, unused, blocker, things);
        gave_up += too_many ? 1 : 0;
        if (!blocked) break;
        // The ray has stopped at whatever it found first.
        if (!has(f, kMovingShadows) || !told_apart || lost || !blocker.found || blocker.instance < f->ways.first_traveller) return;
        if (blocker.instance == lamp && f->paths.options.z != kLampInItsOwnLight) return;
        lost = true;
        mover = blocker;
        things = kStayingThings;
    }
    if (lost) {
        l.lost_diffuse += diffuse;
        l.lost_specular += specular;
        l.lost_ray = ray;
        l.lost_end = end;
        l.blocker = mover;
    } else {
        l.diffuse += diffuse;
        l.specular += specular;
    }
}
// book-end: arrives

void promise(RealtimeFrame* f, inout Lights l, float3 origin, float3 ray, float end, float3 diffuse, float3 specular, inout Random random,
             inout uint gave_up, uint lamp = kNoLamp)
{
    if (!l.one) {
        arrive(f, l, origin, ray, end, lamp, diffuse, specular, gave_up);
        return;
    }
    const float bright = dot(diffuse + specular, float3(0.2126, 0.7152, 0.0722));
    const float u = random_next(random);
    if (!(bright > 0)) return;
    l.promised += bright;
    if (u * l.promised >= bright) return;
    l.kept = bright;
    l.ray = ray;
    l.end = end;
    l.lamp = lamp;
    l.kept_diffuse = diffuse;
    l.kept_specular = specular;
}

// The ray for the one that was kept.
void settle(RealtimeFrame* f, inout Lights l, float3 origin, inout uint gave_up)
{
    if (!l.one || !(l.promised > 0)) return;
    const float share = f->paths.options.z == kKeptAlone ? 1 : l.promised / l.kept;
    arrive(f, l, origin, l.ray, l.end, l.lamp, l.kept_diffuse * share, l.kept_specular * share, gave_up);
}

// The sun and, if wanted, the sky at a surface that a path has reached.
// Without that ray the path finds the sky by itself, when it leaves in the
// direction of a gap.
void light_at(RealtimeFrame* f, PathSurface p, float3 v, float3 origin, inout Lights lights, inout Random random, inout uint gave_up)
{
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(random_next(random), random_next(random)));
    const float height = dot(p.surface.n, to_sun);
    if (any(f->paths.sun_light.rgb > 0) && height > 0 && dot(p.geometric_normal, to_sun) > 0) {
        promise(f, lights, origin, to_sun, 1e9, brdf(p.surface, v, to_sun) * f->paths.sun_light.rgb * height, 0, random, gave_up);
    }
    if (f->options.z > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(p.surface, v, e.direction));
            promise(f, lights, origin, e.direction, 1e9,
                    brdf(p.surface, v, e.direction) * e.light * (f->paths.sun_light.w * cosine * weight / e.pdf), 0, random, gave_up);
        }
    }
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
// times the cosine and the weight, if nothing is in the way. Not yet
// scattered, because the visible surface wants its diffuse and its specular
// part apart. The path that leaves the same surface brings the other half.
// scattered: that path was sent out by scattered_sample, because what the
// surface mirrors is somebody else's business.
ChosenLight lamp_from(RealtimeFrame* f, LightListRef lamps, PathSurface p, float3 v, float3 origin, bool scattered, inout Random random)
{
    const uint mistake = f->paths.options.z;
    if (scattered) p.surface.roughness = 1;     // a lamp that is mirrored should not be preferred
    ChosenLight chosen = choose_light(lamps, f->paths.scene, p, v, origin, mistake, random);
    if (any(chosen.light > 0) && mistake != kNoLampWeight) {
        const float other = scattered ? scattered_pdf(p.surface, chosen.direction) : brdf_pdf(p.surface, v, chosen.direction);
        chosen.light *= mis_weight(chosen.claim, other);
    }
    return chosen;
}

// The same for a surface that the picture shows, by itself or in a mirror:
// what the lamp adds to its diffuse and to its specular light, without the
// material's share (material_shares). A path that leaves this surface in
// arriving_light must be weighted against it, and is: it assumes that the
// surface it starts from has asked for lamps here, and only here.
void add_lamp(RealtimeFrame* f, Surface s, float3 position, float3 geometric_normal, float3 v, float3 origin, bool scattered,
              inout Lights lights, inout Random random, inout uint gave_up)
{
    if (!has(f, kLampsInShader) || f->paths.lights.candidates == 0) return;
    const PathSurface here = {s, position, geometric_normal, float3(0)};
    const ChosenLight lamp = lamp_from(f, lamps_for(f, true), here, v, origin, scattered, random);
    if (!any(lamp.light > 0)) return;
    promise(f, lights, origin, lamp.ray, 1, (brdf_diffuse(s, v, lamp.direction) + brdf_multiple(s, v, lamp.direction)) * lamp.light,
            brdf_specular(s, v, lamp.direction) * lamp.light, random, gave_up, lamp.instance);
}
// book-end: lamps

// book-begin: arriving
// The light that arrives at the visible surface from `direction`, along one
// random path. `found`: the probability with which the direction was chosen.
// distance: to the first thing met, SKY_DISTANCE if there is none, 0 if that
// is not known. behind: surfaces the path has touched already.
float3 arriving_light(RealtimeFrame* f, float3 origin, float3 direction, float found, uint behind, inout Random random,
                      out float distance_to_hit, inout uint gave_up)
{
    lost_on_the_way = 0;
    met_something_moving = false;
    const uint bounces = clamp(f->paths.options.x, 1, MAX_REALTIME_BOUNCES);
    const SceneRef scene = f->paths.scene;
    const float sky_strength = f->paths.sun_light.w;
    float3 light = 0, through = 1;
    distance_to_hit = 0;
    Cone cone = {0, cone_from(found)};
    bool sky_ray_too = f->options.y > 0;    // from the surface the path leaves, a ray was sent to the sky as well
    LightListRef lamps = lamps_for(f, true);        // that surface has chosen among these

    for (uint i = behind; i <= bounces; ++i) {   // i surfaces lie behind it, the visible one included
        bool too_many;
        const Hit hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many, seen_things);
        gave_up += too_many ? 1 : 0;
        if (i == behind) met_something_moving = hit.found && hit.instance >= f->ways.first_traveller;
        if (!hit.found && !too_many) {
            if (i == behind) distance_to_hit = SKY_DISTANCE;
            float weight = 1;
            if (sky_ray_too && f->paths.options.z != kSkyTwice) weight = mis_weight(found, environment_pdf(f->paths.environment, direction));
            if (sky_strength > 0) light += through * environment_light(f->paths.environment, direction) * (sky_strength * weight);
        }
        if (!hit.found) break;

        PathSurface p;
        if (has(f, kCompactHits)) {
            p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones),
                                has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) ? kWetOnAverage : kDry);
        } else {
            p = surface_at(scene, hit, direction, has(f, kWetInShader) ? kWetOnAverage : kDry);
        }
        if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, false);
        if (i == behind) distance_to_hit = min(distance(p.position, origin), SKY_DISTANCE);
        if (has(f, kLampsInShader)) p.emission *= lamp_weight(lamps, hit, p, origin, found, f->paths.options.z);
        light += through * p.emission;
        if (i == bounces) break;    // beyond the last surface only the sky counts, and what glows
        const float3 v = -direction;
        origin = p.position + p.geometric_normal * leaving_offset(p.position, origin);
        lamps = lamps_for(f, false);
        Lights lights = no_light_yet(has(f, kOneLaterRay));
        light_at(f, p, v, origin, lights, random, gave_up);
        if (has(f, kLampsInShader) && lamps.candidates > 0) {
            const ChosenLight lamp = lamp_from(f, lamps, p, v, origin, false, random);
            if (any(lamp.light > 0)) promise(f, lights, origin, lamp.ray, 1, brdf(p.surface, v, lamp.direction) * lamp.light, 0, random, gave_up, lamp.instance);
        }
        settle(f, lights, origin, gave_up);
        light += through * lights.diffuse;
        lost_on_the_way += through * lights.lost_diffuse;
        sky_ray_too = f->options.z > 0;

        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;
        through *= b.weight;
        found = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);
        // book-begin: longer-life
        // Chance ends paths that carry little light, and those that live on
        // carry theirs as well. With a chance equal to its share of light a
        // path is worth 1 or nothing, which swims behind a filter. Twice the
        // share takes most of that back and keeps half of the saved rays.
        if (i + 1 >= (has(f, kEarlyRoulette) ? 2 : LATE_ROULETTE)) {
            const float survive = min(LONGER_LIFE * max(through.x, max(through.y, through.z)), 1);
            if (!(random_next(random) < survive)) break;
            if (f->paths.options.z != kEndedUnpaid) through /= survive;
        }
        // book-end: longer-life
    }
    return light;
}
// book-end: arriving

// book-begin: shadow-came
// How many pixels away this shadow was a frame ago. The thing that casts it was
// somewhere else, and the line from the lamp through that place met the plane of
// the surface somewhere else.
float2 pixel_at(ViewRays view, float3 from_camera)
{
    const float3 off = from_camera / dot(from_camera, view.ahead.xyz) - view.forward.xyz;
    const float2 at = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz), dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz));
    return at * 0.5 * float2(view.size.xy);
}
float2 shadow_came(RealtimeFrame* f, GSurface g, float3 origin, Lights l)
{
    const float3 thing = origin + l.lost_ray * l.blocker.t - way_of(l.blocker, f->paths.scene, f->ways);
    const float3 along = l.lost_end == 1 ? thing - (origin + l.lost_ray) : -l.lost_ray;     // from the lamp, or from the sky
    const float down = dot(along, g.geometric_normal);
    if (!(abs(down) > 1e-3 * length(along))) return 0;
    const ViewRays view = f->paths.view;
    const float3 here = g.position - view.camera.xyz;
    const float3 there = thing + along * (dot(g.position - thing, g.geometric_normal) / down) - view.camera.xyz;
    if (!(dot(there, view.ahead.xyz) > 0)) return 0;
    return clamp(pixel_at(view, there) - pixel_at(view, here), -64, 64);
}
// book-end: shadow-came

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
        if (has(f, kMovingShadows)) lost_light[pixel] = whole_light[pixel] = shadow_way[pixel] = 0;
        return;
    }
    const uint frame = f->paths.options.z == kFrozenNoise ? 0 : f->options.x;
    Random random = random_start(pixel, frame + f->paths.options.y * 0x9E3779B9u);
    float u[7];
    for (uint i = 0; i < 7; ++i) u[i] = random_next(random);
    const float3 v = normalize(f->paths.view.camera.xyz - g.position);
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, f->paths.view.camera.xyz);
    uint gave_up = 0;
    // The shadows of a thing on itself move along with it, and stay where they are.
    seen_things = kEverything;
    told_apart = has(f, kMovingShadows) && moved_image.Load(int3(int2(pixel), 0)).a == 0;

    // The sun: only whether it is seen. Its light needs no random numbers
    // and is added where the picture is put together.
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(u[0], u[1]));
    float sun = 0;
    if (any(f->paths.sun_light.rgb > 0) && dot(g.geometric_normal, to_sun) > 0) {
        bool too_many;
        float blocked_at;
        const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, to_sun, 0, 1e9, too_many, blocked_at);
        gave_up += too_many ? 1 : 0;
        sun = blocked ? -blocked_at : 1;
    }
    sun_visibility[pixel] = sun;

    // Everything else. A direction chosen for one part of the material tells
    // something about the other part too, so each path counts for both.
    const Surface s = g.surface;
    const MaterialShares shares = material_shares(s, v);
    float3 diffuse = 0, specular = 0, lost_diffuse = 0, lost_specular = 0;
    float distance_to_hit = 0;
    // What a smooth mirror shows is the business of cs_mirrors; here is left what
    // it scatters.
    const bool mirror = f->paths.limits.w > 0 && is_mirror(s);
    const BrdfSample b = mirror ? scattered_sample(s, v, float2(u[2], u[3])) : brdf_sample(s, v, float3(u[2], u[3], u[4]));
    if (b.pdf > 0 && dot(g.geometric_normal, b.direction) > 0) {
        const float weight = dot(s.n, b.direction) / b.pdf;
        const float3 as_diffuse = brdf_diffuse(s, v, b.direction) + brdf_multiple(s, v, b.direction), as_specular = brdf_specular(s, v, b.direction);
        float3 light = 0, lost = 0;
        // book-begin: behind
        // A path that meets something moving at once is followed again as if that
        // were not there, to the lamps, the sky and the walls behind it. That light
        // is lost, too. A loop for the same reason as in arrive().
        const bool apart = told_apart;
        for (uint paths = 0; paths < (has(f, kMovingShadows) ? 2 : 1); ++paths) {
            float met_at;
            const float3 found = limited(f, arriving_light(f, origin, b.direction, b.pdf, 1, random, met_at, gave_up));
            if (paths == 0) {
                light = found;
                lost = lost_on_the_way;
                distance_to_hit = met_at;
            } else {
                lost += found;
            }
            if (!told_apart || !met_something_moving) break;
            seen_things = kStayingThings;
            told_apart = false;
        }
        seen_things = kEverything;
        told_apart = apart;
        // book-end: behind
        diffuse = as_diffuse * (light * weight);
        specular = as_specular * (light * weight);
        lost_diffuse = as_diffuse * (lost * weight);
        lost_specular = as_specular * (lost * weight);
    }
    Lights lights = no_light_yet(has(f, kOneVisibleRay));
    if (f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(u[5], u[6]));
        const float cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(g.geometric_normal, e.direction) > 0) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, mirror ? scattered_pdf(s, e.direction) : brdf_pdf(s, v, e.direction));
            const float3 light = e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
            promise(f, lights, origin, e.direction, 1e9, (brdf_diffuse(s, v, e.direction) + brdf_multiple(s, v, e.direction)) * light,
                    brdf_specular(s, v, e.direction) * light, random, gave_up);
        }
    }
    add_lamp(f, s, g.position, g.geometric_normal, v, origin, mirror, lights, random, gave_up);
    settle(f, lights, origin, gave_up);
    diffuse += lights.diffuse;
    specular += lights.specular;
    if (has(f, kMovingShadows)) {
        // The filters get the light as if nothing moved, and moving_shadows.slang the difference.
        lost_diffuse += lights.lost_diffuse;
        lost_specular = is_mirror(s) ? float3(0) : lost_specular + lights.lost_specular;    // a mirror shows somebody else's
        diffuse += lost_diffuse;
        specular += lost_specular;
        const bool seen = any(lights.lost_diffuse + lights.lost_specular > 0);
        // Both parts count as much as they do in the picture, but the pattern of the material does not.
        const float3 bright = float3(0.2126, 0.7152, 0.0722);
        const float of_diffuse = dot(shares.diffuse, bright), of_specular = is_mirror(s) ? 0 : dot(shares.specular, bright);
        const float both = of_diffuse + of_specular;
        const float3 count_diffuse = of_diffuse / (both * shares.diffuse), count_specular = of_specular / (both * shares.specular);
        lost_light[pixel] = float4(usable(f, lost_diffuse * count_diffuse + lost_specular * count_specular), 0);
        whole_light[pixel] = float4(usable(f, diffuse * count_diffuse + specular * count_specular), 0);
        shadow_way[pixel] = seen ? float4(shadow_came(f, g, origin, lights), length(lights.lost_ray) * lights.blocker.t, 0) : float4(0);
    }
    diffuse_light[pixel] = float4(usable(f, diffuse / shares.diffuse), distance_to_hit);
    if (!mirror) {
        const bool mirrored = u[4] < specular_share(s, dot(s.n, v));    // as brdf_sample decided
        specular_light[pixel] = float4(usable(f, specular / shares.specular), mirrored ? distance_to_hit : 0);
    }
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: signals

// book-begin: mirrors
// Looking through a mirror. Water shows a picture as sharp as the world, so
// its noise cannot be blurred away on the water: that would blur the picture.
// Instead, one ray in the exact mirror direction finds the surface that is
// seen there, and from then on that one is treated like a surface seen
// directly: its colour, its glow and the sun on it are exact, and only the
// rest of its light is left to a random path and to the filter, which is told
// where that surface lies (denoise.slang).
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_mirrors(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = band.frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;

    const GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists || f->paths.limits.w == 0 || !is_mirror(g.surface)) {
        mirror_place[pixel] = 0;
        return;
    }
    const float3 eye = f->paths.view.camera.xyz;
    const float3 v = normalize(eye - g.position);
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, eye);
    seen_things = kEverything;
    told_apart = false;             // what mirrors show has only its one memory
    const uint frame = f->paths.options.z == kFrozenNoise ? 0 : f->options.x;
    Random random = random_start(pixel, (frame + f->paths.options.y * 0x9E3779B9u) ^ 0x5bd1e995u);
    const float3 direction = mirror_direction(v, g.surface.n, g.geometric_normal);
    const SceneRef scene = f->paths.scene;
    uint gave_up = 0;
    float3 light = 0, color = 0, direct = 0;
    float4 place = float4(direction * SKY_DISTANCE, SKY_DISTANCE), normals = 0;

    bool too_many;
    const Hit hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many);
    gave_up += too_many ? 1 : 0;
    if (hit.found) {
        PathSurface p;
        if (has(f, kCompactHits)) {
            // As fine as the pixel is where it meets the mirror.
            const float pixel_angle = 2 * length(f->paths.view.down.xyz) / f->paths.view.size.y;
            Cone cone = {pixel_angle * distance(g.position, eye), pixel_angle + g.surface.roughness * g.surface.roughness};
            p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones),
                                has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) ? kWetCloseBy : kDry);
        } else {
            p = surface_at(scene, hit, direction, has(f, kWetInShader) ? kWetCloseBy : kDry);
        }
        if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, true);
        const float3 back = -direction;
        place = float4(p.position - eye, distance(p.position, origin));
        normals = float4(oct_encode(p.surface.n), oct_encode(p.geometric_normal));
        const MaterialShares shares = material_shares(p.surface, back);
        color = shares.diffuse + shares.specular;
        const float3 leaving = p.position + p.geometric_normal * leaving_offset(p.position, origin);

        // The sun's centre, so that its edge is not another source of noise.
        const float3 to_sun = f->paths.to_sun.xyz;
        const float height = dot(p.surface.n, to_sun);
        direct = p.emission;
        const bool lit = f->paths.options.x > 1;    // else this surface is one too many
        if (lit && any(f->paths.sun_light.rgb > 0) && height > 0 && dot(p.geometric_normal, to_sun) > 0 && !is_blocked(f, leaving, to_sun, gave_up)) {
            direct += brdf(p.surface, back, to_sun) * f->paths.sun_light.rgb * height;
        }

        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, back, u);
        if (lit && b.pdf > 0 && dot(p.geometric_normal, b.direction) > 0) {
            float unused;
            light = b.weight * limited(f, arriving_light(f, leaving, b.direction, b.pdf, 2, random, unused, gave_up));
        }
        Lights lights = no_light_yet(has(f, kOneVisibleRay));
        if (lit && f->options.y > 0 && f->paths.sun_light.w > 0) {
            const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
            const float cosine = dot(p.surface.n, e.direction);
            if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
                promise(f, lights, leaving, e.direction, 1e9, brdf(p.surface, back, e.direction) * e.light *
                        (f->paths.sun_light.w * cosine * mis_weight(e.pdf, brdf_pdf(p.surface, back, e.direction)) / e.pdf), 0, random, gave_up);
            }
        }
        if (lit) add_lamp(f, p.surface, p.position, p.geometric_normal, back, leaving, false, lights, random, gave_up);
        settle(f, lights, leaving, gave_up);
        light += lights.diffuse + lights.specular;
    } else if (!too_many && f->paths.sun_light.w > 0) {
        direct = environment_light(f->paths.environment, direction) * f->paths.sun_light.w;
    }
    // Only where there is something. Nobody asks elsewhere, and most pixels are no mirrors.
    if (has(f, kMirrorsMove) && hit.found) mirror_came[pixel] = float4(way_of(hit, scene, f->ways), 0);
    mirror_place[pixel] = place;
    mirror_normals[pixel] = normals;
    mirror_color[pixel] = float4(color, 0);
    mirror_direct[pixel] = float4(usable(f, direct), 0);
    specular_light[pixel] = float4(hit.found ? usable(f, light / max(color, 1e-3)) : float3(0), place.w);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: mirrors
