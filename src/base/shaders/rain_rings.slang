// Rings that drops make on standing water: a change of its normal, for every
// surface function (model.slang for the rasterizer, path_surface.slang for
// rays), so that all renderers show the same rings.
module rain_rings;

import rain_data;

// In metres and seconds. Three drops fall into each square of the ground every
// second, at new places each time, and their rings live for a while. Half a
// square and the reach of a ring, LIVES * SPREADS + BAND, are together no more
// than one square: nobody but the four closest squares has to be asked.
static const float WATER_SQUARE = 0.42;
static const uint DROPS = 3;
static const float LIVES = 0.8, SPREADS = 0.22;
static const float WAVE = 0.034, BAND = 0.032;      // length of its waves; half the width of the ring
static const float STEEP = 0.16;                    // slope of a fresh ring's waves
public static const float kWaterRoughness = 0.1;    // smoother than this and level: water. kMirrorRoughness in mirrors.slang

static const uint kRingsStand = 204, kRingsUnderRoofs = 205;     // deliberate mistakes

// book-begin: rings
// The slope of the water along x and z at four places close to each other,
// all at one height: each drop is asked for once. False: no ring is there.
public bool ring_slopes(Rain r, float4 x, float4 z, float height, out float4 slope_x, out float4 slope_z)
{
    slope_x = slope_z = 0;
    const int2 low = int2(floor(float2(dot(x, 0.25), dot(z, 0.25)) / WATER_SQUARE - 0.5));
    bool any_ring = false;
    for (uint i = 0; i < 4 * DROPS; ++i) {
        const int2 square = low + int2(i & 1, i >> 1 & 1);
        const uint which = i >> 2;
        const float turn = (r.mistake == kRingsStand ? 0 : r.clock) + rain_random(square, 5000 + which).x;
        const float age = frac(turn) / LIVES;                   // 0: it falls, 1: the ring is gone
        if (age >= 1) continue;
        const float3 drop = rain_random(square, 6000 + 256 * which + (uint(floor(turn)) & 255));
        if (drop.z >= r.amount) continue;
        const float2 middle = (float2(square) + drop.xy) * WATER_SQUARE;
        const float4 away_x = x - middle.x, away_z = z - middle.y;
        const float4 distance = max(sqrt(away_x * away_x + away_z * away_z), 1e-4), behind = distance - age * LIVES * SPREADS;
        const float4 inside = max(1 - behind * behind / (BAND * BAND), 0);
        if (!any(inside > 0)) continue;
        if (r.mistake != kRingsUnderRoofs && !open_to_sky(r, float3(middle.x, height, middle.y))) continue;
        const float4 steep = STEEP * inside * inside * (1 - age) * sin(2 * 3.14159265 / WAVE * behind) / distance;
        slope_x += away_x * steep;
        slope_z += away_z * steep;
        any_ring = true;
    }
    return any_ring;
}
public float2 ring_slope(Rain r, float3 at)
{
    float4 x, z;
    ring_slopes(r, at.xxxx, at.zzzz, at.y, x, z);
    return float2(x.x, z.x);
}

// Waves finer than what a pixel covers must fade, as they would in a mip level.
public float seen_share(float footprint) { return 1 - smoothstep(WAVE / 6, WAVE / 2, footprint); }

// The normal of a surface in the rain. footprint: metres of it that a pixel
// covers. 0: a single point is meant, and whoever asks takes many of them.
public float3 ringed(Rain r, float3 n, float roughness, float3 at, float footprint)
{
    if (!(r.amount > 0) || roughness > kWaterRoughness || n.y < 0.8) return n;
    const float clear = seen_share(footprint);
    if (!(clear > 0)) return n;
    const float2 slope = ring_slope(r, at) * clear;
    return normalize(n / n.y - float3(slope.x, 0, slope.y));
}
// book-end: rings

// What a pixel covers of a level surface at this place, seen from the camera:
// the mean of its width and of its depth, which grows the flatter one looks.
public float level_footprint(float3 from_camera, float pixel_angle)
{
    const float distance = length(from_camera);
    return distance * pixel_angle / sqrt(max(abs(from_camera.y) / distance, 0.02));
}
