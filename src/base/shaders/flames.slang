// Flames: how hot and how bright a wood fire is at a place, and what a line of sight
// through it collects (base/particles.h). Like steam they need no memory and no random
// numbers: the same moment gives the same fire.
module flames;

import sparks;
import steam_column;        // smooth_noise

// Must match FlameBed in base/particles.h. A ring on which something burns; with radius 0 a heap.
public struct FlameBed {
    public float4 middle;       // w: radius of the ring
    public float4 shape;        // x: width of the ring, y: height of its flames, z: how far they lean outwards at the top; metres. w: a number of its own
};

// Deliberate mistakes (--set break=N).
static const uint kFireStands = 423, kFireThroughWalls = 424, kFireNotFilmed = 433;

public static const uint STEPS = 24;       // along a line of sight
static const float RISES = 1.5;         // metres per second
static const float PUSHED = 0.085;      // metres that the turning air pushes a flame aside, at most, along each axis

float finer_noise(float3 p) { return 0.6 * smooth_noise(p) + 0.28 * smooth_noise(2 * p + float3(5.1, 0, 3.3)) + 0.12 * smooth_noise(4 * p + float3(9.7, 0, 1.9)); }

// Wood does not burn evenly. Along the ring there are places with high flames, with low ones and
// with none, and that changes within a second or two. d: from the middle. flame_burns in particles.cpp does the same.
public float flame_burns(FlameBed bed, float2 d, float seconds)
{
    return saturate(1.9 * smooth_noise(float3(d.x * 6 + bed.shape.w, seconds * 0.8, d.y * 6 + 2 * bed.shape.w)) - 0.3);
}

// book-begin: flame-heat
// 0: no flame, 1: its hottest. up: how far up in its flame the place is, 0 to 1. Most places on a line of
// sight are beside the flames, so whatever settles that comes first and the fine noise last.
float flame_heat(FlameBed bed, float3 p, float seconds, float strength, out float up)
{
    const float3 d = p - bed.middle.xyz;
    const float own = bed.shape.w, most = bed.shape.y * strength * 1.3;
    up = 1;
    if (!(d.y > 0 && d.y < most) || abs(length(d.xz) - bed.middle.w) > bed.shape.x + abs(bed.shape.z) + 1.42 * PUSHED) return 0;
    const float burns = flame_burns(bed, d.xz, seconds);
    const float height = most * (0.27 + 0.73 * burns);
    if (!(d.y < height && burns > 0)) return 0;
    up = d.y / height;
    const float wide = bed.shape.x * (1 - 0.55 * up), ring = bed.middle.w + bed.shape.z * up * up, pushed = 2 * PUSHED * smoothstep(0, 0.2, d.y);
    const float rough = saturate(0.2 + 1.6 * up), rest = 1 - 0.95 * up - 0.9 * pow2(1 - burns);
    const float closest = max(abs(length(d.xz) - ring) - 0.72 * pushed, 0);
    if (rest - pow2(closest / wide) + 1.1 * rough <= 0) return 0;

    // The gas rises, and is pushed aside on its way, the more the higher. The pushes rise with it.
    const float rising = d.y * 6 - 6 * RISES * seconds;
    const float2 push = float2(smooth_noise(float3(d.x * 6 + own, rising, d.z * 6)), smooth_noise(float3(d.x * 6 + 31, rising, d.z * 6 + own))) - 0.5;
    const float2 at = d.xz + push * pushed;
    const float calm = rest - pow2((length(at) - ring) / wide);
    if (calm + 1.1 * rough <= 0) return 0;

    const float torn = finer_noise(float3(at.x * 15 + own, d.y * 7 - 7 * RISES * seconds, at.y * 15)) - 0.5;
    return saturate(calm + 2.2 * torn * rough) * saturate(6 * (1 - up)) * saturate(d.y / 0.03);
}
// book-end: flame-heat

float pow2(float x) { return x * x; }

// book-begin: flame-light
// Light that a metre of flame sends out: yellow where it is hot, near the wood, red at the thin tips.
float3 flame_light(float heat, float up)
{
    const float3 color = glow_of(1450 + 750 * heat * (1 - 0.6 * up));
    return color / color.r * (12 * heat * heat * (1.6 - up));
}
// book-end: flame-light

// The part of a line of sight in which there may be flames: inside a cylinder. x > y: none.
float2 through_cylinder(float3 from, float3 way, float radius, float low, float high)
{
    float2 part = float2(0, 1e9);
    if (abs(way.y) > 1e-6) {
        const float2 ends = (float2(low, high) - from.y) / way.y;
        part = float2(max(part.x, min(ends.x, ends.y)), max(ends.x, ends.y));
    } else if (from.y < low || from.y > high) return float2(1, 0);
    const float A = dot(way.xz, way.xz), B = dot(from.xz, way.xz), C = dot(from.xz, from.xz) - radius * radius;
    if (A < 1e-9) return C < 0 ? part : float2(1, 0);
    const float inside = B * B - A * C;
    if (inside < 0) return float2(1, 0);
    const float root = sqrt(inside);
    return float2(max(part.x, (-B - root) / A), min(part.y, (-B + root) / A));
}

// How far a bed of flames can reach from its middle, to the side and up.
public float flames_reach(FlameBed bed) { return bed.middle.w + bed.shape.x + max(bed.shape.z, 0) + 1.42 * PUSHED; }
public static const float FLAMES_HIGH = 1.9;    // times shape.y: 1.3 where it burns best, and the strongest fire is 1.43 times as high as an average one

// book-begin: flames-shown
// What the picture shows of light that a flame sends out. rgb: added to the picture, a: how much of what is behind is hidden.
// Each colour comes close to a brightness of its own and no further, as each layer of a film does: so what is red when dim is
// yellow when bright. Our tone mapper bleaches a bright colour evenly, and that would be pink. And what glows with soot is not
// clear: the more light a flame sends out, the less one sees through it. exposure: what the picture will be multiplied by.
static const float3 BRIGHTEST = float3(1.9, 1.42, 0.13);
public float4 flame_shown(float3 light, float exposure, uint mistake)
{
    if (mistake == kFireNotFilmed) return float4(light, 0);
    return float4(BRIGHTEST * (1 - exp(-light * exposure / BRIGHTEST)) / exposure, 1 - exp(-1.1 * light.r));
}
// book-end: flames-shown

// Whether a line of sight comes to a place where flames can be, before it ends.
public bool flames_ahead(FlameBed bed, float3 from, float3 way, float ends)
{
    const float2 part = through_cylinder(from - bed.middle.xyz, way, flames_reach(bed), 0, FLAMES_HIGH * bed.shape.y);
    return max(part.x, 0) < min(part.y, ends);
}

// book-begin: flames-along
// What a line of sight collects. ends: how far one sees along it, for four places around the pixel, and
// how much each counts. Where a flame meets something solid, it fades over its last 3 cm.
// steps, offset: so many places are asked, each so far into its step, 0 to 1.
public float3 flames_along(FlameBed bed, float3 from, float3 way, float begins, float4 ends, float4 shares, float seconds, float strength, uint mistake, uint steps = STEPS, float offset = 0.5)
{
    if (mistake == kFireStands) seconds = 0;
    if (mistake == kFireThroughWalls) ends = 1e9;
    const float3 d = from - bed.middle.xyz;
    const float2 part = through_cylinder(d, way, flames_reach(bed), 0, FLAMES_HIGH * bed.shape.y);
    const float first = max(part.x, begins), last = min(part.y, max(max(ends.x, ends.y), max(ends.z, ends.w)));
    if (!(first < last)) return 0;
    // Nothing burns in the middle of a ring.
    float2 hole = through_cylinder(d, way, max(bed.middle.w - bed.shape.x - 1.42 * PUSHED, 0), -1, 100);
    hole = clamp(hole, first, last);
    const float left_out = max(hole.y - hole.x, 0), step = (last - first - left_out) / float(steps);
    float3 light = 0;
    for (uint i = 0; i < steps; ++i) {
        float t = first + (float(i) + offset) * step;
        if (left_out > 0 && t > hole.x) t += left_out;
        float up;
        const float heat = flame_heat(bed, from + t * way, seconds, strength, up);
        if (heat > 0) light += flame_light(heat, up) * (step * dot(shares, saturate((ends - t) / 0.03)));
    }
    return light;
}
// book-end: flames-along
