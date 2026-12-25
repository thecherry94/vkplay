// Rings that drops make on standing water: a change of its normal, for every
// surface function (model.slang for the rasterizer, path_surface.slang for
// rays), so that all renderers show the same rings.
module rain_rings;

import rain_data;

// In metres and seconds. Three drops fall into each square of the ground every
// second, at new places each time, and their rings live for a while. Half a
// square and the reach of a ring, LIVES * SPREADS + BAND, are together no more
// than one square: nobody but the four closest squares has to be asked.
public static const float WATER_SQUARE = 0.42;
public static const uint DROPS = 3;
static const float LIVES = 0.8, SPREADS = 0.22;
static const float WAVE = 0.034, BAND = 0.032;      // length of its waves; half the width of the ring
static const float STEEP = 0.07;                    // slope of a fresh ring's waves: twice that, and they are bright wires
public static const float kWaterRoughness = 0.1;    // smoother than this and level: water. kMirrorRoughness in mirrors.slang

static const uint kRingsStand = 204, kRingsUnderRoofs = 205, kRingsOfOwnSquare = 209;      // deliberate mistakes

// book-begin: rings
// One of the drops of a square, and how old its ring is. False: it has none now.
struct Ring {
    float2 middle;
    float age;                  // 0: the drop falls in, 1: the ring is gone
};
bool ring_of(Rain r, int2 square, uint which, out Ring ring)
{
    ring = {};
    const float turn = (r.mistake == kRingsStand ? 0 : r.clock) + rain_random(square, 5000 + which).x;
    ring.age = frac(turn) / LIVES;
    if (ring.age >= 1) return false;
    const float3 drop = rain_random(square, 6000 + 256 * which + (uint(floor(turn)) & 255));
    ring.middle = (float2(square) + drop.xy) * WATER_SQUARE;
    return drop.z < r.amount;
}
// The same drop for whoever draws its splash: where it has fallen, how many
// seconds ago, and a number of its own up to 255.
public bool drop_landed(Rain r, int2 square, uint which, out float2 middle, out float seconds, out uint own)
{
    Ring ring;
    const bool there = ring_of(r, square, which, ring);
    middle = ring.middle;
    seconds = ring.age * LIVES;
    own = uint(int(floor(ring.middle.x * 977) + floor(ring.middle.y * 1409))) & 255;
    return there;
}
bool falls_there(Rain r, Ring ring, float height) { return r.mistake == kRingsUnderRoofs || open_to_sky(r, float3(ring.middle.x, height, ring.middle.y)); }

// The slope of the water along x and z at four places close to each other.
struct Slopes {
    float4 x, z;
    // False: the ring does not reach them.
    [mutating] bool add(Ring ring, float4 at_x, float4 at_z)
    {
        const float4 away_x = at_x - ring.middle.x, away_z = at_z - ring.middle.y;
        const float4 distance = max(sqrt(away_x * away_x + away_z * away_z), 1e-4), behind = distance - ring.age * LIVES * SPREADS;
        const float4 inside = max(1 - behind * behind / (BAND * BAND), 0);
        if (!any(inside > 0)) return false;
        const float4 steep = STEEP * inside * inside * (1 - ring.age) * sin(2 * 3.14159265 / WAVE * behind) / distance;
        x += away_x * steep;
        z += away_z * steep;
        return true;
    }
};
public float2 ring_slope(Rain r, float3 at)
{
    const int2 low = int2(floor(at.xz / WATER_SQUARE - 0.5));
    Slopes slopes = {};
    for (uint i = 0; i < 4 * DROPS; ++i) {
        Ring ring;
        if (!ring_of(r, low + int2(i & 1, i >> 1 & 1), i >> 2, ring)) continue;
        Slopes more = slopes;
        if (more.add(ring, at.xxxx, at.zzzz) && falls_there(r, ring, at.y)) slopes = more;
    }
    return float2(slopes.x.x, slopes.z.x);
}

// The same for many places close to each other: first which drops have a ring
// that touches the rectangle in which they lie, one bit for each; then only
// those are asked. 4 x 4 squares are more than such a rectangle can reach while
// its rings are coarse enough to be seen.
public uint2 rings_near(Rain r, float2 low, float2 high, float height, out int2 first)
{
    const float reach = r.mistake == kRingsOfOwnSquare ? 0 : LIVES * SPREADS + BAND;
    first = int2(floor((low - reach) / WATER_SQUARE));
    const int2 count = min(int2(floor((high + reach) / WATER_SQUARE)) - first + 1, 4);
    const float2 middle = (low + high) / 2, half = (high - low) / 2;
    uint2 near_by = 0;
    for (int z = 0; z < count.y; ++z) {
        for (int x = 0; x < count.x; ++x) {
            for (uint which = 0; which < DROPS; ++which) {
                Ring ring;
                if (!ring_of(r, first + int2(x, z), which, ring)) continue;
                const float2 away = abs(ring.middle - middle);
                const float radius = ring.age * LIVES * SPREADS;
                if (length(max(away - half, 0)) >= radius + BAND || length(away + half) <= radius - BAND || !falls_there(r, ring, height)) continue;
                near_by[z >> 1] |= 1u << (((z & 1) * 4 + x) * DROPS + which);
            }
        }
    }
    return near_by;
}
public bool slopes_of(Rain r, int2 first, uint2 near_by, float4 x, float4 z, out float4 slope_x, out float4 slope_z)
{
    Slopes slopes = {};
    bool any_ring = false;
    for (uint i = 0; i < 2; ++i) {
        uint left = near_by[i];
        for (uint k = 0; k < 8 * DROPS && left != 0; ++k) {
            const uint bit = firstbitlow(left);
            left &= left - 1;
            const uint number = bit / DROPS;
            Ring ring;
            if (ring_of(r, first + int2(number & 3, 2 * i + (number >> 2)), bit % DROPS, ring) && slopes.add(ring, x, z)) any_ring = true;
        }
    }
    slope_x = slopes.x;
    slope_z = slopes.z;
    return any_ring;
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
