// How dense a plume of steam is, and where a line of sight crosses it. No rays
// and no random numbers: the same moment gives the same steam, on every GPU.
module steam_column;

// Must match PlumeData in base/steam.h.
public struct Plume {
    public float4 base;         // xyz: where it rises from, w: radius there
    public float4 shape;        // x: height, y: share of light lost per metre in the middle of the base,
                                // z: how far its billows have risen, in their own size; w: 1 = billows, 0 = a calm column
    public float4 more;         // xy: how far the wind has carried it at the top, in metres along x and z;
                                // z: most frames in the mean of its light; w: closer than so many metres it is thinner
};

static const float WIDENS = 2.0;        // the column's radius at the top: 1 + this times that at the base
static const float SWAYS = 1.0;         // how far its middle swings at the top, in radii of the base
public static const float BILLOW = 0.85;    // size of the largest billows, in radii of the base; kBillow in base/steam.cpp
static const float STRETCH = 1.7;       // and how much taller than wide they are, as they rise; kStretch
static const uint STEPS_PER_PART = 4;
public static const uint STEAM_PARTS = 4;   // of a line through a plume; the light is looked up once for each
static const float NOTHING = 1e-5;      // a step that hides less than this is not worth its noise

// book-begin: steam-noise
// Random numbers on the corners of a grid and a smooth passage in between.
// Whole numbers only until the last step, so that no GPU rounds another way.
// The three coordinates are stirred first, each by itself, and then put
// together: the eight corners of a cell share six such numbers. Upwards it
// repeats after 128 cells: a clock that runs for days must not lead to
// numbers so large that billows move in jerks.
uint2 stirred(int at, uint factor)
{
    const uint2 h = uint2(uint(at), uint(at) + 1) * factor;
    return h ^ (h >> 15);
}
float4 corners(uint2 x, uint y, uint2 z)
{
    uint4 h = (uint4(x.x, x.y, x.x, x.y) ^ y ^ uint4(z.x, z.x, z.y, z.y)) * 0x2c1b3c6du;
    h = (h ^ (h >> 13)) * 0x297a2d39u;
    return float4(h >> 8) * (1.0 / 16777216.0);
}
public float smooth_noise(float3 p)
{
    const float3 low = floor(p), part = p - low, w = part * part * (3 - 2 * part);
    const int3 c = int3(low);
    const uint2 x = stirred(c.x, 0x8da6b343u), z = stirred(c.z, 0xcb1ab31fu);
    const uint2 y = uint2(stirred(c.y & 127, 0xd8163841u).x, stirred((c.y + 1) & 127, 0xd8163841u).x);
    const float4 level = lerp(corners(x, y.x, z), corners(x, y.y, z), w.y);
    return lerp(lerp(level.x, level.y, w.x), lerp(level.z, level.w, w.x), w.z);
}
// book-end: steam-noise

// book-begin: steam-density
// A column that widens as it rises and dissolves towards the top. The wind
// leans it over, its middle sways, more the higher, and noise that rises
// with the clock tears it into billows, above into single wisps. All of that
// depends on where one is in the column, so the cheap parts come first: most
// steps end before the noise. step: metres that this place stands for.
public float steam_density(Plume p, float3 at, float step)
{
    const float3 d = at - p.base.xyz;
    const float radius = p.base.w, up = d.y / p.shape.x, billows = p.shape.w;
    if (!(up > 0 && up < 1)) return 0;
    const float size = BILLOW * radius, risen = d.y / (STRETCH * size) - p.shape.z;
    // Slower than the billows, or it would wag. 41 and 97 whole turns fit into
    // the 256 billows after which the clock starts again.
    const float turn = 2 * 3.14159265 / 256 * risen;
    const float2 swing = 0.6 * sin(41 * turn + float2(p.base.x, p.base.z + 2)) + 0.4 * sin(97 * turn + float2(p.base.z, p.base.x + 4));
    const float wide = 1 + WIDENS * up;
    const float2 off = (d.xz - p.more.xy * up - swing * (SWAYS * radius * up * billows)) / (radius * wide);
    const float inside = 1 - dot(off, off);
    if (!(inside > 0)) return 0;
    // A calm column gets thinner towards its side. One in billows keeps its strength nearly to the end, but there only the
    // densest billows are left: so its outline is torn, and no line.
    const float cover = smoothstep(0, 1, inside);
    const float column = p.shape.y * lerp(cover, smoothstep(0, 0.25, inside), billows) * smoothstep(0, 0.06, up) * (1 - up) / wide;
    if (column * step < NOTHING) return 0;
    const float2 around = (d.xz - p.more.xy * up) / size + p.base.xz + float2(11.3, 7.7);
    const float3 q = float3(around.x, risen, around.y);
    const float cloud = 0.6 * smooth_noise(q) + 0.4 * smooth_noise(3 * q + float3(5.2, 0, 3.1));
    const float hole = 0.32 + 0.2 * up + 0.3 * (1 - cover), torn = 1.6 * smoothstep(hole, hole + 0.35 - 0.1 * up, cloud);
    return column * lerp(1, torn, billows);
}
// book-end: steam-density

// The cone in which there can be steam, cut off at both ends, as wide as the
// column with all its swaying. Seen from its own middle, which the wind has
// leaned over; a straight line stays one.
public float steam_widest(Plume p, float up) { return p.base.w * (1 + (WIDENS + SWAYS * p.shape.w) * up); }
float3 upright(Plume p, float3 way) { return way - float3(p.more.x, 0, p.more.y) * (way.y / p.shape.x); }

// book-begin: steam-crossing
// The part of a line of sight inside that cone. x > y: none.
// |d + t * way| <= a + b * t is a quadratic inequality; a cone has a second half,
// upside down, which must not count.
public float2 steam_crossing(Plume p, float3 origin, float3 direction, float length)
{
    const float3 d = upright(p, origin - p.base.xyz), way = upright(p, direction);
    float2 part = float2(0, length);
    if (abs(way.y) > 1e-6) {
        const float2 ends = float2(-d.y, p.shape.x - d.y) / way.y;
        part = float2(max(part.x, min(ends.x, ends.y)), min(part.y, max(ends.x, ends.y)));
    } else if (d.y <= 0 || d.y >= p.shape.x) {
        return float2(1, 0);
    }
    const float opens = p.base.w * (WIDENS + SWAYS * p.shape.w) / p.shape.x;     // metres wider per metre up
    const float a = p.base.w + opens * d.y, b = opens * way.y;
    const float A = dot(way.xz, way.xz) - b * b, B = dot(d.xz, way.xz) - a * b, C = dot(d.xz, d.xz) - a * a;
    if (abs(A) < 1e-9) {
        // Along the cone's side: a straight inequality, 2 B t + C <= 0.
        if (abs(B) < 1e-9) return C <= 0 ? part : float2(1, 0);
        const float t = -0.5 * C / B;
        return B > 0 ? float2(part.x, min(part.y, t)) : float2(max(part.x, t), part.y);
    }
    const float inside = B * B - A * C;
    if (inside < 0) return A > 0 ? float2(1, 0) : part;
    const float root = sqrt(inside), t1 = min((-B - root) / A, (-B + root) / A), t2 = max((-B - root) / A, (-B + root) / A);
    if (A > 0) return float2(max(part.x, t1), min(part.y, t2));
    return b > 0 ? float2(max(part.x, t2), part.y) : float2(part.x, min(part.y, t1));
}
// book-end: steam-crossing

// One part of the way through a plume.
public struct SteamPart {
    public float depth;         // optical depth
    public float distance;      // where its steam lies on average
};
public SteamPart steam_part(Plume p, float3 origin, float3 way, float2 crossing, uint number)
{
    const float step = (crossing.y - crossing.x) / float(STEAM_PARTS * STEPS_PER_PART);
    float sum = 0, places = 0;
    for (uint i = 0; i < STEPS_PER_PART; ++i) {
        const float t = crossing.x + (float(number * STEPS_PER_PART + i) + 0.5) * step;
        const float density = steam_density(p, origin + t * way, step) * smoothstep(0, p.more.w, t);
        sum += density;
        places += density * t;
    }
    SteamPart part = {min(sum * step, 50), sum > 0 ? places / sum : crossing.x};
    return part;
}

// The cells in which its light is kept fill the same cone: narrow below, where
// the steam is dense, wide above. From 0 to 1 along each side, and back.
public float3 steam_place(Plume p, float3 share)
{
    const float2 side = (2 * share.xz - 1) * steam_widest(p, share.y) + p.more.xy * share.y;
    return p.base.xyz + float3(side.x, share.y * p.shape.x, side.y);
}
public float3 steam_share(Plume p, float3 at)
{
    const float3 d = upright(p, at - p.base.xyz);
    const float up = saturate(d.y / p.shape.x);
    const float2 side = 0.5 + 0.5 * d.xz / steam_widest(p, up);
    return float3(side.x, up, side.y);
}
