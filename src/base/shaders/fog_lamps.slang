// The light of lamps in fog, for fog.slang. A place in the fog chosen without
// a thought of the lamps is seldom close to one, where the fog is brightest.
// So a lamp is chosen first, and then a place on the line of sight for it.
module fog_lamps;

import fog_medium;
import lights;
import random;
import scene_data;
import sun_ray;         // leaving_offset

// One line of sight through the fog.
public struct FogLine {
    public float3 origin, direction;
    public float length;        // to the surface
    public float opacity;       // of the fog up to there
    public float forward;       // of the phase function
    public Medium medium;
};

public struct LampInFog {
    public float3 place;        // in the fog
    public float3 ray;          // from there to just before the lamp: nothing may be between 0 and 1 times this
    public float3 light;        // what the whole line turns towards the camera if nothing is, as if one saw only fog
};

// A deliberate mistake (--set break=N); the others are in fog.slang.
static const uint kPlaceUnpaid = 136, kPlacesByMetres = 462;

// book-begin: lamp-place
// Seen from a lamp, equal angles along the line of sight get about equal
// amounts of its light: close by the light is strong, but the line runs
// through the angle quickly; far away both are weak in the same measure. So
// the angle is chosen evenly. (Kulla and Fajardo, "Importance Sampling
// Techniques for Path Tracing in Participating Media", 2012.)
struct Angles {
    float along;                // at what distance on the line the lamp is passed
    float beside;               // how far away it is there
    float first, last;          // the angles of the line's ends
};
Angles angles_from(float3 lamp, FogLine line)
{
    const float3 to_lamp = lamp - line.origin;
    Angles a;
    a.along = dot(to_lamp, line.direction);
    a.beside = max(length(to_lamp - a.along * line.direction), 1e-3);
    a.first = atan(-a.along / a.beside);
    a.last = atan((line.length - a.along) / a.beside);
    return a;
}
float place_at(Angles a, float share) { return a.along + a.beside * tan(lerp(a.first, a.last, share)); }
// The chance per metre of the line that it is this place.
float chance_of(Angles a, float t)
{
    const float off = t - a.along;
    return a.beside / (max(a.last - a.first, 1e-9) * (a.beside * a.beside + off * off));
}
// book-end: lamp-place

// The share of what one sees in the fog that comes from a metre at the distance t.
float seen_from(FogLine line, float t)
{
    const float y = line.origin.y + t * line.direction.y;
    return density_at(line.medium, y) * exp(-optical_depth(line.medium, line.origin.y, line.direction.y, t)) / line.opacity;
}

// book-begin: lamp-in-fog
// Looks at some points on lamps, each with a place in the fog, and keeps one:
// each as likely as the light it would bring if nothing were in the way,
// weighted as in choose_light (lights.slang). In a town most lamps are in other streets. Where the scene has regions, the
// points are drawn from places along the line, as many metres apart as makes each see an equal share of the fog.
// Otherwise the points are spread evenly over the list of lamps. The places are spread evenly over the angles, so that
// no two candidates look at the same.
public LampInFog choose_lamp_in_fog(LightListRef list, SceneRef scene, FogLine line, uint mistake, inout Random random)
{
    LampInFog chosen = {};
    LampPoint kept = {};
    float sum = 0, kept_target = 1, kept_share = 0;
    const uint candidates = light_tries(list);
    const float start = random_next(random);
    float3 places[LAMP_PLACES] = {};
    const float whole = optical_depth(line.medium, line.origin.y, line.direction.y, line.length);
    for (uint i = 0; i < LAMP_PLACES && list.by_region != 0; ++i) {
        // This share of the fog that one sees lies before the place. Towards the sky the line is endless, and nearly all of the fog is at its beginning.
        const float before = (float(i) + random_next(random)) / LAMP_PLACES;
        const float t = mistake == kPlacesByMetres ? before * line.length : distance_at(line.medium, line.origin.y, line.direction.y, line.length, -log(1 - before * min(line.opacity, 0.9999)), whole);
        places[i] = line.origin + t * line.direction;
    }
    for (uint i = 0; i < candidates; ++i) {
        LampPoint p;
        if (list.by_region != 0) p = lamp_point_along(list, places, i % LAMP_PLACES, mistake, random);
        else p = lamp_point(list, (float(i) + random_next(random)) / float(candidates), mistake, random);
        const float keep = random_next(random);
        const Angles a = angles_from(p.position, line);
        const float t = clamp(place_at(a, frac(start + 0.61803399 * float(i))), 0, line.length);
        const float seen = seen_from(line, t), chance = mistake == kPlaceUnpaid ? seen : chance_of(a, t);

        const float3 place = line.origin + t * line.direction, to_lamp = p.position - place;
        const float distance2 = max(dot(to_lamp, to_lamp), 1e-8);
        const float3 l = to_lamp / sqrt(distance2);
        const float facing = dot(p.normal, l);
        // Of the light of one square metre of the lamp: what arrives here, is
        // turned towards the camera and gets there.
        const float share = seen * phase(line.forward, dot(line.direction, l)) * abs(facing) / distance2;
        const float target = share * dot(p.lamp.light, float3(0.2126, 0.7152, 0.0722)) * lamp_side(p.lamp, facing < 0);
        const float weight = target / (chance * p.density);
        if (!(weight > 0 && weight < 1e30)) continue;       // also NaN: a lamp that is never chosen, or seen from its edge
        sum += weight;
        if (keep * sum >= weight) continue;
        kept = p;
        kept_target = target;
        kept_share = share;
        chosen.place = place;
        chosen.ray = to_lamp + p.normal * ((facing < 0 ? 1 : -1) * leaving_offset(p.position, place));
    }
    if (sum > 0) chosen.light = light_from(scene, kept) * (kept_share * sum / (float(candidates) * kept_target));
    return chosen;
}
// book-end: lamp-in-fog
