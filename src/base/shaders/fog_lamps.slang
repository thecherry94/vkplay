// The light of lamps in fog, for fog.slang. A place in the fog chosen without
// a thought of the lamps is seldom close to one, where the fog is brightest.
// So a lamp is chosen first, and then a place on the line of sight for it.
module fog_lamps;

import fog_medium;
import free_lamps;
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
// weighted as in choose_light (lights.slang). In a town most lamps are in other streets. There the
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
    float places[LAMP_PLACES] = {};                  // metres
    const float whole = optical_depth(line.medium, line.origin.y, line.direction.y, line.length);
    for (uint i = 0; i < LAMP_PLACES && list.by_region > 1; ++i) {
        // This share of the fog that one sees lies before the place. Towards the sky the line is endless, and nearly all of the fog is at its beginning.
        const float before = (float(i) + random_next(random)) / LAMP_PLACES;
        places[i] = mistake == kPlacesByMetres ? before * line.length : distance_at(line.medium, line.origin.y, line.direction.y, line.length, -log(1 - before * min(line.opacity, 0.9999)), whole);
    }
    for (uint i = 0; i < candidates; ++i) {
        LampPoint p;
        if (list.by_region > 1) p = lamp_point_along(list, line.origin, line.direction, places, i % LAMP_PLACES, mistake, random);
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

// ---- Lamps that travel and vanish ---------------------------------------------------

static const uint BEAM_STEPS = 6, BEAM_PIECES = 8;      // of a line of sight, among few lamps; and among many, with cells

// Deliberate mistakes; those of the passes are in beams.slang.
static const uint kBeamStepsAlike = 970,        // every step of a line gets as much light, however far it is from the lamp
                  kPiecesOverlap = 971;         // among many lamps each piece of a line counts for all of it

public struct Beam {
    public float3 light;        // what all these lamps together turn towards the camera along the whole line if nothing is in the way, as if one saw only fog
    public float3 place, ray;   // where to ask whether something is: chosen as often as light comes from there
};

// book-begin: beam
// From a lamp, a line of sight is a half circle of directions at most, and its cone cuts an interval out of it. Within that the light per angle is
// that of the lamp divided by how far the line passes by: no square of a distance is left that could grow without end. What remains, fog and
// phase function and the edge of the cone, is smooth, and a few steps are enough. from, to: this piece of the line, in metres. counts: how many times
// this light counts.
void add_beam(FreeLamp l, FogLine line, float from, float to, uint steps, uint mistake, float jitter, float counts, inout float u, inout float sum, inout Beam beam, inout FreeLamp chosen)
{
    const float3 to_lamp = l.place - line.origin;
    const float along = dot(to_lamp, line.direction);
    const float3 off = along * line.direction - to_lamp;                // from the lamp to where the line passes it
    const float beside = max(length(off), abs(l.radius));
    float first = atan((from - along) / beside), last = atan((to - along) / beside);
    const float across = dot(off, l.ahead) / beside, with = dot(line.direction, l.ahead);
    if (l.cos_cone > -1 && mistake != kConeForgotten) {
        const float most = sqrt(across * across + with * with);         // the cosine to the direction of the line that is closest to where it shines
        if (most <= l.cos_cone) return;
        const float middle = atan2(with, across), half_open = acos(l.cos_cone / most);
        first = max(first, middle - half_open);
        last = min(last, middle + half_open);
    }
    if (!(last > first)) return;
    const float step = (last - first) / float(steps);
    for (uint i = 0; i < steps; ++i) {
        const float angle = first + (float(i) + jitter) * step;
        const float t = clamp(along + beside * tan(angle), from, to);
        const float here = seen_from(line, t) * phase(line.forward, -sin(angle)) * in_cone(l, cos(angle) * across + sin(angle) * with, mistake) * step * counts / (mistake == kBeamStepsAlike ? 1 : beside);
        const float bright = here * free_bright(l.light);
        if (!(bright > 0 && bright < 1e30)) continue;
        beam.light += here * l.light;
        // One of all steps is kept, as likely as its light. One random number is enough: what is left of it after each decision is as random as before.
        sum += bright;
        const float share = bright / sum;
        if (u < share) {
            u /= share;
            beam.place = line.origin + t * line.direction;
            chosen = l;
        } else {
            u = (u - share) / (1 - share);
        }
    }
}

// jitter: 0 to 1, where in its piece of the line each step lies; the more evenly it is spread over neighbours and frames, the calmer.
public Beam beams_in_fog(FreeLampsRef lamps, FogLine line, float jitter, uint mistake, inout Random random)
{
    Beam beam = {float3(0), float3(0), float3(0)};
    FreeLamp chosen = {};
    float u = random_next(random), sum = 0;
    if (lamps.grid.w == 0) {
        for (uint i = 0; i < min(lamps.count, FEW_LAMPS); ++i) add_beam(lamps.lamps[i], line, 0, line.length, BEAM_STEPS, mistake, jitter, 1, u, sum, beam, chosen);
    } else {
        // In pieces with as much of the fog that one sees in each. Which lamps are strong there says the cell that is about as large as the piece: a finer
        // one knows what is close to its own few places, and a weak lamp beside the rest of the piece would be missed. The best stand for all others as well, as much
        // as those bring together: to draw one of the others now and then would be right, too, but restless.
        const float whole = optical_depth(line.medium, line.origin.y, line.direction.y, line.length);
        float from = 0;
        for (uint piece = 0; piece < BEAM_PIECES; ++piece) {
            const float hidden = min(line.opacity, 0.9999) / BEAM_PIECES;
            const float to = piece + 1 == BEAM_PIECES ? line.length : distance_at(line.medium, line.origin.y, line.direction.y, line.length, depth_hiding(hidden * float(piece + 1)), whole);
            const float at = distance_at(line.medium, line.origin.y, line.direction.y, line.length, depth_hiding(hidden * (float(piece) + 0.5)), whole);
            const FreeCell cell = lamps.cells[free_cell_at(lamps.grid, line.origin + at * line.direction, 0.7 * (to - from))];
            const float counts = 1 / share_of_best(cell);
            for (uint i = 0; i < FREE_BEST; ++i) {
                const uint number = best_of(cell, i);
                if (number == NO_FREE_LAMP) break;
                add_beam(lamps.lamps[number], line, mistake == kPiecesOverlap ? 0 : from, mistake == kPiecesOverlap ? line.length : to, 1, mistake, frac(jitter + 0.61803399 * float(piece)), counts, u, sum, beam, chosen);
            }
            from = to;
        }
    }
    const float2 where = float2(random_next(random), random_next(random));
    if (sum > 0) beam.ray = ray_to_ball(chosen, beam.place, where);
    return beam;
}
// book-end: beam
