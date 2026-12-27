// Choosing a point on something that glows, for a surface that wants to know
// how much light comes from there. base/light_list.h makes the list and checks
// it. Tracing the ray to the point is up to the caller; for the path tracers
// see lamp_light in pathtrace.slang.
module lights;

import free_lamps;
import path_surface;
import pbr;
import random;
import raytrace;
import scene_data;
import sun_ray;         // leaving_offset

// Must match base/light_list.h.
public struct LightTriangle {
    public float3 corner;
    public float density;       // chance of being chosen, per square metre
    public float3 edge1;
    public uint instance;
    public float3 edge2;
    public uint triangle;
    public float3 light;        // what it sends out, averaged over it
    public uint flags;
};
public struct LightSlot {
    public float own;
    public uint other;
};
public struct LightGroup {
    public uint first, count;
};
public struct RegionSlot {
    public float own;
    public uint other;
    public float factor;        // of the group with this number, see region_factor
};
public struct LightRegions {
    public float4 corner;       // of the first region; w: regions per metre
    public uint4 size;          // regions along x, y, z; w: groups
    public LightGroup* groups;
    public uint* group_of;      // per lamp
    public LightSlot* members;  // per group a table over its lamps
    public RegionSlot* slots;   // per region a table over the groups
    public float* arrives;      // per region, how much light comes from all lamps, about
    public uint2 unused;
};
public struct LightListRef {
    public LightTriangle* lights;
    public LightSlot* table;
    public uint* first;         // per instance: its first triangle in `lights`
    public uint count;
    public uint candidates;     // 0: nobody chooses, lamps are found by chance
    public LightRegions* regions;   // or null: the same table everywhere
    public uint by_region;          // 1: there are regions (asking the address would take 64-bit integers). 2: so many lamps that the fog asks them, too
    public float noticed;       // light that nobody would miss; 0: ask always
    public FreeLampsRef free;   // lamps that travel, change and vanish (free_lamps.slang); not among those above
};
static const uint kVaries = 1, kOneSided = 2, kLightMirrored = 4, kUnseen = 8;
static const uint kNoLight = 0xffffffff, kLightBodies = 0xffff0000;
static const uint MAX_LIGHT_CANDIDATES = 32;   // kMaxLightCandidates
// Both sides of a surface glow, as a bounce finds it. But the back of a
// material that is not made to be seen from behind is mostly the inside of a
// closed lamp, and hidden. So it is kept more rarely, but it is kept.
static const float BEHIND = 0.05;

// Deliberate mistakes (--set break=N) of this file and of those who use it.
// Wrong arithmetic only, as in pathtrace.slang.
public static const uint kNoLampWeight = 80, kLampAngleIgnored = 81, kLampsAllAlike = 82, kCandidatesNotShared = 83,
                         kRegionUnpaid = 141, kOneUnpaid = 280, kOneNumberLess = 281, kFlameShares = 430, kPlacesUnpaid = 461, kSeldomUnpaid = 851;

// book-begin: solid-angle
// From "per square metre of the lamp" to "per solid angle seen from here", in
// which directions are counted: a square metre far away or seen from the side
// covers fewer directions, so each of them is the likelier.
float per_solid_angle(float density, float3 to_light, float3 light_normal, uint mistake)
{
    const float distance2 = dot(to_light, to_light);
    const float cosine = abs(dot(light_normal, to_light)) / sqrt(distance2);
    if (!(cosine > 1e-6)) return 0;
    return density * distance2 / (mistake == kLampAngleIgnored ? 1 : cosine);
}
// book-end: solid-angle

float claimed_density(LightListRef list, LightTriangle t, uint mistake)
{
    if (mistake != kLampsAllAlike) return t.density;
    return t.density > 0 ? 2 / (float(list.count) * length(cross(t.edge1, t.edge2))) : 0;
}

// book-begin: regions
// Which lamps are worth a look depends on where one stands. So the scene is
// divided into regions, and each has a table in which groups of close lamps
// are likelier (light_regions_build in base/light_list.cpp). The first slot of
// the region around `origin`; outside of all, the closest region counts.
uint region_at(LightRegions* r, float3 origin)
{
    const uint4 size = r->size;
    const uint3 at = uint3(clamp((origin - r->corner.xyz) * r->corner.w, float3(0), float3(size.xyz) - 1));
    const uint3 cell = min(at, size.xyz - 1);
    return (cell.z * size.y + cell.y) * size.x + cell.x;
}
uint region_slots(LightRegions* r, float3 origin) { return region_at(r, origin) * r->size.w; }
// How many times as likely as everywhere a lamp is there. Whoever chooses and
// whoever weighs what a bounce has found must ask for the same origin.
float region_factor(LightListRef list, uint light, float3 origin)
{
    if (list.by_region == 0) return 1;
    return list.regions->slots[region_slots(list.regions, origin) + list.regions->group_of[light]].factor;
}
// A lamp for somebody at `origin`: a group by the region's table, then one of
// the group's lamps by its own. All numbers were checked by the CPU.
uint draw_from_region(LightRegions* r, float3 origin, inout Random random, out float factor)
{
    const uint slots = region_slots(r, origin), groups = r->size.w;
    uint group = min(uint(random_next(random) * float(groups)), groups - 1);
    const RegionSlot slot = r->slots[slots + group];
    factor = slot.factor;
    if (random_next(random) >= slot.own) {
        group = slot.other;
        factor = r->slots[slots + group].factor;
    }
    const LightGroup g = r->groups[group];
    const uint member = g.first + min(uint(random_next(random) * float(g.count)), g.count - 1);
    const LightSlot lamp = r->members[member];
    return random_next(random) >= lamp.own ? lamp.other : member;
}
// book-end: regions

uint tries(LightListRef list) { return min(list.candidates, MAX_LIGHT_CANDIDATES); }

// How well choose_light finds what a ray from `origin` hit at `p`, for
// weighing it against that ray: the chance per solid angle that it looks at
// this point, times the number of points it looks at. 0 if it never does.
// Weights may be any numbers, as long as both sides use the same ones.
// bodies: there may be things that are the body of a free lamp (body_claim). A shader for scenes without such lamps says false, and has less to remember.
public float light_claim(LightListRef list, Hit hit, PathSurface p, float3 origin, bool bodies, uint mistake)
{
    const uint first = list.first[hit.instance];
    if (!bodies && first >= kLightBodies) return 0;
    if (bodies && first >= kLightBodies) {
        if (first == kNoLight || list.free.count == 0 || mistake == kBodyTwice) return 0;
        return body_claim(unpackHalf2x16ToFloat(first & 0xffff).x, origin, p.position, p.geometric_normal);
    }
    const LightTriangle t = list.lights[first + hit.triangle];
    const float density = claimed_density(list, t, mistake) * region_factor(list, first + hit.triangle, origin);
    return tries(list) * per_solid_angle(density, p.position - origin, p.geometric_normal, mistake);
}

public struct ChosenLight {
    public float3 direction;    // of length 1
    public float3 ray;          // from the surface to just before the lamp: nothing may be between 0 and 1 times this
    public float3 light;        // what arrives if nothing is, times the cosine, divided by the chance. Still to be scattered: brdf()
    public float claim;         // light_claim for this point
    public uint instance;       // the lamp
};

// What glows at this point. Holes do not.
float3 light_at(SceneRef scene, LightTriangle t, float2 bary)
{
    if ((t.flags & kVaries) == 0) return t.light;
    const float3 weights = float3(1 - bary.x - bary.y, bary);
    float2 uv = 0;
    for (uint i = 0; i < 3; ++i) uv += weights[i] * load_uv(scene, t.instance, 3 * t.triangle + i);
    const Material m = load_material(scene.materials + material_of(scene.instances[t.instance].material_flags));
    if (m.params.w > 0 && m.base_color.a * sample_finest(m.textures.x, uv).a < m.params.w) return 0;
    return m.emissive_metallic.rgb * sample_finest(m.more.x, uv).rgb;
}

// ---- For those who choose in another way (fog_lamps.slang) ----------------------

// A point on a lamp, drawn from the table: brighter and larger lamps more often.
public struct LampPoint {
    public LightTriangle lamp;
    public float2 bary;
    public float3 position;
    public float3 normal;       // by the order of the corners
    public float density;       // the chance to be drawn, per square metre
};
public uint light_tries(LightListRef list) { return tries(list); }
LampPoint point_on(LightListRef list, uint number, uint mistake, inout Random random)
{
    LampPoint p;
    p.lamp = list.lights[number];
    p.bary = float2(random_next(random), random_next(random));
    if (p.bary.x + p.bary.y > 1) p.bary = 1 - p.bary;
    p.position = p.lamp.corner + p.bary.x * p.lamp.edge1 + p.bary.y * p.lamp.edge2;
    p.normal = normalize(cross(p.lamp.edge1, p.lamp.edge2));
    p.density = claimed_density(list, p.lamp, mistake);
    return p;
}
// which: 0 to 1, a random slot of the table.
public LampPoint lamp_point(LightListRef list, float which, uint mistake, inout Random random)
{
    uint number = min(uint(which * float(list.count)), list.count - 1);
    const LightSlot slot = list.table[number];
    if (random_next(random) >= slot.own) number = min(slot.other, list.count - 1);
    return point_on(list, number, mistake, random);
}
public float3 light_from(SceneRef scene, LampPoint p) { return light_at(scene, p.lamp, p.bary); }
// How readily light from this side of a lamp is looked for; ahead: `normal` points at us.
public float lamp_side(LightTriangle t, bool ahead)
{
    const bool front = ahead != ((t.flags & kLightMirrored) != 0);
    return !front && (t.flags & kOneSided) != 0 ? BEHIND : 1;
}

// One slot of the table, then its own light or the other one. factor: see
// region_factor.
uint draw_lamp(LightListRef list, float3 origin, inout Random random, out float factor)
{
    if (list.by_region != 0) return draw_from_region(list.regions, origin, random, factor);
    factor = 1;
    const uint number = min(uint(random_next(random) * float(list.count)), list.count - 1);
    const LightSlot slot = list.table[number];
    return random_next(random) >= slot.own ? min(slot.other, list.count - 1) : number;
}

// As lamp_point, for somebody at `origin`: close lamps more often, if there
// are regions.
public LampPoint lamp_point_near(LightListRef list, float3 origin, uint mistake, inout Random random)
{
    float factor;
    const uint number = draw_lamp(list, origin, random, factor);
    LampPoint p = point_on(list, number, mistake, random);
    p.density *= mistake == kRegionUnpaid ? 1 : factor;
    return p;
}

// book-begin: lamp-point-along
// The same for a whole line of sight: each piece of it has other lamps close by. So some places on it are asked in
// turn (`places`: how many metres from its origin), and `whose` is the one that draws. But another of them may be
// likelier to draw the same lamp. What counts is how likely it is for all of them together: the mean.
public static const uint LAMP_PLACES = 4;
public LampPoint lamp_point_along(LightListRef list, float3 origin, float3 direction, float places[LAMP_PLACES], uint whose, uint mistake, inout Random random)
{
    float factor;
    const uint number = draw_lamp(list, origin + places[whose] * direction, random, factor);
    if (list.by_region != 0 && mistake != kPlacesUnpaid) {
        const uint group = list.regions->group_of[number];
        factor = 0;
        for (uint i = 0; i < LAMP_PLACES; ++i) factor += list.regions->slots[region_slots(list.regions, origin + places[i] * direction) + group].factor / LAMP_PLACES;
    }
    LampPoint p = point_on(list, number, mistake, random);         // only now: until here there is less to remember
    p.density *= mistake == kPlacesUnpaid ? 1 : factor;
    return p;
}
// book-end: lamp-point-along

// book-begin: seldom
// Whether somebody at `origin` asks for a lamp at all, and how much more it counts then. Where lamps are to be noticed everybody
// asks, and no random number is drawn for it: there the picture stays as it was.
static const float SELDOM = 1.0 / 16;
public bool asks_for_lamp(LightListRef list, float3 origin, uint mistake, inout Random random, out float counts)
{
    counts = 1;
    if (!(list.noticed > 0) || list.by_region == 0) return true;
    const float arrives = list.regions->arrives[region_at(list.regions, origin)];
    if (arrives >= list.noticed) return true;
    const float chance = max(arrives / list.noticed, SELDOM);
    if (mistake != kSeldomUnpaid) counts = 1 / chance;
    return random_next(random) < chance;
}
// book-end: seldom

// book-begin: candidate
// Such a point as a surface at `origin` sees it: what it takes to choose it.
struct Candidate {
    LampPoint at;
    float3 direction, ray;      // as in ChosenLight
    float cosine;               // at the surface
    float side;                 // see lamp_side
    float pdf;                  // the chance to be drawn, per solid angle; 0: nothing comes from there
};
Candidate draw_candidate(LightListRef list, PathSurface p, float3 v, float3 origin, uint mistake, inout Random random)
{
    Candidate c = {};
    c.at = lamp_point_near(list, origin, mistake, random);
    const float3 to_light = c.at.position - origin;
    c.direction = normalize(to_light);
    c.cosine = dot(p.surface.n, c.direction);
    // Closer to the surface than kMinCosine, brdf() gives nothing.
    if (!(c.cosine > kMinCosine && dot(p.surface.n, v) > kMinCosine && dot(p.geometric_normal, c.direction) > 0)) return c;
    c.pdf = per_solid_angle(c.at.density, to_light, c.at.normal, mistake);
    const bool ahead = dot(c.at.normal, to_light) < 0;      // the lamp faces us, going by the order of its corners
    c.side = lamp_side(c.at.lamp, ahead);
    c.ray = to_light + c.at.normal * ((ahead ? 1 : -1) * leaving_offset(c.at.position, origin));
    return c;
}
// book-end: candidate

// A lamp that a bounce may find as well gets only its share of the light here. A flame is found by nobody
// else, since no ray can hit it: so it claims all.
float claim_of(LightTriangle t, float claim, uint mistake) { return (t.flags & kUnseen) != 0 && mistake != kFlameShares ? 1e15 : claim; }

// book-begin: choose
// Looks at `candidates` points on lamps, drawn from the table, and keeps one:
// each as likely as the light it would bring if nothing were in the way. What
// is kept stands for all, so it is weighted by their mean. `target` may be any
// number that is above 0 wherever light can come from; the better it foretells
// the light, the less noise. (Talbot et al., "Importance Resampling for Global
// Illumination", 2005.) p.surface as seen from v, which it reflects towards.
public ChosenLight choose_light(LightListRef list, SceneRef scene, PathSurface p, float3 v, float3 origin, uint mistake,
                                inout Random random)
{
    Candidate best = {};
    float sum = 0, best_target = 1;
    const uint candidates = tries(list);
    for (uint i = 0; i < candidates; ++i) {
        const Candidate c = draw_candidate(list, p, v, origin, mistake, random);
        const float keep = random_next(random);
        if (!(c.pdf > 0)) continue;
        const float target = dot(brdf(p.surface, v, c.direction) * c.at.lamp.light, float3(0.2126, 0.7152, 0.0722)) * c.cosine * c.side;
        if (!(target > 0)) continue;

        const float weight = target / c.pdf;
        sum += weight;
        if (keep * sum >= weight) continue;
        best = c;
        best_target = target;
    }
    if (!(sum > 0)) return {};
    const float share = mistake == kCandidatesNotShared ? 1 : float(candidates);
    return {best.direction, best.ray, light_from(scene, best.at) * (best.cosine * sum / (share * best_target)), claim_of(best.at.lamp, candidates * best.pdf, mistake), best.at.lamp.instance};
}
// book-end: choose

// book-begin: one-light
// choose_light for one candidate. With nothing to choose from, sum is
// target / pdf, and the target is divided by itself: so it need not be known.
// That spares the material's formula, and at the place where a path has most
// to remember. The number that would choose is drawn all the same: those after
// it stay what they were, and so does the picture, but for rounding.
public ChosenLight one_light(LightListRef list, SceneRef scene, PathSurface p, float3 v, float3 origin, uint mistake,
                             inout Random random)
{
    const Candidate c = draw_candidate(list, p, v, origin, mistake, random);
    if (mistake != kOneNumberLess) random_next(random);
    if (!(c.pdf > 0)) return {};
    return {c.direction, c.ray, light_from(scene, c.at) * (c.cosine / (mistake == kOneUnpaid ? 1 : c.pdf)), claim_of(c.at.lamp, c.pdf, mistake), c.at.lamp.instance};
}
// book-end: one-light
