// The wind over open land: where it blows now, and how hard. Everything that leans or bends
// asks here, so a wave that runs through the grass is the one that arrives in the tree.
// The same in C++: base/sway.cpp; a test holds the two against each other.
module gust;

// book-begin: value-noise
// Smooth chance: a number from -1 to 1 for each corner of a grid, blended in between.
uint scrambled(uint3 at)
{
    uint h = at.x * 0x8da6b343u ^ at.y * 0xd8163841u ^ at.z * 0xcb1ab31fu;
    h = (h ^ (h >> 13)) * 0x5bd1e995u;
    return h ^ (h >> 15);
}
public float chance(float2 p, uint seed)
{
    const float2 cell = floor(p), f = p - cell, s = f * f * f * (f * (f * 6 - 15) + 10);
    const uint2 at = uint2(int2(cell));
    float4 corner;
    for (uint i = 0; i < 4; ++i) corner[i] = float(scrambled(uint3(at.x + (i & 1), at.y + (i >> 1), seed)) & 0xffffff) / 8388607.5 - 1;
    const float2 rows = lerp(corner.xz, corner.yw, s.x);
    return lerp(rows.x, rows.y, s.y);
}
// Three of them at once, in space.
public float3 chance3(float3 p)
{
    const float3 cell = floor(p), f = p - cell, s = f * f * f * (f * (f * 6 - 15) + 10);
    const uint3 at = uint3(int3(cell));
    float3 sum = 0;
    for (uint i = 0; i < 8; ++i) {
        const uint3 o = uint3(i & 1, (i >> 1) & 1, i >> 2);
        const uint h = scrambled(at + o);
        const float3 share = lerp(1 - s, s, float3(o));
        sum += share.x * share.y * share.z * (float3(h & 0x3ff, (h >> 10) & 0x3ff, (h >> 20) & 0x3ff) / 511.5 - 1);
    }
    return sum;
}
// book-end: value-noise

public struct Wind {
    public float2 way;              // where it blows to, along x and z; 1 long
    public float strength;          // 0: none, 1: a fresh breeze
    public float street;            // 1: between houses
};

// book-begin: gust
// 0 calm to 1. Taylor's old idea: what the wind brings changes slowly, it is mostly carried past. So all of this is one
// pattern that travels. It is made of fronts, some forty metres from one to the next, never quite the same distance and never quite straight. A front comes
// suddenly and dies down slowly. Some are strong, some hardly there.
public static const float GUST_SPEED = 6.5;     // metres per second
static const float FRONTS_APART = 42;
// Between houses there is no room for fronts. There it blows in the gusts that carry the street's rain and steam (base/wind.h; wind_at in sparks.slang):
// sines that come again every 24 seconds and walk down the street.
float street_gust(float z, float clock)
{
    const float t = 2 * 3.14159265 / 24 * (clock + z / 1.5);
    return smoothstep(0.1, 0.7, -(0.5 * sin(t) + 0.3 * sin(2 * t + 1.9) + 0.2 * sin(3 * t + 4.1)));
}
public float gust_at(Wind wind, float2 place, float clock)
{
    if (wind.street > 0) return street_gust(place.y, clock);
    const float along = dot(place, wind.way) - GUST_SPEED * clock, across = wind.way.x * place.y - wind.way.y * place.x;
    const float since = -along / FRONTS_APART + 0.75 * chance(float2(along / 75, across / 34), 1) + 0.12 * chance(float2(along / 14, across / 11), 2), behind = since - floor(since);
    const float strong = saturate(0.68 + 0.75 * chance(float2(along / 58, across / 47), 6));
    return strong * smoothstep(0, 0.16, behind) * (1 - smoothstep(0.24, 1, behind));
}

// book-begin: swing
// Heavy things do not follow at once. A trunk, a bough is a mass on a spring: pushed now, it is out farthest half a swing later, comes back, and goes a little too far. What such a thing does under any push
// is the sum of what it does under many short ones, each fading as it gets older. So the last seconds of the gust are asked for once more in every frame, and nobody has to remember anything.
static const uint SWING_STEPS = 16;
public float swing_at(Wind wind, float2 place, float clock, float hertz, float damping)
{
    const float swings = 6.2831853 * hertz, apart = 0.16 / hertz;       // sixteen steps are two and a half swings
    float sum = 0, all = 0;
    for (uint i = 0; i < SWING_STEPS; ++i) {
        const float ago = (float(i) + 0.5) * apart, share = exp(-damping * swings * ago) * sin(swings * ago);
        sum += share * gust_at(wind, place, clock - ago);
        all += share;
    }
    return sum / all;
}
public static const float TRUNK_HERTZ = 0.25, TRUNK_DAMPING = 0.16, BOUGH_HERTZ = 0.8, BOUGH_DAMPING = 0.20;    // of a lime of 19 metres in leaf, about
public static const float CLOTH_HERTZ = 0.55, CLOTH_DAMPING = 0.35;     // of a sheet on a line: a pendulum of 1.3 metres, which the air soon stops
// book-end: swing

// How far something leans to the side, in metres for each metre of height, if it gives way as much as grass.
// ripples: 1 for grass, where waves of three metres run inside a gust; 0 for a tree, which swings after it. stiff: it does not (a deliberate mistake). hangs: washing, which swings
// after it as well, but sooner, and has waves of its own.
public float2 lean_at(Wind wind, float2 place, float clock, float ripples, bool stiff = false, bool hangs = false)
{
    float gust = ripples > 0 || stiff ? gust_at(wind, place, clock) : swing_at(wind, place, clock, TRUNK_HERTZ, TRUNK_DAMPING);
    if (hangs && !stiff) gust = swing_at(wind, place, clock, CLOTH_HERTZ, CLOTH_DAMPING);       // by itself: numbers chosen while it runs would change the last digit of everything that stands
    const float2 beside = float2(-wind.way.y, wind.way.x);
    const float along = dot(place, wind.way) - 0.62 * GUST_SPEED * clock, across = dot(place, beside);
    const float wave = chance(float2(along / 3.1, across / 6.5), 3), aside = chance(float2(along / 5.3, across / 4.1), 4);
    const float rocks = sin(2.1 * clock + 40 * chance(place / 9, 5));
    const float with = 0.08 + 0.95 * gust + (ripples > 0 ? ripples * (0.09 + 0.26 * gust) * wave : (0.03 + 0.08 * gust) * rocks);
    return wind.strength * (with * wind.way + (0.05 + 0.14 * gust) * (ripples > 0 ? ripples * aside : 0.5 * rocks * aside) * beside);
}
// book-end: gust

// book-begin: tremble
// The small movement of grass and corn, in metres for each metre of height, on top of lean_at: a slow noise and a quick one. Each square has its own, and all blades in it go along. Squares wider than a
// step or two take the mean of what is in them (ripples), and that is little.
public float2 tremble_at(Wind wind, float2 place, float clock, float ripples)
{
    const float2 slow = chance3(float3(place * 0.9, clock * 0.9)).xy, quick = chance3(float3(place * 2.3 + 17, clock * 2.7)).xy;
    return wind.strength * ripples * (0.13 * slow + 0.06 * quick);
}
// book-end: tremble
