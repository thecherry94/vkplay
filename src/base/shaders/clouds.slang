// Clouds as seen from where we stand, kept as a map of the upper half of the sky
// (base/clouds.h). For every direction it holds not a colour, but how much of
// each light comes from there: of the sun's and of the sky's above, how high the cloud is
// that one sees, and how much of what is behind it shows through. So a sun that turns red or a
// town that is switched on colours the clouds at once, although the map itself is
// made anew only every four seconds, some tiles per frame. (Gran Turismo 7, 2023.)
//   cs_lumps, cs_wisps   the two noises, once
//   cs_clouds            some tiles of the map
//   cs_shade             how much sun they leave to each place of the land
import cloud_light;
import cloud_map;
import cloud_shape;
import half_float;

static const float PI = 3.14159265358979, EARTH = 6360;
static const uint LUMPS_SIZE = 128, WISPS_SIZE = 64;
static const uint STEPS = 160;

// Must match CloudFrame in base/clouds.h.
struct CloudFrame {
    CloudField field;
    uint2* map;                  // of the size below, two halves in each number
    uint2* unused;
    float4 to_light;             // sun or moon; w: height of the eye, kilometres
    uint4 size;                  // of the map: width, height; number of the first piece, how many; a piece is a quarter of the tiles in a row
    uint4 more;                  // x: deliberate mistake; y: patience, for tests: so many times more steps, and shorter ones
    float4 land;                 // cs_shade: xy: the corner of its map, z: how wide a texel is, in kilometres
};
struct Push { CloudFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture3D<float4> lumps;
[[vk::binding(1, 0)]] Texture3D<float4> wisps;
[[vk::binding(2, 0)]] SamplerState around;
[[vk::binding(3, 0)]] [[vk::image_format("rgba8")]] RWTexture3D<float4> made;

// Deliberate mistakes: shadows lie straight below their clouds; steps through clear air are as short as in a cloud, so that they are used up before the ray is through; no cloud stands in the shadow of another one;
// heads eat a fixed share of `s`, however flat the dome is.
static const uint kShadeBelow = 542, kStepsRunOut = 750, kNoOthers = 751, kHeadsTooDeep = 753;

// ---- Noise ----------------------------------------------------------------------

uint3 mixed(uint3 v)             // Jarzynski and Olano 2020, "pcg3d"
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    return v;
}
float3 chance(int3 cell, int period) { return float3(mixed(uint3(((cell % period) + period) % period) + 137u * uint(period)) >> 8u) / 16777216.0; }

// Smooth hills and hollows, -1 to 1, that repeat after `period` cells (Perlin 2002).
float hills(float3 p, int period)
{
    const int3 low = int3(floor(p));
    const float3 part = p - float3(low), s = part * part * part * (part * (part * 6 - 15) + 10);
    float corner[8];
    for (uint i = 0; i < 8; ++i) {
        const int3 at = int3(i & 1, (i >> 1) & 1, i >> 2);
        corner[i] = dot(normalize(chance(low + at, period) * 2 - 1 + 1e-4), part - float3(at));
    }
    const float4 x = lerp(float4(corner[0], corner[2], corner[4], corner[6]), float4(corner[1], corner[3], corner[5], corner[7]), s.x);
    const float2 y = lerp(x.xz, x.yw, s.y);
    return lerp(y.x, y.y, s.z);
}

// Round heads packed side by side: 1 in the middle of each, 0 between them (Worley 1996).
float heads(float3 p, int period)
{
    const int3 cell = int3(floor(p));
    float nearest = 1;
    for (uint i = 0; i < 27; ++i) {
        const int3 at = cell + int3(i % 3, (i / 3) % 3, i / 9) - 1;
        const float3 off = float3(at) + chance(at, period) - p;
        nearest = min(nearest, dot(off, off));
    }
    return 1 - sqrt(nearest);
}
float many_heads(float3 at, int period) { return 0.625 * heads(at * period, period) + 0.25 * heads(at * period * 2, period * 2) + 0.125 * heads(at * period * 4, period * 4); }
// The same heads, but round like balls and not pointed like cones, with sharp creases between them.
float balls(float3 at, int period)
{
    const float d = 1 - heads(at * period, period);
    return saturate(1 - 1.25 * d * d);
}

// book-begin: lumps
// What large clouds are cut from. r: hills with heads on them, g: hills alone, for where there are clouds; b, a: domes of a kilometre and of half a kilometre.
// Domes are steeper at their sides and flatter on top than a ball that is cut off (the powers): without that every tower ends in a point.
[shader("compute")]
[numthreads(4, 4, 4)]
void cs_lumps(uint3 id : SV_DispatchThreadID)
{
    if (any(id >= LUMPS_SIZE)) return;
    const float3 at = (float3(id) + 0.5) / LUMPS_SIZE;
    float sum = 0, weight = 0.55;
    for (int period = 4; period <= 32; period *= 2) {
        sum += weight * hills(at * period, period);
        weight *= 0.5;
    }
    const float hill = saturate(0.5 + 0.75 * sum), round = many_heads(at, 6);
    made[id] = float4(saturate((hill - (round - 1)) / (2 - round)) * 0.55 + 0.45 * round, saturate(0.5 + 0.9 * sum), pow(balls(at, 6), 0.7), pow(balls(at, 13), 0.6));
}
// book-end: lumps

// What their outlines are made of. r, g, b: heads in three sizes, a: wisps.
[shader("compute")]
[numthreads(4, 4, 4)]
void cs_wisps(uint3 id : SV_DispatchThreadID)
{
    if (any(id >= WISPS_SIZE)) return;
    const float3 at = (float3(id) + 0.5) / WISPS_SIZE;
    float sum = 0, weight = 0.6;
    for (int period = 4; period <= 16; period *= 2) {
        sum += weight * hills(at * period, period);
        weight *= 0.55;
    }
    made[id] = float4(balls(at, 4), balls(at, 8), balls(at, 16), saturate(0.5 + 0.8 * sum));
}

// ---- Rays through the layer of clouds ---------------------------------------------

float height_after(float height, float up, float t)
{
    const float r = EARTH + height, q = height * (2 * EARTH + height) + t * t + 2 * r * up * t;
    return q / (EARTH + sqrt(EARTH * EARTH + q));
}
float way_up_to(float height, float up, float top)       // kilometres until a ray from `height` has reached `top`
{
    const float r = EARTH + height;
    return -r * up + sqrt(max(r * r * up * up + (top - height) * (2 * EARTH + top + height), 0));
}

// book-begin: march
// One walk through the layer. x: of the sun's light, y: of the light from above, z: how high in the layer the cloud is that one sees, 0 to 1,
// w: what shows through. Of the light from below nothing has to be said: whatever does not show through is lit from one of the two sides.
float4 look_through(CloudFrame* f, float3 d, float start)
{
    const CloudField field = f->field;
    const float eye = f->to_light.w, first = way_up_to(eye, d.y, field.layer.x - 0.06), last = min(way_up_to(eye, d.y, field.layer.x + field.layer.y), first + 40);
    const float cosine = dot(d, f->to_light.xyz), steep = steepness(f->to_light.y);
    const uint mistake = f->more.x, patience = 1 + min(f->more.y, 7);
    float2 light = 0;
    float through = 1, t = first + start * 0.03, high = 0, nearest = -10, passed = 0;       // passed: the height at which this ray came closest to a cloud
    for (uint i = 0; i < STEPS * patience && through > 0.01 && t < last; ++i) {
        const float height = height_after(eye, d.y, t);
        const float2 place = d.xz * t;
        const float cover = cloud_cover(lumps, around, field, place);
        Inside at = inside_at(lumps, around, field, place, height, cover);
        if (mistake == kHeadsTooDeep) at.slope = 10;
        // In clear air as far as the next cloud is away at least; in a cloud and at its edge steps of eight metres, further away as long as a texel is wide.
        const float least = max(0.008, 0.0025 * t) / patience;
        if (at.s > nearest) {
            nearest = at.s;
            passed = height;
        }
        if (at.s < 0) {
            t += clamp(mistake == kStepsRunOut ? 0 : to_the_next(at), least, 0.4);
            continue;
        }
        const float thick = cloud_at(wisps, around, field, place, height, at, 0), length = least * (1 + 2 * (1 - through));
        t += length;
        if (thick <= 0) continue;
        // A kilometre towards the light in six steps, the first of 15 metres, and as far the other way, where it is enough to know how thick the cloud is.
        const float before = cloud_towards<6, 4>(lumps, wisps, around, field, place, height, cover, f->to_light.xyz, 0.015), behind = cloud_towards<4, 0>(lumps, wisps, around, field, place, height, cover, -f->to_light.xyz, 0.08);
        const float2 others = mistake == kNoOthers ? float2(1, 0) : others_before(lumps, around, field, place, height, f->to_light.xyz);
        // Above and below nothing has to be read: how high the cloud reaches is known.
        const float over = max(at.top - at.up, 0) * lost_at(field, 0.5 * (at.top + at.up)), under = max(at.up, 0) * lost_at(field, 0.5 * at.up), above = share_from_above(over, under);
        const float kept = exp(-thick * length), here = through * (1 - kept);
        // The light of a step is that in its middle, not at its brighter end.
        light += here * float2(light_through(before + 0.5 * thick * length, behind, others, cosine, steep, field.offset.w), above);
        high += here * height;
        through *= kept;
    }
    // Beside a cloud the sky is as high as the cloud: so its edge moves with it.
    const float seen = 1 - through > 0.02 ? high / (1 - through) : passed;
    return float4(light, saturate((seen - field.layer.x) / field.layer.y), through);
}
// book-end: march

uint2 packed(float4 v)
{
    const float4 whole = round_to_half(v);
    const uint3 a = half_bits(whole.xyz), b = half_bits(whole.www);
    return uint2(a.x | (a.y << 16), a.z | (b.x << 16));
}

// Tiles of 8 x 8. A piece is every fourth tile of a row, and neighbours have their turn far apart in height, so that every
// frame has as much of the zenith as of the horizon and none takes longer.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_clouds(uint3 id : SV_GroupThreadID, uint3 group : SV_GroupID)
{
    CloudFrame* f = push.frame;
    const uint2 size = f->size.xy, tiles = size / 8;
    if (group.y >= f->size.w || group.x >= tiles.x / 4) return;
    const uint piece = group.y + f->size.z, column = 4 * group.x + (piece & 3);
    const uint2 tile = uint2(column, (piece / 4 + column * 29) % tiles.y), texel = tile * 8 + id.xy;
    const float3 d = cloud_map_direction((float2(texel) + 0.5) / float2(size));
    const float start = frac(52.9829189 * frac(dot(float2(texel), float2(0.06711056, 0.00583715))));     // Jimenez 2014: neighbours begin at different places
    f->map[texel.y * size.x + texel.x] = packed(d.y < 0.002 ? float4(0, 0, 0, 1) : look_through(f, d, start));
}

// book-begin: shade
// From each place of the land towards the sun, up to where the clouds begin, and then through their layer. What is left of the sun's light. A cloud lets so little through
// that a shadow is there or not; a texel is 64 metres wide, and that is also about how soft the edge of such a shadow is, for the sun is no point.
// Where the next cloud is far away the steps are long, and nobody asks for heads where there are none.
static const uint SHADE_STEPS = 16;
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shade(uint3 id : SV_DispatchThreadID)
{
    CloudFrame* f = push.frame;
    if (any(id.xy >= f->size.xy)) return;
    const CloudField field = f->field;
    const float3 way = normalize(float3(f->to_light.x, max(f->to_light.y, 0.05), f->to_light.z));
    const float2 from = f->land.xy + float2(id.xy) * f->land.z + (f->more.x == kShadeBelow ? float2(0) : way.xz * (field.layer.x / way.y));
    const float end = min(field.layer.y / way.y, 10), least = end / SHADE_STEPS;
    float depth = 0, t = 0;
    for (uint i = 0; i < SHADE_STEPS && depth < 5 && t < end; ++i) {
        const float3 p = float3(from.x, field.layer.x, from.y) + way * (t + 0.5 * least);
        const Inside at = inside_at(lumps, around, field, p.xz, p.y, cloud_cover(lumps, around, field, p.xz));
        if (at.s > -0.6 * least) depth += least * cloud_at(wisps, around, field, p.xz, p.y, at, least);
        t += max(least, to_the_next(at));
    }
    ((float*)f->map)[id.y * f->size.x + id.x] = exp(-depth);
}
// book-end: shade
