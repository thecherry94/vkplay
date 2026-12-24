// The surface of a pool: how it leans at any place and moment, and how the sun
// shines through it. Only arithmetic, the same for every pass and for the
// program (base/water.cpp has the heights in C++, for what floats on it).
module water;

import clear;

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
};

// Deliberate mistakes (--set break=N).
public static const uint kWallsSwallow = 504,       // rings vanish at the walls
                         kNoFocus = 505,            // the sun shines through waves as through a level surface
                         kSunStraight = 506,        // and is not bent on its way in
                         kSunUndimmed = 507;        // nor weakened by the water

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
    if (!(w.level.z > 0)) return 0;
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
    return slope;
}
// book-end: rings

public float3 water_normal(Water* w, float2 at, float finest, uint mistake)
{
    const float2 slope = water_slope(w, at, finest, mistake);
    return normalize(float3(-slope.x, 1, -slope.y));
}

// The normal of a clear body's face, if it is the surface of this pool. `n` points to where the light comes from.
public float3 waved(Water* w, float3 n, float3 position, float finest, uint mistake)
{
    if (!(abs(n.y) > 0.9) || abs(position.y - w.level.x) > 0.002 || !in_pool(w, position.xz)) return n;
    return water_normal(w, position.xz, finest, mistake) * (n.y > 0 ? 1 : -1);
}

// book-begin: sun-in-water
// The sun for a place under water. A level surface bends all of its light by the same angle, and
// where the ray to the place comes through that surface is known without looking for it: `enters`.
// From there the way to the sun is through air. The waves only gather light here and
// spread it there; how much, a small picture knows (water_light.slang), drawn anew in every
// frame. It is asked with `enters`, so that it serves walls and bottom alike; on its
// way down light is only half gathered half way down.
public struct SunInWater {
    public float3 enters;           // where a ray to the sun begins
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
    s.gathered = mistake == kNoFocus ? 0 : saturate((w.level.x - at.y) / max(w.level.x - w.level.y, 1e-3));
    return s;
}
// book-end: sun-in-water
