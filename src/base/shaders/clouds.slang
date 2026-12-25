// Clouds as seen from where we stand, kept as a map of the upper half of the sky
// (base/clouds.h). For every direction it holds not a colour, but how much of
// each light comes from there: of the sun's, of the sky's above, of what comes from below,
// and how much of what is behind shows through. So a sun that turns red or a
// town that is switched on colours the clouds at once, although the map itself is
// made anew only every four seconds, some tiles per frame. (Gran Turismo 7, 2023.)
//   cs_lumps, cs_wisps   the two noises, once
//   cs_clouds            some tiles of the map
//   cs_shade             how much sun they leave to each place of the land
import cloud_shape;
import half_float;

static const float PI = 3.14159265358979, EARTH = 6360;
static const uint LUMPS_SIZE = 128, WISPS_SIZE = 32;
static const uint STEPS = 200;
static const float WIDE_STEPS = 80, FINER = 5;
static const float A_CLOUD = 1.0;         // kilometres: thicker than that hardly one is, however long the step that meets it
static const float WANDER = 0.105;       // 3/4 (1 - 0.86): so much of what is lost on the way forward is really lost, since droplets send light ahead

// Must match CloudFrame in base/clouds.h.
struct CloudFrame {
    CloudField field;
    uint2* map;                  // of the size below, two halves in each number
    uint2* unused;
    float4 to_light;             // sun or moon; w: height of the eye, kilometres
    uint4 size;                  // of the map: width, height; number of the first piece, how many; a piece is a quarter of a row of tiles
    uint4 more;                  // cs_shade: x: deliberate mistake
    float4 land;                 // cs_shade: xy: the corner of its map, z: how wide a texel is, in kilometres
};
struct Push { CloudFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture3D<float4> lumps;
[[vk::binding(1, 0)]] Texture3D<float4> wisps;
[[vk::binding(2, 0)]] SamplerState around;
[[vk::binding(3, 0)]] [[vk::image_format("rgba8")]] RWTexture3D<float4> made;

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

// book-begin: lumps
// r: lumps of cloud, hills with round heads on them. g: hills alone, for where there are clouds.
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
    made[id] = float4(saturate((hill - (round - 1)) / (2 - round)) * 0.55 + 0.45 * round, saturate(0.5 + 0.9 * sum), round, 1);
}
// book-end: lumps

[shader("compute")]
[numthreads(4, 4, 4)]
void cs_wisps(uint3 id : SV_DispatchThreadID)
{
    if (any(id >= WISPS_SIZE)) return;
    made[id] = float4(many_heads((float3(id) + 0.5) / WISPS_SIZE, 3), 0, 0, 1);
}

// ---- Light ------------------------------------------------------------------------

float lobe(float g, float c) { return (1 - g * g) / (4 * PI * pow(max(1 + g * g - 2 * g * c, 1e-5), 1.5)); }

// book-begin: many-times
// Light in a cloud is scattered dozens of times. Some of it still remembers where it
// came from: straight light, light for which the cloud is half as thick and that spreads a
// little wider, and once more. (Wrenninge 2013, Hillaire 2016.) The rest has forgotten it
// and wanders. Of that there is the more, the closer the side the sun shines on is, compared
// with the way out on the other side. The numbers are fitted to light that wanders through layers of
// cloud by chance (tools/sky/cloud_light.py): 44 % off, the first kind alone more than 100.
// before, behind: how much cloud lies towards the sun and away from it. `steep`: the sine of
// the angle at which light falls onto the clouds. Whoever wanders takes the short way out, which is across a layer and
// not along the light: hence `steep` in the line.
float light_through(float before, float behind, float cosine, float steep)
{
    float sum = 0, thickness = 1, strength = 1, g = 0.86;
    for (uint i = 0; i < 3; ++i) {
        sum += strength * exp(-thickness * before) * lobe(g, cosine);
        thickness *= 0.5;
        strength *= 0.782;
        g *= 0.925;
    }
    const float whole = before + behind, line = (0.046 * steep * behind + 0.592) / (0.046 * steep * whole + 2 * 0.592);
    return sum + 3.027 * steep * line * (1 - exp(-0.134 * whole)) / (4 * PI);
}
// book-end: many-times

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

float3 tile_direction(uint2 texel, uint2 size)
{
    const float down = 0.5 * PI * (float(texel.y) + 0.5) / float(size.y), bearing = 2 * PI * ((float(texel.x) + 0.5) / float(size.x) - 0.5);
    return float3(sin(down) * sin(bearing), cos(down), -sin(down) * cos(bearing));
}

// How much cloud lies in one direction: looked for in `ALL` steps that double, the first one `first` long. The first
// `FINE` see the heads that shade each other, those up to `NEAR` lumps under the cover of the place they start from, and the
// rest the mean of what is there. All reads are under way at the same time (cloud_shape.slang).
float cloud_towards<let ALL : int, let FINE : int, let NEAR : int>(CloudField field, float2 place, float height, float cover, float3 way, float first)
{
    float depth = 0;
    [ForceUnroll]
    for (int k = 0; k < ALL; ++k) {
        const float step = first * float(1 << k), away = 1.5 * step - first;          // to the middle of this step
        const float3 p = float3(place.x, height, place.y) + way * away;
        if (k < FINE) depth += step * cloud_at(lumps, wisps, around, field, p.xz, p.y, cover);
        else if (k < NEAR) depth += step * cloud_rough(lumps, around, field, p.xz, p.y, cover, 0);
        else {
            // Half of it is what this one point says, half the mean around it. Points alone let rare rays through
            // between all clouds, and a low sun shows them as red specks; means alone shade everything alike.
            const float there = cloud_cover(lumps, around, field, p.xz);
            depth += 0.5 * min(step, A_CLOUD) * (cloud_rough(lumps, around, field, p.xz, p.y, there, 0) + cloud_far(field, p.y, there));
        }
    }
    return depth;
}

// book-begin: march
// One walk through the layer. x: of the sun's light, y: of the light from above,
// z: of that from below, w: what shows through.
float4 look_through(CloudFrame* f, float3 d, float start)
{
    const CloudField field = f->field;
    const float eye = f->to_light.w, first = way_up_to(eye, d.y, field.layer.x), last = min(way_up_to(eye, d.y, field.layer.x + field.layer.y), first + 40);
    const float wide = (last - first) / WIDE_STEPS, cosine = dot(d, f->to_light.xyz);
    // A closed cover is lit from above only, a single cloud from its sides as well.
    const float steep = max(lerp(1.0, abs(f->to_light.y), field.offset.w), 0.1);
    float3 light = 0;
    float through = 1, t = first + start * wide / FINER, length = wide;
    uint nothing = 0;                        // fine steps in a row that met no cloud
    // Wide steps through clear air. Whoever meets a cloud goes back and begins again with fine ones, so
    // that its edge is where it is, and not where a step happened to end.
    for (uint i = 0; i < STEPS && through > 0.004 && t < last; ++i) {
        const float height = height_after(eye, d.y, t);
        const float2 place = d.xz * t;
        const bool fine = length < wide;
        const float cover = cloud_cover(lumps, around, field, place);
        const float thick = fine ? cloud_at(lumps, wisps, around, field, place, height, cover) : cloud_rough(lumps, around, field, place, height, cover, 0.20);
        if (!fine) {
            if (thick > 0) {
                length = wide / FINER;
                t = max(t - wide + length, first);
                nothing = 0;
            } else t += wide;
            continue;
        }
        t += length;
        if (thick <= 0) {
            if (++nothing > uint(FINER)) length = wide;
            continue;
        }
        nothing = 0;
        // Ten kilometres towards the light, for in the evening one cloud stands in the shadow of another far away; two
        // the other way, where it is enough to know how far the way out is.
        const float before = cloud_towards<8, 3, 5>(field, place, height, cover, f->to_light.xyz, 0.04), behind = cloud_towards<4, 0, 2>(field, place, height, cover, -f->to_light.xyz, 0.15);
        const float over = cloud_towards<3, 1, 3>(field, place, height, cover, float3(0, 1, 0), 0.10), under = cloud_towards<3, 1, 3>(field, place, height, cover, float3(0, -1, 0), 0.10);
        const float kept = exp(-thick * length), here = through * (1 - kept);
        // The light of a step is that in its middle, not at its brighter end.
        light.x += here * light_through(before + 0.5 * thick * length, behind, cosine, steep);
        // Light from above and from below wanders in from both sides and shares the cloud between them (two-stream theory).
        light.yz += here * (0.5 + WANDER * float2(under, over)) / (1 + WANDER * (over + under));
        through *= kept;
    }
    return float4(light, through);
}
// book-end: march

uint2 packed(float4 v)
{
    const float4 whole = round_to_half(v);
    const uint3 a = half_bits(whole.xyz), b = half_bits(whole.www);
    return uint2(a.x | (a.y << 16), a.z | (b.x << 16));
}

// Tiles of 8 x 8. Neighbours in a row have their turn far apart in height, so that every
// frame has as much of the zenith as of the horizon and none takes longer.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_clouds(uint3 id : SV_GroupThreadID, uint3 group : SV_GroupID)
{
    CloudFrame* f = push.frame;
    const uint2 size = f->size.xy, tiles = size / 8;
    if (group.y >= f->size.w || group.x >= tiles.x / 4) return;
    const uint piece = group.y + f->size.z, column = group.x + (piece & 3) * (tiles.x / 4);
    const uint2 tile = uint2(column, (piece / 4 + column * 29) % tiles.y), texel = tile * 8 + id.xy;
    const float3 d = tile_direction(texel, size);
    const float start = frac(52.9829189 * frac(dot(float2(texel), float2(0.06711056, 0.00583715))));     // Jimenez 2014: neighbours begin at different places
    f->map[texel.y * size.x + texel.x] = packed(d.y < 0.002 ? float4(0, 0, 0, 1) : look_through(f, d, start));
}

// book-begin: shade
// From each place of the land towards the sun, up to where the clouds begin, and then in even steps through their layer. What is left of the sun's light. A cloud lets so little through
// that a shadow is there or not; a texel is 64 metres wide, and that is also about how soft the edge of such a shadow is, for the sun is no point.
// The heads of the clouds have to be asked for: without them two thirds of the land lay in shade instead of half. With 48 steps instead of 16 it is the same to a hundredth.
static const uint kShadeBelow = 542;     // deliberate mistake: shadows lie straight below their clouds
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
    const float step = min(field.layer.y / way.y, 10) / SHADE_STEPS;
    float depth = 0;
    for (uint i = 0; i < SHADE_STEPS && depth < 5; ++i) {
        const float3 p = float3(from.x, field.layer.x, from.y) + way * ((i + 0.5) * step);
        depth += step * cloud_at(lumps, wisps, around, field, p.xz, p.y, cloud_cover(lumps, around, field, p.xz));
    }
    ((float*)f->map)[id.y * f->size.x + id.x] = exp(-depth);
}
// book-end: shade
