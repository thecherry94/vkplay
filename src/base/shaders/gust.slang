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
    public float unused;
};

// book-begin: gust
// 0 calm to 1. Taylor's old idea: what the wind brings changes slowly, it is mostly carried past. So all of this is one
// pattern that travels. It is made of fronts, some forty metres from one to the next, never quite the same distance and never quite straight. A front comes
// suddenly and dies down slowly. Some are strong, some hardly there.
public static const float GUST_SPEED = 6.5;     // metres per second
static const float FRONTS_APART = 42;
public float gust_at(Wind wind, float2 place, float clock)
{
    const float along = dot(place, wind.way) - GUST_SPEED * clock, across = wind.way.x * place.y - wind.way.y * place.x;
    const float since = -along / FRONTS_APART + 0.75 * chance(float2(along / 75, across / 34), 1) + 0.12 * chance(float2(along / 14, across / 11), 2), behind = since - floor(since);
    const float strong = saturate(0.68 + 0.75 * chance(float2(along / 58, across / 47), 6));
    return strong * smoothstep(0, 0.16, behind) * (1 - smoothstep(0.24, 1, behind));
}

// How far something leans to the side, in metres for each metre of height, if it gives way as much as grass.
// ripples: 1 for grass, where waves of three metres run inside a gust; 0 for a tree, which rocks after it.
public float2 lean_at(Wind wind, float2 place, float clock, float ripples)
{
    const float gust = gust_at(wind, place, clock);
    const float2 beside = float2(-wind.way.y, wind.way.x);
    const float along = dot(place, wind.way) - 0.62 * GUST_SPEED * clock, across = dot(place, beside);
    const float wave = chance(float2(along / 3.1, across / 6.5), 3), aside = chance(float2(along / 5.3, across / 4.1), 4);
    const float rocks = sin(2.1 * clock + 40 * chance(place / 9, 5));
    const float with = 0.08 + 0.66 * gust + (ripples > 0 ? ripples * (0.09 + 0.26 * gust) * wave : (0.04 + 0.16 * gust) * rocks);
    return wind.strength * (with * wind.way + (0.05 + 0.14 * gust) * (ripples > 0 ? ripples * aside : 0.5 * rocks * aside) * beside);
}
// book-end: gust
