// Lamps that travel, change, appear and vanish: balls that glow, some of them through a cone. No ray can hit them, so nobody finds them by
// chance, and what is chosen here needs no weight against anything else. base/free_lamps.h hands them over anew in every frame, and
// free_cells.slang finds for each cell of space around the camera which of them count there most.
//
// This file must not import path_surface: tests on the processor put their own raytrace.slang in place of the one that it brings along.
module free_lamps;

import pbr;
import random;

// Must match base/free_lamps.h.
public struct FreeLamp {
    public float3 place;
    public float radius;
    public float3 light;        // what arrives a metre away, straight ahead
    public float cos_cone;      // where it ends; below -1: it shines to all sides
    public float3 ahead;
    public float cos_edge;      // where it begins to get weaker
};
public struct FreeSlot {
    public float own;
    public uint other;
};
public static const uint FEW_LAMPS = 8, FREE_BEST = 8, NO_FREE_LAMP = 0xffff, MOST_FREE_LAMPS = 512;
public struct FreeCell {
    public uint4 best;
    public uint2 chances;
};
public struct FreeLampsRef {
    public float4 grid;         // w: metres of the finest cell; 0: there are no cells, and at most FEW_LAMPS lamps
    public FreeLamp* lamps;
    public FreeSlot* table;
    public FreeCell* cells;
    public uint count;          // 0: no lamps, and no address is one
    public float whole;         // brightness of all together
};

// Deliberate mistakes (--set break=N). Wrong arithmetic only; none changes what memory is read or how long a loop runs.
public static const uint kConeForgotten = 960,      // every lamp shines to all sides
                         kOthersUnpaid = 961,       // the one that stands for all lamps that are not among the best counts once
                         kOthersTwice = 962,        // and it is taken also when it is one of the best, which have been asked already
                         kChanceUnpaid = 963,       // after a bounce one lamp is taken for all, and counts once
                         kSecondAlone = 964,        // the second ray stands for all lamps but the brightest, and counts for one
                         kNarrowBlocks = 965;       // a block keeps the lamps that are strong in its middle, and not those that may be strong anywhere in it

// ---- The cells ----------------------------------------------------------------------

// book-begin: free-grid
public static const uint3 FREE_CELLS = uint3(32, 16, 32);
public static const uint FREE_LEVELS = 3;                       // each four times as coarse as the one before
public static const uint FREE_LEVEL = FREE_CELLS.x * FREE_CELLS.y * FREE_CELLS.z;

public float free_cell_size(float4 grid, uint level) { return grid.w * float(1u << (2 * level)); }
// Whole cells, so that they stay where they are while the camera moves within one.
public float3 free_corner(float4 grid, uint level)
{
    const float size = free_cell_size(grid, level);
    return (floor(grid.xyz / size) - float3(FREE_CELLS / 2)) * size;
}
// Where the cell of this place stands in the list: block by block, 64 cells each, as they are filled.
public uint free_cell_number(uint level, uint3 cell)
{
    const uint3 block = cell / 4, in_block = cell & 3;
    return ((level * (FREE_CELLS.z / 4) + block.z) * (FREE_CELLS.y / 4) + block.y) * (FREE_CELLS.x / 4) * 64 + block.x * 64 + (in_block.z * 4 + in_block.y) * 4 + in_block.x;
}
// The finest that reaches there; beyond all of them the closest cell of the coarsest.
public uint free_cell_at(float4 grid, float3 place)
{
    float3 cell = 0;
    uint level = 0;
    for (; level < FREE_LEVELS; ++level) {
        cell = floor((place - free_corner(grid, level)) / free_cell_size(grid, level));
        if (all(cell >= 0) && all(cell < float3(FREE_CELLS))) break;
    }
    return free_cell_number(min(level, FREE_LEVELS - 1), uint3(clamp(cell, float3(0), float3(FREE_CELLS - 1))));
}
// book-end: free-grid

public uint best_of(FreeCell cell, uint i) { return (cell.best[i / 2] >> (16 * (i & 1))) & 0xffff; }
uint chance_of(FreeCell cell, uint i) { return (cell.chances[i / 4] >> (8 * (i & 3))) & 0xff; }

public float free_bright(float3 light) { return dot(light, float3(0.2126, 0.7152, 0.0722)); }

// ---- One lamp -----------------------------------------------------------------------

// book-begin: free-light
// How much of its light goes this way. turned: the cosine between where it shines and where we are.
public float in_cone(FreeLamp l, float turned, uint mistake)
{
    if (l.cos_cone < -1 || mistake == kConeForgotten) return 1;
    const float t = saturate((turned - l.cos_cone) / (l.cos_edge - l.cos_cone));
    return t * t;
}

// What a lamp brings to a place where nothing is in the way.
public struct FreeLight {
    public float3 direction;    // to its middle, of length 1: what it lights is worked out from there, so without any chance
    public float3 light;        // what arrives, for a surface that faces it; times how often it counts
    public float widens;        // how much its size widens a highlight: added to the square of the material's alpha
};
public FreeLight free_light(FreeLamp l, float3 origin, uint mistake)
{
    const float3 way = l.place - origin;
    const float d2 = dot(way, way), r2 = l.radius * l.radius;
    if (!(d2 > r2)) return {};                  // inside the ball
    FreeLight f;
    f.direction = way / sqrt(d2);
    f.light = l.light * (in_cone(l, -dot(f.direction, l.ahead), mistake) / d2);
    f.widens = r2 / (8 * d2);
    return f;
}

// A ray to a random point of the side of the ball that faces us; it ends just before that. This is what makes shadows soft.
public float3 ray_to_ball(FreeLamp l, float3 origin, float2 u)
{
    const float3 way = l.place - origin;
    const float d2 = dot(way, way), r2 = l.radius * l.radius, d = sqrt(d2);
    const float3 w = way / d;
    const float sin2 = min(r2 / d2, 1), open = sin2 / (1 + sqrt(1 - sin2));     // 1 - the cosine of the angle under which we see its edge
    const float cos_a = 1 - u.x * open, sin_a = sqrt(max(1 - cos_a * cos_a, 0)), phi = 2 * kPi * u.y;
    const float3 side = normalize(cross(w, abs(w.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    const float3 direction = cos_a * w + sin_a * (cos(phi) * side + sin(phi) * cross(w, side));
    return direction * ((d * cos_a - sqrt(max(r2 - d2 * sin_a * sin_a, 0))) * 0.999);
}
// book-end: free-light

// A highlight is the lamp's own image, blurred by the material. A ball that is seen under an angle is no point: on something smooth its image is as
// large as the ball, and as much weaker. widens: FreeLight::widens. Half vectors turn half as far as directions do, which is where its 8 comes from.
public Surface widened(Surface s, float widens)
{
    const float alpha = ggx_alpha(s.roughness);
    s.roughness = min(sqrt(sqrt(alpha * alpha + widens)), 1);
    return s;
}

// The same without any shortcut, for the reference: light from the very point of the ball that the ray goes to, and all points as likely as they are
// large from here. light: for a surface that faces that point.
public struct FreePoint {
    public float3 direction, ray, light;
};
public FreePoint free_point(FreeLamp l, float3 origin, float2 u, uint mistake)
{
    FreePoint p = {float3(0), float3(0), float3(0)};
    const float3 way = l.place - origin;
    const float d2 = dot(way, way), r2 = l.radius * l.radius;
    if (!(d2 > r2)) return p;
    p.ray = ray_to_ball(l, origin, u);
    p.direction = normalize(p.ray);
    p.light = l.light * (in_cone(l, -dot(way, l.ahead) / sqrt(d2), mistake) * 2 / (d2 * (1 + sqrt(1 - r2 / d2))));
    return p;
}

// ---- Which ones ---------------------------------------------------------------------

// book-begin: any-other
// One of the lamps that are not among the best of this cell, drawn by each pixel for itself: if the cell drew it, all of the cell would flash. It is
// drawn from all lamps, the bright ones more often. If it is one of the best, nobody is asked this time, for those have been asked already.
// counts: how many times it counts for that. NO_FREE_LAMP: nobody.
uint any_other(FreeLampsRef f, FreeCell cell, uint mistake, inout Random random, out float counts)
{
    const float u = random_next(random), v = random_next(random);
    counts = 0;
    if (best_of(cell, FREE_BEST - 1) == NO_FREE_LAMP) return NO_FREE_LAMP;      // there is room among the best, so all are there
    uint number = min(uint(u * float(f.count)), f.count - 1);
    const FreeSlot slot = f.table[number];
    if (v >= slot.own) number = min(slot.other, f.count - 1);
    for (uint i = 0; i < FREE_BEST; ++i) {
        if (best_of(cell, i) == number && mistake != kOthersTwice) return NO_FREE_LAMP;
    }
    counts = mistake == kOthersUnpaid ? 1 : f.whole / max(free_bright(f.lamps[number].light), 1e-9);
    return number;
}
// book-end: any-other

// About how bright the surface looks towards v in light from l, times the cosine. Only for choosing: whatever it says, the light is right on
// average. But the closer it comes, the less noise. As brdf(), without its small print.
float guessed(Surface s, float3 v, float3 l)
{
    const float cosine = dot(s.n, l);
    if (!(cosine > kMinCosine)) return 0;
    float sum = free_bright(s.base_color) * (1 - s.metallic) / kPi;
    if (s.finish == kSkin) {
        const float3 h = normalize(v + l);
        const float vh = saturate(dot(v, h)), m = 1 - vh, m2 = m * m, f0 = free_bright(surface_f0(s));
        sum += (f0 + (1 - f0) * m2 * m2 * m) * d_ggx(s.n, h, ggx_alpha(s.roughness)) * 0.25 / max(vh * vh, 0.05);
    }
    return sum * cosine;
}

// For the reference: every lamp is looked at, and one is kept, as likely as the light that it promises. None is promised nothing whose ball may still
// rise above the surface.
public uint free_any(FreeLampsRef f, Surface s, float3 v, float3 origin, uint mistake, inout Random random, out float counts)
{
    uint number = NO_FREE_LAMP;
    float sum = 0, kept = 1;
    for (uint i = 0; i < min(f.count, MOST_FREE_LAMPS); ++i) {
        const FreeLight l = free_light(f.lamps[i], origin, mistake);
        const float bright = (guessed(widened(s, l.widens), v, l.direction) + 0.01) * free_bright(l.light);
        const float keep = random_next(random);
        if (!(bright > 0)) continue;
        sum += bright;
        if (keep * sum >= bright) continue;
        number = i;
        kept = bright;
    }
    counts = sum / kept;
    return number;
}

// book-begin: free-choice
// What a surface that the picture shows asks for: the lamp that is brightest there, and one that stands for all others.
public struct FreeChoice {
    public uint2 lamps;         // NO_FREE_LAMP: none
    public float2 counts;
};
public FreeChoice free_choose(FreeLampsRef f, Surface s, float3 plane, float3 v, float3 origin, uint mistake, inout Random random)
{
    FreeChoice c = {uint2(NO_FREE_LAMP), float2(0)};
    const bool cells = f.grid.w > 0;
    FreeCell cell = {};
    if (cells) cell = f.cells[free_cell_at(f.grid, origin)];
    float brightest = 0, sum = 0, kept = 0, counts_kept = 0;
    for (uint i = 0; i < (cells ? FREE_BEST + 1 : min(f.count, FEW_LAMPS)); ++i) {
        uint number = i;
        float counts = 1;
        if (cells) number = i < FREE_BEST ? best_of(cell, i) : any_other(f, cell, mistake, random, counts);
        const float keep = random_next(random);
        if (number == NO_FREE_LAMP) continue;
        const FreeLight l = free_light(f.lamps[number], origin, mistake);
        if (!(dot(plane, l.direction) > 0)) continue;
        float bright = guessed(widened(s, l.widens), v, l.direction) * free_bright(l.light) * counts;
        if (!(bright > 0)) continue;
        // The brightest has a ray to itself. One that was drawn for many never gets that: it is there by chance, and would flicker.
        if (bright > brightest && !(cells && i == FREE_BEST)) {
            const uint its_number = c.lamps[0];
            const float its_brightness = brightest;
            c.lamps[0] = number;
            c.counts[0] = 1;
            brightest = bright;
            number = its_number;
            bright = its_brightness;
        }
        // Of the others one is kept, each as likely as the light that it promises.
        if (!(bright > 0)) continue;
        sum += bright;
        if (keep * sum >= bright) continue;
        c.lamps[1] = number;
        kept = bright;
        counts_kept = counts;
    }
    if (sum > 0) c.counts[1] = mistake == kSecondAlone ? 1 : counts_kept * sum / kept;
    return c;
}
// book-end: free-choice

// book-begin: free-one
// After a bounce one lamp is enough, taken before anybody has looked at the surface: from the cell, each as likely as it is strong there.
// light: times how often it counts, and the cosine.
public struct FreeOne {
    public uint lamp;           // NO_FREE_LAMP: none this time
    public float3 direction;
    public float3 light;
    public float widens;        // FreeLight::widens
};
public FreeOne free_one(FreeLampsRef f, float3 n, float3 plane, float3 origin, uint mistake, inout Random random)
{
    float u = random_next(random);
    uint number = NO_FREE_LAMP;
    float counts = 0;
    if (f.grid.w > 0) {
        const FreeCell cell = f.cells[free_cell_at(f.grid, origin)];
        const uint at = min(uint(u * 255), 254);
        uint below = 0, chance = 0;
        for (uint i = 0; i < FREE_BEST; ++i) {
            const uint its = chance_of(cell, i);
            if (at >= below && at < below + its) {
                number = best_of(cell, i);
                chance = its;
            }
            below += its;
        }
        if (chance > 0) counts = 255.0 / float(chance);
        else {
            number = any_other(f, cell, mistake, random, counts);
            counts *= 255.0 / float(max(255 - min(below, 255), 1));
        }
    } else {
        number = min(uint(u * float(f.count)), f.count - 1);
        counts = float(f.count);
    }
    FreeOne one = {NO_FREE_LAMP, float3(0), float3(0), 0};
    if (number == NO_FREE_LAMP) return one;
    const FreeLight l = free_light(f.lamps[number], origin, mistake);
    const float cosine = dot(n, l.direction);
    if (!(cosine > kMinCosine) || !(dot(plane, l.direction) > 0) || !any(l.light > 0)) return one;
    one.lamp = number;
    one.direction = l.direction;
    one.widens = l.widens;
    one.light = l.light * (cosine * (mistake == kChanceUnpaid ? 1 : counts));
    return one;
}
// book-end: free-one
