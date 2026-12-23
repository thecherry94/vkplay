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
// The slope of the water along x and z.
public float2 ring_slope(Rain r, float3 at)
{
    const float2 place = at.xz / WATER_SQUARE - 0.5;
    const int2 low = int2(floor(place));
    float2 slope = 0;
    for (uint i = 0; i < 4 * DROPS; ++i) {
        const int2 square = low + int2(i & 1, i >> 1 & 1);
        const uint which = i >> 2;
        const float3 own = rain_random(square, 5000 + which);
        const float turn = (r.mistake == kRingsStand ? 0 : r.clock) + own.x;
        const float age = frac(turn) / LIVES;                   // 0: it falls, 1: the ring is gone
        const float3 drop = rain_random(square, 6000 + 256 * which + (uint(floor(turn)) & 255));
        if (age >= 1 || drop.z >= r.amount) continue;
        const float2 middle = (float2(square) + drop.xy) * WATER_SQUARE;
        const float2 away = at.xz - middle;
        const float distance = max(length(away), 1e-4), behind = distance - age * LIVES * SPREADS;
        const float inside = 1 - behind * behind / (BAND * BAND);
        if (!(inside > 0)) continue;
        if (r.mistake != kRingsUnderRoofs && !open_to_sky(r, float3(middle.x, at.y, middle.y))) continue;
        slope += away / distance * (STEEP * inside * inside * (1 - age) * sin(2 * 3.14159265 / WAVE * behind));
    }
    return slope;
}

// The normal of a surface in the rain. footprint: metres of it that a pixel
// covers; waves finer than that must fade, as they would in a mip level. 0: a
// single point is meant, and whoever asks takes many of them.
public float3 ringed(Rain r, float3 n, float roughness, float3 at, float footprint)
{
    if (!(r.amount > 0) || roughness > kWaterRoughness || n.y < 0.8) return n;
    const float2 slope = seen_slope(r, at, footprint);
    if (all(slope == 0)) return n;
    return normalize(n / n.y - float3(slope.x, 0, slope.y));
}
public float2 seen_slope(Rain r, float3 at, float footprint)
{
    const float clear = 1 - smoothstep(WAVE / 6, WAVE / 2, footprint);
    return clear > 0 ? ring_slope(r, at) * clear : float2(0);
}
// book-end: rings

// What a pixel covers of a level surface at this place, seen from the camera:
// the mean of its width and of its depth, which grows the flatter one looks.
public float level_footprint(float3 from_camera, float pixel_angle)
{
    const float distance = length(from_camera);
    return distance * pixel_angle / sqrt(max(abs(from_camera.y) / distance, 0.02));
}
