// The surface of a pool: how it leans at any place and moment, and how the sun
// shines through it. Only arithmetic, the same for every pass and for the
// program (base/water.cpp has the heights in C++, for what floats on it).
module water;

import clear;
import pbr;

public static const uint RINGS = 12, SWELL = 6;
static const uint WALLED = 6;               // so many of the rings are long enough to come back from the walls
static const float kHalfTurn = 3.14159265;

// Must match WaterData in base/water.h, which says what the numbers mean.
public struct Water {
    public float4 rect;                     // x, z of one corner and of the other
    public float4 level;                    // height of the surface, of the bottom; 1: there are waves; texture number of the sun's pattern
    public float4 fall;                     // x, z: where something falls in, z: how much, w: radius of the foam
    public float4 clearness;                // rgb: what a centimetre leaves, a: index of refraction
    public float4 rings[RINGS];             // 2 pi / length, slope, phase, 1 / reach
    public float4 swell[SWELL];             // 2 pi / length along x and z, slope, phase
    public float4 churn;                    // x: seconds, for foam and stream; y: from which height the stream falls; z: number of the pool's material + 1, 0: others are made of it too
    // Where wind blows over it, it is a lake (base/lake.h), and all of this is meant; otherwise 0.
    public float4 lake;                     // x: 1: it is one; y: variance of slopes too short for the maps of waves; zw: how far the breeze has moved, metres
    public float4 wind;                     // xy: where it blows to, x and z; zw: 1 / size of the two maps of waves, metres
    public float4 body;                     // rgb: share of daylight that deep water gives back; w: variance of slopes that the sun's own width stands for
    public float2* slopes;                  // the maps as numbers: wave_slopes in base/wind_waves.h
    public float2 surf;                     // seconds, of what follows; and how high the waves are that reach the shore, metres from the middle to the crest: 0: none do
};
public bool is_lake(Water* w) { return w.lake.x > 0; }

// Deliberate mistakes (--set break=N).
public static const uint kWallsSwallow = 504,       // rings vanish at the walls
                         kNoFocus = 505,            // the sun shines through waves as through a level surface
                         kSunStraight = 506,        // and is not bent on its way in
                         kSunUndimmed = 507,        // nor weakened by the water
                         kShadowsStill = 514,       // shadows on the ground have the edges that still water would give them
                         kFoamJumps = 516;          // patterns of foam come and go at once

public bool in_pool(Water* w, float2 at) { return w.level.z >= 0 && all(at >= w.rect.xy) && all(at <= w.rect.zw); }

// book-begin: rings
// Rings run away from where something falls in. A steady stream would make steady
// rings; a real one trembles, so there are twelve of different length, each at the
// speed its length has. At a wall they come back, as if a second pool lay behind it, mirrored,
// with a stream of its own. (That is exact for walls at right angles, and as simple as it is old.)
// The slope: how much the surface rises per metre along x and z. finest: waves
// shorter than twice this many metres cannot be seen from here, and are left out.
float2 ring_slopes(Water* w, float2 from, float share, uint count, float2 at, float finest)
{
    const float2 off = at - from;
    const float r = sqrt(dot(off, off) + 0.03 * 0.03);
    const float2 outwards = off / r;
    const float spread = share * sqrt(0.05 / r);        // the same water in ever longer rings
    float sum = 0;
    for (uint i = 0; i < count; ++i) {
        const float4 ring = w.rings[i];
        const float seen = saturate(2 - ring.x * finest * (1 / kHalfTurn));
        sum -= ring.y * seen * exp(-r * ring.w) * sin(ring.x * r + ring.z);
    }
    return outwards * (sum * spread);
}

public float2 water_slope(Water* w, float2 at, float finest, uint mistake)
{
    if (!(w.level.z > 0) || is_lake(w)) return 0;       // waves of a lake come after the G-buffer: lake.slang
    float2 slope = 0;
    if (w.fall.z > 0) {
        const float2 from = w.fall.xy;
        slope = ring_slopes(w, from, w.fall.z, RINGS, at, finest);
        if (mistake != kWallsSwallow) {
            const float keeps = 0.7 * w.fall.z;         // stone and tiles take the rest
            slope += ring_slopes(w, float2(2 * w.rect.x - from.x, from.y), keeps, WALLED, at, finest);
            slope += ring_slopes(w, float2(2 * w.rect.z - from.x, from.y), keeps, WALLED, at, finest);
            slope += ring_slopes(w, float2(from.x, 2 * w.rect.y - from.y), keeps, WALLED, at, finest);
            slope += ring_slopes(w, float2(from.x, 2 * w.rect.w - from.y), keeps, WALLED, at, finest);
        }
    }
    for (uint i = 0; i < SWELL; ++i) {
        const float4 s = w.swell[i];
        slope -= s.xy * (s.z / max(length(s.xy), 1e-3) * sin(dot(s.xy, at) + s.w));
    }
    return slope + churned(w, at);
}
// book-end: rings

// book-begin: foam
// Where the stream falls in it takes air along. The bubbles come up around it: a closed white patch in the middle, which
// drifts outwards, is torn into strands there, and vanishes. A strand is the line along which a noise that
// is itself bent by another has its middle value; the further out, the less beside that line is white.
// The pattern grows from the middle, and three of them, each a third of its life behind the other, take
// turns, softly, so that nothing jumps. Nothing is thinner than a few millimetres: a pixel is no smaller.
static const float kFoamLasts = 2.4, kFoamCell = 0.027;      // seconds; metres
uint foam_bits(int2 cell, uint number)
{
    uint h = uint(cell.x) * 0x8da6b343u ^ uint(cell.y) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return h ^ h >> 15;
}
// Two numbers from 0 to 1 that change smoothly from place to place.
public float2 foam_noise(float2 at, uint number)
{
    const int2 cell = int2(floor(at));
    float2 f = at - floor(at);
    f = f * f * (3 - 2 * f);
    float2 sum = 0;
    for (int k = 0; k < 4; ++k) {
        const int2 corner = int2(k & 1, k >> 1);
        const uint h = foam_bits(cell + corner, number);
        const float2 weight = lerp(1 - f, f, float2(corner));
        sum += float2(h & 0xffff, h >> 16) / 65535.0 * (weight.x * weight.y);
    }
    return sum;
}
// The share of the surface that is white there, 0 to 1.
public float foam_at(Water* w, float2 at, uint mistake = 0)
{
    const float2 off = at - w.fall.xy;
    const float out = length(off) / max(w.fall.w, 1e-3);
    if (!(w.level.z > 0 && w.fall.z > 0) || out > 2) return 0;
    float white = 0;
    for (uint i = 0; i < 3; ++i) {
        const float turns = w.churn.x / kFoamLasts + float(i) / 3, age = frac(turns);
        const uint number = uint(floor(turns)) * 3 + i;
        const float2 place = off / ((0.65 + 0.7 * age) * kFoamCell);
        const float2 noise = foam_noise(place + 1.7 * (foam_noise(place * 0.55, number + 7) - 0.5), number);
        const float strand = 1 - 1.25 * abs(2 * noise.x - 1), needed = -0.10 + 0.90 * smoothstep(0, 1.7, out + 0.5 * (noise.y - 0.5));
        const float bubbles = 0.45 + 0.75 * foam_noise(place * 3.7, number + 13).x;
        const float share = mistake == kFoamJumps ? 1.0 / 3 : (1 - cos(6.2831853 * age)) / 3;       // of all three together: 1
        white += share * bubbles * smoothstep(needed - 0.15, needed + 0.30, strand);
    }
    return 0.9 * white * (1 - smoothstep(0.9, 2, out));
}
// What it is made of: water and air, which together throw most light back.
public Surface foam_surface() { return {float3(0.52, 0.58, 0.58), 0, 0.6, float3(0, 1, 0)}; }

// The same place boils: short waves without any order.
float2 churned(Water* w, float2 at)
{
    const float2 off = at - w.fall.xy;
    const float r2 = dot(off, off) / (w.fall.w * w.fall.w);
    if (!(w.fall.z > 0) || r2 > 9) return 0;
    float2 slope = 0;
    for (uint i = 0; i < 5; ++i) {
        const float towards = 2.39996 * i + 0.4, per_metre = 260 + 90 * i;
        const float2 way = float2(cos(towards), sin(towards));
        slope += way * sin(per_metre * dot(way, off) + w.churn.x * (23 + 7.3 * i) + 1.9 * i);
    }
    return slope * (0.16 * min(w.fall.z, 2) * exp(-r2));
}
// book-end: foam

// book-begin: enters-water
// Through which point of a level surface one sees a point below it. By Snell's law
// sin(outside) = n sin(inside), one equation for one number: how far from the eye, along the water, the
// point is. Newton's way finds it in a few steps from a good guess.
public float3 enters_water(float3 eye, float3 thing, float level, float n)
{
    const float high = max(eye.y - level, 1e-3), deep = max(level - thing.y, 1e-4);
    const float2 across = thing.xz - eye.xz;
    const float far = length(across);
    float x = far * high / (high + deep / n);
    for (uint i = 0; i < 4; ++i) {
        const float a = x * x + high * high, y = far - x, b = y * y + deep * deep;
        const float off = x / sqrt(a) - n * y / sqrt(b);
        const float slope = high * high / (a * sqrt(a)) + n * deep * deep / (b * sqrt(b));
        x = clamp(x - off / slope, 0, far);
    }
    const float2 at = eye.xz + across * (far > 1e-5 ? x / far : 0);
    return float3(at.x, level, at.y);
}
// book-end: enters-water

// book-begin: breeze
// A breeze lies on the water in patches: here it is nearly calm, there it is ruffled, and the patches move with the wind. Over so much water that several of them
// lie in it, their mean.
public float breeze(Water* w, float2 at, float reach)
{
    const float2 p = at - w.lake.zw;
    const float here = smoothstep(0.30, 0.70, 0.6 * foam_noise(p / 38, 101).x + 0.4 * foam_noise(p / 13, 102).y);
    return lerp(0.30, 1.25, lerp(here, 0.5, saturate(reach / 25)));
}
// book-end: breeze

// book-begin: surf
// The small waves that reach the shore. Where it is shallow a wave is as fast as the root of gravity times depth. On an even slope the way to the edge therefore takes 2 sqrt(depth / gravity) / slope
// seconds, and that is all one has to know: crests that will arrive at the same time stand where the water is equally deep. So they turn towards the shore by themselves, as real ones do.
public static const float SURF_BEAT = 9.42477796, SURF_FALLS = 1.0 / 18, GRAVITY = 9.81;      // three waves in two seconds: a whole number of them in 512 seconds, after which the clock begins again
public float surf_phase(Water* w, float2 at, float deep) { return SURF_BEAT * (w.surf.x + 2 * sqrt(max(deep, 0) / GRAVITY) / SURF_FALLS) + 9 * foam_noise(at / 2.6, 214).x; }
// Some are higher than others, and not everywhere at the same time.
public float surf_height(Water* w, float2 at) { return w.surf.y * (0.35 + 1.1 * foam_noise(at / 1.7 + float2(0.23, -0.31) * w.surf.x, 215).x); }
// How far up the last one has come: metres above the level. It comes fast and goes slowly.
public float surf_runs_up(Water* w, float2 at)
{
    const float beat = frac(surf_phase(w, at, 0) / 6.2831853), up = beat < 0.35 ? beat / 0.35 : (1 - beat) / 0.65;
    return 2.6 * surf_height(w, at) * up * (2 - up);
}
// book-end: surf

// The water's own colour, for a way of so many metres to what is seen in it. daylight: on a level square metre.
public float3 lake_body(Water* w, float3 daylight, float metres) { return w.body.rgb * daylight / 3.14159265 * (1 - absorbed(w.clearness.rgb, 1.5 * metres, 0)); }

// For the reference, which knows no maps but their numbers: how a lake leans at one place, along x and z.
static const uint WAVE_CELLS = 256;
public float2 lake_slope(Water* w, float2 at)
{
    const float2 wind = w.wind.xy, p = float2(dot(at, wind), wind.x * at.y - wind.y * at.x);
    float2 sum = 0;
    for (uint map = 0; map < 2; ++map) {
        const float2 cell = p * (map == 0 ? w.wind.z : w.wind.w) * WAVE_CELLS - 0.5, low = floor(cell), part = cell - low;
        const uint2 a = uint2(int2(low)) & (WAVE_CELLS - 1), b = (a + 1) & (WAVE_CELLS - 1);
        float2* first = w.slopes + map * WAVE_CELLS * WAVE_CELLS;
        sum += lerp(lerp(first[a.y * WAVE_CELLS + a.x], first[a.y * WAVE_CELLS + b.x], part.x), lerp(first[b.y * WAVE_CELLS + a.x], first[b.y * WAVE_CELLS + b.x], part.x), part.y);
    }
    sum *= breeze(w, at, 0);
    return float2(wind.x * sum.x - wind.y * sum.y, wind.y * sum.x + wind.x * sum.y);
}

public float3 water_normal(Water* w, float2 at, float finest, uint mistake)
{
    const float2 slope = water_slope(w, at, finest, mistake);
    return normalize(float3(-slope.x, 1, -slope.y));
}

// book-begin: stream
// The stream is no rod of glass: it trembles, and carries its dents down with it. How long a bit of water has been
// falling tells which moment of the spout's trembling it brings along. The dents grow on the way.
float3 streamed(Water* w, float3 n, float3 position)
{
    const float2 off = position.xz - w.fall.xy;
    const float down = w.churn.y - position.y;
    if (!(w.level.z > 0 && w.fall.z > 0) || position.y < w.level.x + 0.001 || down < 0 || dot(off, off) > 0.25 * 0.25) return n;
    const float left = w.churn.x - sqrt(2 * down / 9.81);       // when it left the spout
    const float around = atan2(n.z, n.x);
    float dent = 0;
    for (uint i = 0; i < 4; ++i) dent += sin(left * (61 + 29.3 * i) + around * float(1 + i % 3) + 2.1 * i) * (i % 2 == 0 ? 1 : 0.7);
    return normalize(n + float3(0, 0.22 * dent * saturate(down / (w.churn.y - w.level.x)), 0));
}
// book-end: stream

// Whether this place on a clear body, with this normal, is the surface of the pool.
public bool on_pool(Water* w, float3 n, float3 position) { return abs(n.y) > 0.9 && abs(position.y - w.level.x) < 0.002 && in_pool(w, position.xz); }

// What the G-buffer holds of a clear body: only its front. What is behind it others look for (clear_paths.slang); whoever does not
// know of that sees something dark that mirrors, as deep water is from far away.
public float3 dark_colour(float3 clearness) { return 0.03 * pow(max(clearness, 1e-6), 50); }

// The normal of a clear body's face, waved if it is that. `n` points to where the light comes from.
public float3 waved(Water* w, float3 n, float3 position, float finest, uint mistake)
{
    if (!on_pool(w, n, position)) return streamed(w, n, position);
    return water_normal(w, position.xz, finest, mistake) * (n.y > 0 ? 1 : -1);
}

// book-begin: lands
// Where light that comes in at this point of the surface lands on the bottom, given by the point through which it
// would have come had the water been still. In that way the picture of it covers the surface, wherever the sun stands.
public float2 lands(Water* w, float3 to_sun, float2 from, uint mistake)
{
    const float deep = w.level.x - w.level.y, ratio = 1 / w.clearness.a;
    float3 still, waved;
    bend(-to_sun, float3(0, 1, 0), ratio, 0, still);
    bend(-to_sun, mistake == kNoFocus ? float3(0, 1, 0) : water_normal(w, from, 0, mistake), ratio, 0, waved);
    return from + deep * (waved.xz / max(-waved.y, 0.05) - still.xz / max(-still.y, 0.05));
}
// book-end: lands

// book-begin: sun-in-water
// The sun for a place under water. A level surface bends all of its light by the same angle, and
// where the ray to the place comes through that surface is known without looking for it: `enters`.
// From there the way to the sun is through air. The waves only gather light here and
// spread it there; how much, a small picture knows (water_light.slang), drawn anew in every
// frame. It is asked with `enters`, so that it serves walls and bottom alike; on its
// way down light is only half gathered half way down.
public struct SunInWater {
    public float3 enters;           // where a ray to the sun begins: half a centimetre below the surface, because petals sink into the troughs of waves.
                                    // It must not stop at the water's own face
    public float3 direction;        // from the place towards the light, in the water
    public float3 share;            // of the sun's light on a surface that faces it
    public float2 pattern;          // where to look in the picture; 0 to 1
    public float gathered;          // how much of the pattern there is here already
};
public SunInWater sun_in_water(Water* w, float3 at, float3 to_sun, uint mistake)
{
    SunInWater s;
    const float ratio = 1 / w.clearness.a;
    float3 down;
    bend(-to_sun, float3(0, 1, 0), ratio, mistake == kSunStraight ? kStraightOn : 0, down);
    s.direction = -down;
    const float way = max(w.level.x - at.y, 0) / max(s.direction.y, 0.05);
    s.enters = at + s.direction * way;
    // What falls on a square metre of water falls on a square metre below it. Seen from the light, both are smaller.
    const float passes = 1 - face_share(to_sun.y, ratio, 0);
    s.share = passes * to_sun.y / max(s.direction.y, 0.05) * (mistake == kSunUndimmed ? float3(1) : absorbed(w.clearness.rgb, way, mistake));
    s.pattern = (s.enters.xz - w.rect.xy) / max(w.rect.zw - w.rect.xy, 1e-3);
    if (!is_lake(w)) s.enters.y -= 0.005;           // a lake has a shore: there that would be in the ground already
    s.gathered = mistake == kNoFocus ? 0 : saturate((w.level.x - at.y) / max(w.level.x - w.level.y, 1e-3));
    return s;
}
// What the picture says (`seen`): how much light there is of what still water would let through, and through where it comes.
public float with_waves(Water* w, inout SunInWater s, float4 seen, uint mistake)
{
    if (!(w.level.z > 0) || is_lake(w)) return 1;
    if (mistake != kShadowsStill) {
        const float2 at = s.enters.xz + seen.yz / max(seen.x, 1e-3) * s.gathered;
        s.enters.xz = clamp(at, w.rect.xy, w.rect.zw);
    }
    return lerp(1, seen.x, s.gathered);
}
// book-end: sun-in-water
