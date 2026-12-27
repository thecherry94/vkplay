// Light for real-time pictures: starts at the surfaces the rasterizer found
// and sends one ray to the sun and one path of a few bounces from each. What
// comes out is noisy, and made for a filter: diffuse and specular light
// apart, without the colour of the material. Formats and meaning of the
// images: base/realtime_paths.h. The reference is pathtrace.slang, from which
// everything the two have in common is taken.
//
// Set 0 is the texture table, set 1 the G-buffer and what is declared here.
import aged;
import air_near;
import clear;
import surface_mark;
import roundness;
import cloud_shade;
import environment;
import free_lamps;
import gbuffer;
import glass;
import guides_core;     // mirror_direction
import leaves;
import material_split;
import mirrors;
import pane_sheets;
import path_features;
import path_surface;
import pathtrace;       // mis_weight, lamp_weight, broken, add_to; not its bindings
import pbr;
import pbr_sample;
import random;
import rain_data;
import raytrace;
import realtime_frame;
import scene_data;
import sun_ray;
import ways;

struct PathsPush {
    RealtimeFrame* frame;          // for realtime_compose.slang; here it comes as whole_frame
    uint first_row, row_count;      // this dispatch's band
    uint first_column, column_count;        // cs_panes: and only this much of it
};
[[vk::push_constant]] ConstantBuffer<PathsPush> band;
// book-begin: whole-frame
// What is the same for the whole frame. Every ray reads some of it. Behind an
// address, each number read has to be kept in a register of every thread; a
// uniform buffer lies so close by that it is simply read again.
typealias Frame = ConstantBuffer<RealtimeFrame, ScalarDataLayout>;
[[vk::binding(29, 1)]] Frame whole_frame;
// book-end: whole-frame
[[vk::binding(6, 1)]] RaytracingAccelerationStructure scene_world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_light;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_light;
[[vk::binding(9, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> sun_visibility;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr_image;          // only with kClearInShader: marks clear bodies, see clear.slang
// What smooth mirrors show, see LightSignals in realtime_paths.h.
[[vk::binding(15, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_place;
[[vk::binding(16, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_normals;
[[vk::binding(17, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_color;
[[vk::binding(18, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_direct;
[[vk::binding(19, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_came;      // only with kMirrorsMove
[[vk::binding(23, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> pane_image;       // only with kPanesInShader: LightSignals::pane
// Shadows of moving things, apart from all other light; only with kMovingShadows.
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> lost_light;
[[vk::binding(25, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> shadow_way;
[[vk::binding(27, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> whole_light;
[[vk::binding(26, 1)]] Texture2D<float4> moved_image;        // a: 1 = the surface belongs to something that can move
[[vk::binding(28, 1)]] ConstantBuffer<PaneSheets> sheets;           // likewise: PaneSheets in base/panes.h

static const uint MAX_REALTIME_BOUNCES = 16;     // kMaxRealtimeBounces in realtime_paths.h
static const int LATE_ROULETTE = 4;            // paths may be ended by chance from this surface on: only long ones, for tests
static const uint MOST_MORE_FOR_METAL = 8;      // kMaxMoreForMetal in realtime_paths.h
static const float MOSTLY_METAL = 0.5;
static const float LONGER_LIFE = 2;             // how many times as likely as its share of light a path lives on
static const float SKY_DISTANCE = 60000;        // kSkyDistance in realtime_paths.h

// path_features.slang. Fixed when the pipeline is created; only a test on the CPU asks at run time.
[[vk::constant_id(0)]] const uint pipeline_features = 0;

bool has(Frame f, uint feature)
{
    __target_switch
    {
    case cpp: return (uint(f->paths.limits.y) & feature) != 0;
    default: return (pipeline_features & feature) != 0;
    }
}

bool panes_count(Frame f) { return has(f, kPanesInShader) && f->paths.options.z != kLaterForget; }

// The share of light that panes on its way let through, if nothing else is there.
// Rays do not see them. from_sky: PanesPassed::tints counts.
float3 through_panes(Frame f, float3 origin, float3 ray, float end, bool from_sky)
{
    if (!panes_count(f)) return 1;
    const PanesPassed panes = panes_passed(f->paths.scene, sheets, origin, ray, end, f->paths.options.z);
    if (f->paths.options.z == kPanesBlock && panes.clear < 1) return 0;
    return from_sky ? panes.tints : panes.tints * panes.clear;
}

// The share that gets here from `end` times the ray: all or nothing, but for panes.
// blocked_at: where, as in ray_blocked_checked.
float3 reaching(Frame f, float3 origin, float3 ray, float end, inout uint gave_up, out float blocked_at)
{
    bool too_many;
    const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, ray, 0, end, too_many, blocked_at);
    gave_up += too_many ? 1 : 0;
    return blocked ? float3(0) : through_panes(f, origin, ray, end, false);
}
float3 reaching(Frame f, float3 origin, float3 ray, float end, inout uint gave_up)
{
    float blocked_at;
    return reaching(f, origin, ray, end, gave_up, blocked_at);
}

// A leaf that a path has reached is one of its two sides from here on, by chance. Returns what the light then counts for.
float one_side(Frame f, inout PathSurface p, inout float3 v, inout Random random)
{
    if (!has(f, kLeavesInShader)) {
        if (!has(f, kBareInShader)) p.surface.finish = kSkin;       // the compiler sees that, and leaves out what asks for it
        return 1;
    }
    const Leaf leaf = leaf_or_wrong(p.leaf, p.surface, f->paths.options.z);
    if (!(leaf.share > 0)) return 1;
    leaf_side(p.surface, p.geometric_normal, v, leaf, random_next(random) < 0.5);
    return 2;
}

// book-begin: light-rays
// What a surface gets from the sun, the sky and a lamp that was chosen, each if
// nothing is in the way. Finding that out costs a ray each, and rays are most
// of the time a frame takes. With `one`, the three share a ray: one of them is
// kept, as likely as the light it promises, and stands for all. Promises are
// added up to divide by the chance, so the mean stays the same whatever they
// are worth; the better they are, the less noise.
static const uint kNoLamp = 0xffffffff, kTheSky = 0xfffffffe;
struct Lights {
    bool one;
    float3 diffuse, specular;   // light that has arrived; a later surface puts all of it into `diffuse`
    float promised, kept;       // brightness of all together, and of the one that is kept
    float3 ray;                 // the kept one: nothing may be between 0 and `end` times this
    float end;
    uint lamp;                  // the instance it leads to, kNoLamp for the sun, or kTheSky
    float3 kept_diffuse, kept_specular;
    bool apart;                             // what is stopped by something that travels is not simply gone, but lost:
    float3 lost_diffuse, lost_specular;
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
// that travels, and nothing else, it is lost. Not if that is the lamp itself, of
// which only the near side is seen: without it there would be no light either.
void arrive(Frame f, inout Lights l, float3 origin, float3 ray, float end, uint lamp, float3 diffuse, float3 specular, inout uint gave_up)
{
    // A loop, because a second copy of the ray's code would cost time in every
    // pixel, also where no second ray is needed.
    uint things = kSolidThings;
    bool lost = false;
    Hit mover;
    for (uint rays = 0; rays < (l.apart ? 2 : 1); ++rays) {
        bool too_many;
        float unused;
        Hit blocker;
        const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, ray, 0, end, too_many, unused, blocker, things);
        gave_up += too_many ? 1 : 0;
        if (!blocked) break;
        // The ray has stopped at whatever it found first.
        if (!l.apart || lost || !blocker.found || blocker.instance < f->ways.first_traveller) return;
        if (blocker.instance == lamp && f->paths.options.z != kLampInItsOwnLight) return;
        lost = true;
        mover = blocker;
        things = kStayingThings;
    }
    // Panes take the same share of the light, whether somebody stands in it or not.
    const float3 arrives = through_panes(f, origin, ray, end, lamp == kTheSky);
    if (lost) {
        l.lost_diffuse += diffuse * arrives;
        l.lost_specular += specular * arrives;
        l.lost_ray = ray;
        l.lost_end = end;
        l.blocker = mover;
    } else {
        l.diffuse += diffuse * arrives;
        l.specular += specular * arrives;
    }
}
// book-end: arrives

void promise(Frame f, inout Lights l, float3 origin, float3 ray, float end, float3 diffuse, float3 specular, inout Random random,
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
void settle(Frame f, inout Lights l, float3 origin, inout uint gave_up)
{
    if (!l.one || !(l.promised > 0)) return;
    const float share = f->paths.options.z == kKeptAlone ? 1 : l.promised / l.kept;
    arrive(f, l, origin, l.ray, l.end, l.lamp, l.kept_diffuse * share, l.kept_specular * share, gave_up);
}

// The sun and, if wanted, the sky at a surface that a path has reached.
// Without that ray the path finds the sky by itself, when it leaves in the
// direction of a gap.
void light_at(Frame f, PathSurface p, float3 v, float3 origin, inout Lights lights, inout Random random, inout uint gave_up)
{
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(random_next(random), random_next(random)));
    const float height = dot(p.surface.n, to_sun);
    if (sun_shines(f->paths.shade, f->paths.sun_light.rgb) && height > 0 && dot(p.geometric_normal, to_sun) > 0) {
        promise(f, lights, origin, to_sun, 1e9, brdf(p.surface, v, to_sun) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, p.position) * height, 0, random, gave_up);
    }
    if (f->options.z > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, brdf_pdf(p.surface, v, e.direction));
            promise(f, lights, origin, e.direction, 1e9, brdf(p.surface, v, e.direction) * e.light * (f->paths.sun_light.w * cosine * weight / e.pdf), 0, random,
                    gave_up, kTheSky);
        }
    }
}
// book-end: light-rays

// book-begin: lamps
// The list of lamps as the visible surface uses it, or as later ones do, which
// look at fewer candidates.
LightListRef lamps_for(Frame f, bool visible)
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
// only_one: among `lamps` there is one candidate, and the compiler knows it.
ChosenLight lamp_from(Frame f, LightListRef lamps, PathSurface p, float3 v, float3 origin, bool scattered, bool only_one, inout Random random)
{
    const uint mistake = f->paths.options.z;
    if (scattered) p.surface.roughness = 1;     // a lamp that is mirrored should not be preferred
    ChosenLight chosen;
    if (only_one) chosen = one_light(lamps, f->paths.scene, p, v, origin, mistake, random);
    else chosen = choose_light(lamps, f->paths.scene, p, v, origin, mistake, random);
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
void add_lamp(Frame f, Surface s, float3 position, float3 geometric_normal, float3 v, float3 origin, bool scattered,
              inout Lights lights, inout Random random, inout uint gave_up)
{
    if (!has(f, kLampsInShader) || f->paths.lights.candidates == 0) return;
    const LightListRef lamps = lamps_for(f, true);
    float counts;
    if (!asks_for_lamp(lamps, origin, f->paths.options.z, random, counts)) return;
    const PathSurface here = {s, position, geometric_normal, float3(0)};
    ChosenLight lamp = lamp_from(f, lamps, here, v, origin, scattered, false, random);
    if (!any(lamp.light > 0)) return;
    lamp.light *= counts;
    promise(f, lights, origin, lamp.ray, 1, (brdf_diffuse(s, v, lamp.direction) + brdf_multiple(s, v, lamp.direction)) * lamp.light,
            brdf_specular(s, v, lamp.direction) * lamp.light, random, gave_up, lamp.instance);
}
// book-end: lamps

// One of the lamps that travel and vanish, for a surface that a path has reached, or that a mirror shows. through: what else takes light away on its way.
void add_free_lamp(Frame f, Surface s, float3 geometric_normal, float3 v, float3 origin, inout Lights lights, inout Random random, inout uint gave_up)
{
    const FreeLampsRef lamps = f->paths.lights.free;
    const FreeOne one = free_one(lamps, s.n, geometric_normal, origin, f->paths.options.z, random);
    const float2 u = float2(random_next(random), random_next(random));
    if (one.lamp == NO_FREE_LAMP) return;
    promise(f, lights, origin, ray_to_ball(lamps.lamps[one.lamp], origin, u), 1, of_one_lamp(one, s, v, f->paths.options.z), 0, random, gave_up);
}

// book-begin: arriving
// The light that arrives at the visible surface from `direction`, along one
// random path. `found`: the probability with which the direction was chosen.
// distance: to the first thing met, SKY_DISTANCE if there is none, 0 if that
// is not known. behind: surfaces the path has touched already. from_metal: the last of them is metal.
float3 arriving_light(Frame f, float3 origin, float3 direction, float found, int behind, bool from_metal, inout Random random,
                      out float distance_to_hit, inout uint gave_up)
{
    const int bounces = clamp(f->paths.options.x, 1, MAX_REALTIME_BOUNCES);
    const SceneRef scene = f->paths.scene;
    const float sky_strength = f->paths.sun_light.w;
    float3 light = 0, through = 1;
    distance_to_hit = 0;
    Cone cone = {0, cone_from(found)};
    bool sky_ray_too = f->options.y > 0;    // from the surface the path leaves, a ray was sent to the sky as well
    LightListRef lamps = lamps_for(f, true);        // that surface has chosen among these

    // book-begin: metal
    // i surfaces lie behind it, the visible one included. Metal mirrors nearly all light, so from
    // metal to metal it goes back and forth many times, and such paths may touch more surfaces than others.
    // They begin to count lower: a limit of its own each path would have to remember
    // at every ray. Whether they are such is known at the first thing they meet.
    const int more = from_metal ? int(min(f->paths.options.w, MOST_MORE_FOR_METAL)) : 0;
    for (int i = behind - more; i <= bounces; ++i) {
    // book-end: metal
        bool too_many;
        const Hit hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many);
        gave_up += too_many ? 1 : 0;
        // Panes were not in its way. Now that its end is known, they are looked for.
        float lamp_through = 1;             // light of a lamp is no light from everywhere
        if (panes_count(f)) {
            const PanesPassed panes = panes_passed(f->paths.scene, sheets, origin, direction, hit.found ? hit.t : 1e9, f->paths.options.z);
            lamp_through = panes.clear;
            through *= panes.tints;
        }
        if (!hit.found && !too_many) {
            if (distance_to_hit == 0) distance_to_hit = SKY_DISTANCE;       // the first thing met is none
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
            p = surface_in_cone(scene, hit, origin, direction, has(f, kTextureCones), cone, has(f, kWetInShader) ? kWetOnAverage : kDry);
        }
        if (has(f, kAgedInShader)) aged_on_average(p.surface, f->paths.age, hit.instance, p.wet.porosity);
        if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, false);
        if (distance_to_hit == 0) {     // the first
            distance_to_hit = min(distance(p.position, origin), SKY_DISTANCE);
            // The way there leads through air. Only this one does so far enough to be seen: it may be that of a mirror, and end at a hill.
            if (f->paths.air.lost.w > 0 && f->paths.options.z != kNoAirInMirrors) {
                light += through * air_adds(f->paths.air, direction, distance_to_hit, f->paths.to_sun.xyz, f->paths.options.z);
                through *= air_leaves(f->paths.air, distance_to_hit);
            }
            if (p.surface.metallic <= MOSTLY_METAL) i = max(i, behind);     // never back, so that the loop ends whatever a distance is
        }
        if (has(f, kLampsInShader) || has(f, kFreeInShader)) p.emission *= lamp_weight(lamps, hit, p, origin, found, has(f, kFreeInShader), f->paths.options.z);
        light += through * p.emission * lamp_through;
        if (i == bounces) break;    // beyond the last surface only the sky counts, and what glows
        float3 v = -direction;
        through *= one_side(f, p, v, random);
        origin = p.position + p.geometric_normal * leaving_offset(p.position, origin);
        lamps = lamps_for(f, false);
        Lights lights = no_light_yet(has(f, kOneLaterRay));
        light_at(f, p, v, origin, lights, random, gave_up);
        float counts;
        if (has(f, kLampsInShader) && lamps.candidates > 0 && asks_for_lamp(lamps, origin, f->paths.options.z, random, counts)) {
            ChosenLight lamp = lamp_from(f, lamps, p, v, origin, false, has(f, kOneLamp), random);
            lamp.light *= counts;
            if (any(lamp.light > 0)) promise(f, lights, origin, lamp.ray, 1, brdf(p.surface, v, lamp.direction) * lamp.light, 0, random, gave_up, lamp.instance);
        }
        if (has(f, kFreeInShader)) add_free_lamp(f, p.surface, p.geometric_normal, v, origin, lights, random, gave_up);
        // book-begin: way-on-first
        // The way on is drawn before the ray to the lights is sent. That takes the
        // whole surface, and nobody needs the surface afterwards: so it need not
        // be remembered while the ray is under way.
        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        const BrdfSample b = brdf_sample(p.surface, v, u);
        const bool ends = !(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0;
        settle(f, lights, origin, gave_up);
        light += through * lights.diffuse;
        if (ends) break;
        // book-end: way-on-first
        sky_ray_too = f->options.z > 0;
        through *= b.weight;
        found = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);
        // book-begin: longer-life
        // Chance ends paths that carry little light, and those that live on
        // carry theirs as well. With a chance equal to its share of light a
        // path is worth 1 or nothing, which swims behind a filter. Twice the
        // share takes most of that back and keeps half of the saved rays.
        if (has(f, kEarlyRoulette) || i + 1 >= LATE_ROULETTE) {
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
float2 shadow_came(Frame f, GSurface g, float3 origin, Lights l)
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
float3 usable(Frame f, float3 light)
{
    if (!broken(light)) return min(light, 65000);
    add_to(&f->paths.counters->dropped, 1);
    return 0;
}

// Light brighter than the limit is dimmed to it, if there is a limit.
float3 limited(Frame f, float3 light)
{
    const float most = f->paths.limits.x, brightest = max(light.x, max(light.y, light.z));
    return most > 0 && brightest > most ? light * (most / brightest) : light;
}

bool shows_clear(Frame f, uint2 pixel) { return has(f, kClearInShader) && read_mark(hdr_image[pixel].a).kind == kClearBody; }
bool behind_pane(Frame f, uint2 pixel) { return has(f, kPanesInShader) && pane_image[pixel].a > 0; }

// book-begin: signals
// book-begin: two-shaders
// By day two shaders go over the picture. The one of always chooses lamps on purpose and pays for it with all that it has to remember. The other finds lamps by
// chance: as right on average, and quicker. It takes what lies under the open sky, where no lamp is anything beside daylight.
bool others_business(Frame f, float3 position)
{
    if (f->show.z == 0) return false;
    const bool open = mostly_open(f->paths.rain, position);
    return open == has(f, kLampsInShader) || (open && f->paths.options.z == kNobodysPixel);
}
// book-end: two-shaders

void trace_pixel(uint3 id)
{
    Frame f = whole_frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;

    GSurface g = load_surface(pixel, f->paths.view);
    if (shows_clear(f, pixel)) {
        sun_visibility[pixel] = 0;
        if (has(f, kMovingShadows)) lost_light[pixel] = whole_light[pixel] = shadow_way[pixel] = 0;
        return;
    }
    if (!g.exists) {
        diffuse_light[pixel] = 0;
        specular_light[pixel] = 0;
        sun_visibility[pixel] = 0;
        if (has(f, kMovingShadows)) lost_light[pixel] = whole_light[pixel] = shadow_way[pixel] = 0;
        return;
    }
    if (others_business(f, g.position)) return;
    const uint frame = f->paths.options.z == kFrozenNoise ? 0 : f->options.x;
    Random random = random_start(pixel, frame + f->paths.options.y * 0x9E3779B9u);
    float u[7];
    for (uint i = 0; i < 7; ++i) u[i] = random_next(random);
    const float3 eye = normalize(f->paths.view.camera.xyz - g.position);
    const float offset = leaving_offset(g.position, f->paths.view.camera.xyz);
    uint gave_up = 0;
    Leaf leaf = { 0, float3(1) };
    if (has(f, kLeavesInShader)) leaf = leaf_at(hdr_image[pixel].a, f->paths.scene.materials, g.surface, f->paths.options.z);
    if (has(f, kBareInShader)) g.surface.finish = finish_at(hdr_image[pixel].a, f->paths.options.z);

    // The sun: only whether it is seen. Its light needs no random numbers
    // and is added where the picture is put together.
    float3 to_sun = f->paths.to_sun.xyz;
    if (f->paths.to_sun.w > 0) to_sun = towards_sun(to_sun, f->paths.to_sun.w, float2(u[0], u[1]));
    float sun = 0;
    // On which side of a leaf it stands does not matter to the ray, only where that begins.
    const float sun_side = leaf.share > 0 && f->paths.options.z != kLeafSunBefore && dot(g.geometric_normal, to_sun) < 0 ? -1 : 1;
    const float lifted = lifted_for_sun(g, read_mark(hdr_image[pixel].a), to_sun, f->paths.options.z);       // never a leaf
    if (sun_shines(f->paths.shade, f->paths.sun_light.rgb) && (sun_side * dot(g.geometric_normal, to_sun) > 0 || lifted > 0)) {
        const float3 origin = g.position + g.geometric_normal * (sun_side * offset + lifted);
        float blocked_at;
        if (has(f, kPanesInShader)) {
            // There is one number per pixel for how much, and the filter smooths
            // that. The colour of a tinted pane stands where no pane is seen.
            const float3 arrives = reaching(f, origin, to_sun, 1e9, gave_up, blocked_at);
            const float bright = dot(arrives, float3(0.2126, 0.7152, 0.0722));
            sun = bright > 0 ? bright : -blocked_at;
            if (any(abs(arrives - bright) > 0.002 * bright) && !behind_pane(f, pixel)) pane_image[pixel] = float4(arrives / bright, 0);
        } else {
            bool too_many;
            const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, to_sun, 0, 1e9, too_many, blocked_at);
            gave_up += too_many ? 1 : 0;
            sun = blocked ? -blocked_at : 1;
        }
    }
    sun_visibility[pixel] = sun;

    // Everything else. A direction chosen for one part of the material tells
    // something about the other part too, so each path counts for both.
    float3 v = eye;
    const bool behind = leaf.share > 0 && random_next(random) < 0.5;       // which side of a leaf it is about
    const float counts = leaf.share > 0 ? 2 : 1;
    if (leaf.share > 0) leaf_side(g.surface, g.geometric_normal, v, leaf, behind);
    const float3 origin = g.position + g.geometric_normal * offset;
    Surface s = g.surface;
    float3 diffuse = 0, specular = 0;
    float distance_to_hit = 0;
    // What a smooth mirror shows is the business of cs_mirrors; here is left what
    // it scatters.
    const bool behind_glass = behind_pane(f, pixel);
    const bool mirror = f->paths.limits.w > 0 && is_mirror(s) && !behind_glass;
    const BrdfSample b = mirror ? scattered_sample(s, v, float2(u[2], u[3])) : brdf_sample(s, v, float3(u[2], u[3], u[4]));
    if (b.pdf > 0 && dot(g.geometric_normal, b.direction) > 0) {
        // book-begin: read-again
        // A path is long, and what has to be remembered meanwhile costs time at every ray.
        // So what the surface will make of the light is worked out before,
        diffuse = brdf_diffuse(s, v, b.direction) + brdf_multiple(s, v, b.direction);
        specular = brdf_specular(s, v, b.direction);
        const float times = dot(s.n, b.direction) / b.pdf;
        const float3 light = limited(f, arriving_light(f, origin, b.direction, b.pdf, 1, s.metallic > MOSTLY_METAL, random, distance_to_hit, gave_up)) * times;
        diffuse *= light;
        specular *= light;
    }
    // and for the lamps the surface is read once more. That is cheaper than to keep it.
    g = load_surface(pixel, f->paths.view);
    if (has(f, kLeavesInShader)) leaf = leaf_at(hdr_image[pixel].a, f->paths.scene.materials, g.surface, f->paths.options.z);
    if (has(f, kBareInShader)) g.surface.finish = finish_at(hdr_image[pixel].a, f->paths.options.z);
    const MaterialShares shares = material_shares(g.surface, eye);         // of the leaf as a whole
    v = eye;
    if (leaf.share > 0) leaf_side(g.surface, g.geometric_normal, v, leaf, behind);
    s = g.surface;
    // book-end: read-again
    Lights lights = no_light_yet(has(f, kOneVisibleRay));
    // The shadows on something that moves come along with it, and stay as they are.
    lights.apart = has(f, kMovingShadows) && moved_image.Load(int3(int2(pixel), 0)).a == 0;
    if (f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(u[5], u[6]));
        const float cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(g.geometric_normal, e.direction) > 0) {
            const float weight = f->paths.options.z == kSkyTwice ? 1 : mis_weight(e.pdf, mirror ? scattered_pdf(s, e.direction) : brdf_pdf(s, v, e.direction));
            const float3 light = e.light * (f->paths.sun_light.w * cosine * weight / e.pdf);
            promise(f, lights, origin, e.direction, 1e9, (brdf_diffuse(s, v, e.direction) + brdf_multiple(s, v, e.direction)) * light,
                    brdf_specular(s, v, e.direction) * light, random, gave_up, kTheSky);
        }
    }
    add_lamp(f, s, g.position, g.geometric_normal, v, origin, mirror, lights, random, gave_up);
    settle(f, lights, origin, gave_up);
    diffuse += lights.diffuse;
    specular += lights.specular;
    diffuse *= counts;
    specular *= counts;
    if (has(f, kMovingShadows)) {
        // The filters get the light as if nothing moved, and moving_shadows.slang the difference.
        const bool shows_others = is_mirror(s) && !behind_glass;        // a mirror, and what it shows is somebody else's light
        const float3 lost_diffuse = counts * lights.lost_diffuse, lost_specular = shows_others ? float3(0) : counts * lights.lost_specular;
        diffuse += lost_diffuse;
        specular += lost_specular;
        const bool seen = any(lights.lost_diffuse + lights.lost_specular > 0);
        // Both parts count as much as they do in the picture, but the pattern of the material does not.
        const float3 bright = float3(0.2126, 0.7152, 0.0722);
        const float of_diffuse = dot(shares.diffuse, bright), of_specular = shows_others ? 0 : dot(shares.specular, bright);
        const float both = of_diffuse + of_specular;
        const float3 count_diffuse = of_diffuse / (both * shares.diffuse), count_specular = of_specular / (both * shares.specular);
        lost_light[pixel] = float4(usable(f, lost_diffuse * count_diffuse + lost_specular * count_specular), 0);
        whole_light[pixel] = float4(usable(f, diffuse * count_diffuse + specular * count_specular), 0);
        shadow_way[pixel] = seen ? float4(shadow_came(f, g, origin, lights), length(lights.lost_ray) * lights.blocker.t, 0) : float4(0);
    }
    if (behind_glass) {
        // The other image shows what the pane mirrors. So this one takes both.
        diffuse_light[pixel] = float4(usable(f, (diffuse + specular) / (shares.diffuse + shares.specular)), distance_to_hit);
        if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
        return;
    }
    diffuse_light[pixel] = float4(usable(f, diffuse / shares.diffuse), distance_to_hit);
    if (!mirror) {
        const bool mirrored = u[4] < specular_share(s, dot(s.n, v));    // as brdf_sample decided
        specular_light[pixel] = float4(usable(f, specular / shares.specular), mirrored ? distance_to_hit : 0);
    }
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_paths(uint3 id : SV_DispatchThreadID) { trace_pixel(id); }
// For kSmallGroups, see pathfast.slang.
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_paths_small(uint3 id : SV_DispatchThreadID) { trace_pixel(id); }
// book-end: signals

// book-begin: mirrors
// Looking through a mirror. Water shows a picture as sharp as the world, so
// its noise cannot be blurred away on the water: that would blur the picture.
// Instead, one ray in the exact mirror direction finds the surface that is
// seen there, and from then on that one is treated like a surface seen
// directly: its colour, its glow and the sun on it are exact, and only the
// rest of its light is left to a random path and to the filter, which is told
// where that surface lies (denoise.slang).
struct Mirror {
    float3 origin, direction;   // of the ray it sends on
    Cone cone;                  // of a pixel, where it meets the mirror
    float further;              // how likely light is followed that has bounced more than once; it counts for more then. 1: always
    float distance;             // what specular_light holds in alpha, see LightSignals; 0: how far away the thing in the mirror is
    float3 glint;               // what else is seen in it: the sun itself
    bool before_sky;            // and nothing behind it, so that no filter looks after the pixel
};

float3 returned(Surface s, float3 v)
{
    const MaterialShares shares = material_shares(s, v);
    return shares.diffuse + shares.specular;
}

// Writes what is seen in the mirror as LightSignals wants it. Each number as soon
// as it is known, so that nobody has to carry it along the path that follows.
void show_in_mirror(Frame f, uint2 pixel, Mirror mirror, inout Random random, inout uint gave_up)
{
    const SceneRef scene = f->paths.scene;
    const float3 origin = mirror.origin, direction = mirror.direction;
    bool too_many;
    const Hit hit = trace_closest_checked(scene_world, scene, origin, direction, 0, 1e9, too_many);
    gave_up += too_many ? 1 : 0;
    // Panes on the way take their share.
    float3 tints = 1;
    if (panes_count(f)) tints = panes_passed(scene, sheets, origin, direction, hit.found ? hit.t : 1e9, f->paths.options.z).tints;
    if (!hit.found) {
        float3 sky = 0;
        if (!too_many && f->paths.sun_light.w > 0) sky = environment_light(f->paths.environment, direction) * f->paths.sun_light.w;
        mirror_place[pixel] = float4(direction * SKY_DISTANCE, SKY_DISTANCE);
        mirror_normals[pixel] = mirror_color[pixel] = 0;
        mirror_direct[pixel] = float4(usable(f, sky * tints + mirror.glint), 0);
        specular_light[pixel] = float4(0, 0, 0, mirror.distance != 0 ? mirror.distance : SKY_DISTANCE);
        return;
    }

    PathSurface p;
    if (has(f, kCompactHits)) {
        p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones),
                            has(f, kMovingHits), has(f, kDeformingHits), mirror.cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
    } else {
        p = surface_in_cone(scene, hit, origin, direction, has(f, kTextureCones), mirror.cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
    }
    if (has(f, kAgedInShader)) age_on(p, f->paths.age, hit.instance, direction);
    if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, true);
    float3 back = -direction;
    const float away = distance(p.position, origin);
    mirror_place[pixel] = float4(p.position - f->paths.view.camera.xyz, away);
    mirror_normals[pixel] = float4(oct_encode(p.surface.n), oct_encode(p.geometric_normal));
    const float3 whole = returned(p.surface, back);
    mirror_color[pixel] = float4(whole, 0);
    const float counts = one_side(f, p, back, random);
    // Only where there is something. Nobody asks elsewhere, and most pixels are no mirrors.
    if (has(f, kMirrorsMove)) mirror_came[pixel] = float4(way_of(hit, scene, f->ways), 0);
    const float3 leaving = p.position + p.geometric_normal * leaving_offset(p.position, origin);

    // The sun's centre, so that its edge is not another source of noise.
    const float3 to_sun = f->paths.to_sun.xyz;
    const float height = dot(p.surface.n, to_sun);
    float3 direct = p.emission;
    const bool lit = f->paths.options.x > 1;    // else this surface is one too many
    if (lit && sun_shines(f->paths.shade, f->paths.sun_light.rgb) && height > 0) {
        const float lifted = lifted_for_sun(scene, p, to_sun, origin, f->paths.options.z);
        const float3 arrives = lifted > 0 || dot(p.geometric_normal, to_sun) > 0 ? reaching(f, leaving + p.geometric_normal * lifted, to_sun, 1e9, gave_up) : float3(0);
        if (any(arrives > 0)) direct += brdf(p.surface, back, to_sun) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, p.position) * height * arrives * counts;
    }
    // There is air on the way from the mirror to that surface as well, and hills in it are as pale as beside it.
    const bool airy = f->paths.air.lost.w > 0 && f->paths.options.z != kNoAirInMirrors;
    if (airy) direct = behind_air(f->paths.air, direct, direction, away, to_sun, f->paths.options.z);
    direct = direct * tints + mirror.glint;
    if (!mirror.before_sky) mirror_direct[pixel] = float4(usable(f, direct), 0);

    // What falls on that surface and comes back, noisy.
    float3 light = 0;
    const float3 u = float3(random_next(random), random_next(random), random_next(random));
    const BrdfSample b = brdf_sample(p.surface, back, u);
    if (lit && b.pdf > 0 && dot(p.geometric_normal, b.direction) > 0 && (mirror.further >= 1 || random_next(random) < mirror.further)) {
        float unused;
        light = b.weight * limited(f, arriving_light(f, leaving, b.direction, b.pdf, 2, p.surface.metallic > MOSTLY_METAL, random, unused, gave_up));
        if (mirror.further < 1) light /= mirror.further;
    }
    Lights lights = no_light_yet(has(f, kOneVisibleRay));
    if (lit && f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            promise(f, lights, leaving, e.direction, 1e9, brdf(p.surface, back, e.direction) * e.light *
                    (f->paths.sun_light.w * cosine * mis_weight(e.pdf, brdf_pdf(p.surface, back, e.direction)) / e.pdf), 0, random, gave_up, kTheSky);
        }
    }
    if (lit) add_lamp(f, p.surface, p.position, p.geometric_normal, back, leaving, false, lights, random, gave_up);
    if (lit && has(f, kFreeInShader)) add_free_lamp(f, p.surface, p.geometric_normal, back, leaving, lights, random, gave_up);
    const float3 color = has(f, kLeavesInShader) ? whole : returned(p.surface, back);
    settle(f, lights, leaving, gave_up);
    light = (light + (lights.diffuse + lights.specular)) * tints * counts;
    if (airy) light *= air_leaves(f->paths.air, away);
    if (mirror.before_sky) {
        mirror_direct[pixel] = float4(usable(f, direct + light), 0);
        light = 0;
    }
    specular_light[pixel] = float4(usable(f, light / max(color, 1e-3)), mirror.distance != 0 ? mirror.distance : away);
}

Random mirror_random(Frame f, uint2 pixel)
{
    const uint frame = f->paths.options.z == kFrozenNoise ? 0 : f->options.x;
    return random_start(pixel, (frame + f->paths.options.y * 0x9E3779B9u) ^ 0x5bd1e995u);
}

// As fine as the pixel is where it meets the mirror.
Cone mirror_cone(Frame f, float way, float roughness)
{
    const float pixel_angle = 2 * length(f->paths.view.down.xyz) / f->paths.view.size.y;
    return {pixel_angle * way, pixel_angle + roughness * roughness};
}

void trace_mirror(uint3 id)
{
    Frame f = whole_frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;

    if (behind_pane(f, pixel) || shows_clear(f, pixel)) return;      // the business of cs_panes, and of cs_clear
    const GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists || f->paths.limits.w == 0 || !is_mirror(g.surface)) {
        mirror_place[pixel] = 0;
        return;
    }
    if (others_business(f, g.position)) return;
    const float3 eye = f->paths.view.camera.xyz;
    const float3 v = normalize(eye - g.position);
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, eye);
    Random random = mirror_random(f, pixel);
    uint gave_up = 0;
    const Mirror mirror = {origin, mirror_direction(v, g.surface.n, g.geometric_normal), mirror_cone(f, distance(g.position, eye), g.surface.roughness), 1, 0,
                           float3(0), false};
    show_in_mirror(f, pixel, mirror, random, gave_up);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_mirrors(uint3 id : SV_DispatchThreadID) { trace_mirror(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_mirrors_small(uint3 id : SV_DispatchThreadID) { trace_mirror(id); }
// book-end: mirrors

// book-begin: panes
// Thin glass is not in the G-buffer, which shows what is behind it. Here a ray
// from the eye that sees nothing but panes looks for them in front of that. The
// nearest is a mirror like any other, and as its picture is handed over in the
// same way, the filter follows it by the distance of what is seen in it. The
// others only take their share of the light behind them. Both shaders run only
// where the boxes around panes are on the screen.
bool in_area(uint3 id, out uint2 pixel)
{
    pixel = id.xy + uint2(band.first_column, band.first_row);
    return all(pixel < whole_frame->paths.view.size.xy) && id.x < band.column_count && id.y < band.row_count;
}
PanesSeen seen_by_eye(Frame f, uint2 pixel, float3 ahead, GSurface g, inout uint gave_up)
{
    const ViewRays view = f->paths.view;
    const float behind = g.exists ? dot(g.position - view.camera.xyz, view.ahead.xyz) * 0.9999 : 1e9;
    return panes_between(scene_world, f->paths.scene, view.camera.xyz, ahead, view.camera.w, behind, f->paths.options.z, gave_up);
}

// First only where they are and what they let through. cs_paths and cs_mirrors
// have to wait for that, since they leave the mirror of these pixels alone. While
// they wait the GPU has nothing else to do, so this must be over soon.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_find_panes(uint3 id : SV_DispatchThreadID)
{
    Frame f = whole_frame;
    uint2 pixel;
    if (!in_area(id, pixel)) return;
    uint gave_up = 0;
    const PanesSeen seen = seen_by_eye(f, pixel, view_ray(pixel, f->paths.view), load_surface(pixel, f->paths.view), gave_up);
    if (seen.nearest.found) {
        const float left = f->paths.options.z == kPassesAll ? 1 : 1 - seen.mirrors;
        pane_image[pixel] = float4(seen.tints * left, max(seen.mirrors, 1e-4));
        if (shows_clear(f, pixel)) hdr_image[pixel] = float4(float3(0), write_mark(kClearBody, read_mark(hdr_image[pixel].a).material, 0, true));
    }
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

// Then what they mirror, while cs_paths is at work. That takes several rays one
// after the other, for few pixels. To look for the pane once more is the least of it.
void trace_pane(uint3 id)
{
    Frame f = whole_frame;
    uint2 pixel;
    if (!in_area(id, pixel)) return;

    const ViewRays view = f->paths.view;
    const SceneRef scene = f->paths.scene;
    const GSurface g = load_surface(pixel, view);
    const float3 eye = view.camera.xyz, ahead = view_ray(pixel, view);         // 1 long along the viewing direction
    uint gave_up = 0;
    const PanesSeen seen = seen_by_eye(f, pixel, ahead, g, gave_up);
    if (seen.nearest.found) {
        const float3 ray = normalize(ahead);
        const PathSurface p = surface_at(scene, seen.nearest, ray);
        const float3 v = -ray;
        const float3 origin = p.position + p.geometric_normal * leaving_offset(p.position, eye);
        const float way = distance(p.position, eye);
        // The sun itself, as bright as other smooth things show it.
        const Surface white = {float3(1), 1, p.surface.roughness, p.surface.n};
        const float3 to_sun = f->paths.to_sun.xyz;
        const float height = dot(p.surface.n, to_sun);
        float3 glint = 0;
        if (sun_shines(f->paths.shade, f->paths.sun_light.rgb) && height > 0 && dot(p.geometric_normal, to_sun) > 0) {
            glint = brdf(white, v, to_sun) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, p.position) * height;
            if (any(glint > 1e-3)) glint *= reaching(f, origin, to_sun, 1e9, gave_up);
            else glint = 0;
        }
        Random random = mirror_random(f, pixel);
        // Light that bounced on its way into the mirror is weak, and the mirror
        // shows a tenth of it. It is asked for as rarely as it matters.
        const Mirror mirror = {origin, mirror_direction(v, p.surface.n, p.geometric_normal), mirror_cone(f, way, 0), saturate(2 * seen.mirrors), -way,
                               glint, !g.exists};
        show_in_mirror(f, pixel, mirror, random, gave_up);
    }
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_panes(uint3 id : SV_DispatchThreadID) { trace_pane(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_panes_small(uint3 id : SV_DispatchThreadID) { trace_pane(id); }
// book-end: panes
