// Light from infinitely far away (a photograph or the computed sky), without
// the scene's sun, and choosing directions by how much light comes from
// them. base/environment.h builds the tables and defines the mapping: the
// image's centre is -Z, its top +Y, its right quarter +X.
//
// No loops. Every number read or passed in is clamped as an integer before
// it is used as an index, so no input, NaN included, reads outside the
// tables. src/base/tests/environment_mirror.h is this file in C++, line by
// line: change both together.
module environment;
import sky_seen;
import space_eyes;

public struct EnvironmentRef {
    public float4* texels;    // rgb: light; w: chance per solid angle
    public float2* rows;      // alias table over rows, then the edges of the rows
    public float2* columns;   // one alias table per row
    public uint4 size;        // width, height of the picture; of the grid of cells one chooses from. All 0: no environment, black
    public float4 params;     // x: all light, summed over the sphere; y: the brightest texel; z: 1: an eye sees the sun's disc;
                              // then y is 1 / the share of the sun that clouds leave, and texels.w that share in each direction;
                              // w: below 0: space, and the angle that a pixel covers (space_eyes.slang); 1 or 2: behind the edges of the rows lie two addresses, and at this one of them stands how to see the clouds pixel by pixel (day_sky.h)
};

public struct EnvironmentSample {
    public float3 direction;
    public float3 light;
    public float pdf;         // per solid angle; 0 only if there is no environment
};

static const float PI = 3.14159265358979;
static const float BELOW_ONE = 0.99999994;   // the largest float below 1

// x clamped to 0 .. BELOW_ONE; NaN becomes 0. Decided on the bits, because
// compilers may assume that comparisons never see NaN.
float unit(float x)
{
    const uint bits = asuint(x);
    if (bits < 0x3f800000) return x;               // 0 <= x < 1
    return bits <= 0x7f800000 ? BELOW_ONE : 0;     // 1 .. infinity; else negative or NaN
}

// Where in the image a direction lies, each from 0 to 1. The direction need
// not have length 1.
float2 image_position(float3 d)
{
    const float around = length(d.xz);
    const float bearing = around > 0 ? atan2(d.x, -d.z) : 0;   // straight up and down have none
    return float2(unit(0.5 + bearing / (2 * PI)), unit(atan2(around, d.y) / PI));
}

// book-begin: light
// Linear interpolation between the four nearest texel centres. Columns go
// round; the outermost rows are repeated.
public float3 environment_light(EnvironmentRef e, float3 direction)
{
    if (any(e.size.xy == 0)) return 0;
    const uint width = e.size.x, height = e.size.y;
    const float2 at = image_position(direction) * float2(e.size.xy) - 0.5;
    const float2 low = floor(at), part = at - low;
    const uint x0 = low.x < 0 ? width - 1 : min(uint(low.x), width - 1);
    const uint x1 = x0 + 1 < width ? x0 + 1 : 0;
    const uint y0 = low.y < 0 ? 0 : min(uint(low.y), height - 1);
    const uint y1 = low.y < 0 ? 0 : min(y0 + 1, height - 1);
    const float3 top = lerp(e.texels[y0 * width + x0].rgb, e.texels[y0 * width + x1].rgb, part.x);
    const float3 bottom = lerp(e.texels[y1 * width + x0].rgb, e.texels[y1 * width + x1].rgb, part.x);
    return lerp(top, bottom, part.y);
}
// book-end: light

// book-begin: seen
// What an eye sees that looks straight at the sky. The picture above is meant for light: a texel of it is as wide as three pixels. Clouds have a finer map of their
// own, so eyes ask that one. a: how much shows of what stands behind the clouds.
public float4 environment_seen(EnvironmentRef e, float3 ray)
{
    if (e.params.w > 0 && ray.y > 0) {
        DayFrame** frames = (DayFrame**)(e.rows + 2 * e.size.w + 1);
        DayFrame* f = frames[uint(e.params.w) - 1];
        if (f->work.z != kPaintedForEyes) return sky_for_eyes(f, normalize(ray));
    }
    if (e.params.w < 0) {               // space: its own address stands where a sky has those of its frames
        SpaceEyes* s = *(SpaceEyes**)(e.rows + 2 * e.size.w + 1);
        return float4(space_for_eyes(s, normalize(ray), -e.params.w), 1);
    }
    const float3 light = environment_light(e, ray);
    if (e.params.z == 0 || any(e.size.xy == 0)) return float4(light, 0);
    const float2 at = image_position(ray) * float2(e.size.xy);
    return float4(light, e.texels[min(uint(at.y), e.size.y - 1) * e.size.x + min(uint(at.x), e.size.x - 1)].w);
}
// book-end: seen

// book-begin: sample
// Chooses one of `count` slots of an alias table. u goes in evenly spread
// over 0..1 and comes out so again, to be used for the next decision.
uint alias_choose(float2* table, uint first, uint count, inout float u)
{
    const float scaled = unit(u) * float(count);
    const uint slot = min(uint(scaled), count - 1);
    const float part = min(scaled - float(slot), BELOW_ONE);
    const float2 entry = table[first + slot];
    if (part < entry.x) {
        u = part / entry.x;
        return slot;
    }
    u = (part - entry.x) / (1 - entry.x);
    return min(uint(entry.y), count - 1);
}

// Where the chances of the cells begin: with a cell for every texel they are
// in the texels, otherwise behind them.
uint first_chance(EnvironmentRef e) { return e.size.z == e.size.x ? 0 : e.size.x * e.size.y; }

// Directions come out as often as light comes from them; u is a pair of
// random numbers in [0, 1). Within a cell all directions are equally likely,
// so the density is one number per cell and nothing is divided by a sine,
// not even at the poles.
public EnvironmentSample environment_sample(EnvironmentRef e, float2 u)
{
    EnvironmentSample s = {float3(0, 1, 0), float3(0), 0};
    if (any(e.size.xy == 0)) return s;
    const uint width = e.size.z, height = e.size.w;
    const uint row = alias_choose(e.rows, 0, height, u.y);
    const uint column = alias_choose(e.columns, row * width, width, u.x);

    // Evenly spread over a ring of the sphere = evenly spread in height.
    // Going through sin^2 and cos^2 of the half angle keeps all digits at
    // both poles, where 1 - y^2 would lose them.
    const float2 half_angle = lerp(e.rows[height + row], e.rows[height + row + 1], unit(u.y));
    const float around = 2 * sqrt(half_angle.x * half_angle.y);
    const float bearing = 2 * PI * ((float(column) + unit(u.x)) / float(width) - 0.5);
    s.direction = float3(around * sin(bearing), half_angle.y - half_angle.x, -around * cos(bearing));
    s.pdf = e.texels[first_chance(e) + row * width + column].w;
    s.light = environment_light(e, s.direction);
    return s;
}
// book-end: sample

// The chance, per solid angle, that environment_sample returns this direction.
public float environment_pdf(EnvironmentRef e, float3 direction)
{
    if (any(e.size.xy == 0)) return 0;
    const float2 at = image_position(direction) * float2(e.size.zw);
    const uint x = min(uint(at.x), e.size.z - 1), y = min(uint(at.y), e.size.w - 1);
    return e.texels[first_chance(e) + y * e.size.z + x].w;
}

// book-begin: disc
// The sun itself, for eyes that look at it, straight or in the picture's
// place behind everything. It is not in the picture: every surface sends its
// own ray to the sun. `ray` need not have length 1; to_sun.w is the tangent
// of the sun's radius. A disc is darker at its edge, by 60 % (limb darkening).
// What 16 bits cannot hold is cut off; a lens overflows long before. behind: how much shows of what is behind the clouds (environment_seen).
public float3 sun_disc(EnvironmentRef e, float3 ray, float4 to_sun, float3 sun_light, float behind)
{
    if (e.params.z == 0 || !(to_sun.w > 0) || ray.y < 0) return 0;
    const float3 d = normalize(ray);
    const float ahead = dot(d, to_sun.xyz), aside = length(d - ahead * to_sun.xyz) / to_sun.w;
    if (ahead <= 0 || aside >= 1.1) return 0;
    const float edge = 1 - smoothstep(0.9, 1.1, aside), depth = sqrt(max(1 - aside * aside, 0));
    // sun_light is what clouds leave of the sun as a whole. Seen is what they leave in this direction.
    const float shows = behind * e.params.y;
    return min(sun_light * (shows * (0.4 + 0.6 * depth) / 0.8 * edge / (PI * to_sun.w * to_sun.w)), 30000);
}
// book-end: disc
