// How dense a plume of steam is, and where a line of sight crosses it. No rays
// and no random numbers: the same moment gives the same steam, on every GPU.
module steam_column;

// Must match PlumeData in base/steam.h.
public struct Plume {
    public float4 base;         // xyz: where it rises from, w: radius there
    public float4 shape;        // x: height, y: share of light lost per metre in the middle of the base,
                                // z: how far its billows have risen, in their own size; w: 1 = billows, 0 = a calm column
    public float4 memory;       // x: most frames in the mean of its light
};

static const float WIDENS = 2.0;        // the column's radius at the top: 1 + this times that at the base
static const float SWAYS = 1.2;         // how far its middle swings at the top, in radii of the base
static const float BILLOW = 1.1;        // size of the largest billows, in radii of the base
static const uint STEPS_PER_PART = 4;
public static const uint STEAM_PARTS = 4;   // of a line through a plume; the light is looked up once for each

// book-begin: steam-noise
// Random numbers on the corners of a grid and a smooth passage in between.
// Whole numbers only until the last step, so that no GPU rounds another way.
// Upwards it repeats after 128 cells: a clock that runs for days must not
// lead to numbers so large that billows move in jerks.
float corner(int3 at)
{
    uint h = uint(at.x) * 0x8da6b343u + uint(at.y & 127) * 0xd8163841u + uint(at.z) * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return float((h ^ (h >> 15)) >> 8) * (1.0 / 16777216.0);
}
float smooth_noise(float3 p)
{
    const float3 low = floor(p), part = p - low, w = part * part * (3 - 2 * part);
    const int3 c = int3(low);
    const float4 lower = float4(corner(c), corner(c + int3(1, 0, 0)), corner(c + int3(0, 0, 1)), corner(c + int3(1, 0, 1)));
    const float4 upper = float4(corner(c + int3(0, 1, 0)), corner(c + int3(1, 1, 0)), corner(c + int3(0, 1, 1)), corner(c + int3(1, 1, 1)));
    const float4 level = lerp(lower, upper, w.y);
    return lerp(lerp(level.x, level.y, w.x), lerp(level.z, level.w, w.x), w.z);
}
// book-end: steam-noise

// book-begin: steam-density
// A column that widens as it rises and dissolves towards the top. Its middle
// sways, more the higher, and noise that rises with the clock tears it into
// billows.
public float steam_density(Plume p, float3 at)
{
    const float3 d = at - p.base.xyz;
    const float radius = p.base.w, up = d.y / p.shape.x, billows = p.shape.w;
    if (!(up > 0 && up < 1)) return 0;
    const float size = BILLOW * radius, risen = d.y / size - p.shape.z;
    // Half as fast as the billows themselves, or it would wag.
    const float2 swing = float2(smooth_noise(float3(0.5, 0.5 * risen, p.base.x + 40.5)), smooth_noise(float3(20.5, 0.5 * risen, p.base.z + 40.5))) * 2 - 1;
    const float wide = 1 + WIDENS * up;
    const float2 off = (d.xz - swing * (SWAYS * radius * up * billows)) / (radius * wide);
    const float edge = 1 - dot(off, off);
    if (!(edge > 0)) return 0;
    const float column = edge * edge * smoothstep(0, 0.1, up) * (1 - up) / wide;
    const float3 q = float3(d.x / size + p.base.x + 11.3, risen, d.z / size + p.base.z + 7.7);
    const float torn = 2 * smoothstep(0.25, 0.75, 0.65 * smooth_noise(q) + 0.35 * smooth_noise(2 * q + float3(5.2, 0, 3.1)));
    return p.shape.y * column * lerp(1, torn, billows);
}
// book-end: steam-density

// book-begin: steam-crossing
// The part of a line of sight in which there can be steam: inside a cone cut
// off at both ends, as wide as the column with all its swaying. x > y: none.
// |d + t * way| <= a + b * t is a quadratic inequality; a cone has a second half,
// upside down, which must not count.
public float2 steam_crossing(Plume p, float3 origin, float3 way, float length)
{
    const float3 d = origin - p.base.xyz;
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
        const float density = steam_density(p, origin + t * way);
        sum += density;
        places += density * t;
    }
    SteamPart part = {min(sum * step, 50), sum > 0 ? places / sum : crossing.x};
    return part;
}

// The cells in which its light is kept fill the same cone: narrow below, where
// the steam is dense, wide above. From 0 to 1 along each side, and back.
public float steam_widest(Plume p, float up) { return p.base.w * (1 + (WIDENS + SWAYS * p.shape.w) * up); }
public float3 steam_place(Plume p, float3 share)
{
    const float2 side = (2 * share.xz - 1) * steam_widest(p, share.y);
    return p.base.xyz + float3(side.x, share.y * p.shape.x, side.y);
}
public float3 steam_share(Plume p, float3 at)
{
    const float3 d = at - p.base.xyz;
    const float up = saturate(d.y / p.shape.x);
    const float2 side = 0.5 + 0.5 * d.xz / steam_widest(p, up);
    return float3(side.x, up, side.y);
}
