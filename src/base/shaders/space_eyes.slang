// Space as eyes see it, for each pixel of the sky: nebulae from a fine map, and a planet with its air and its ring worked out on the spot. Light comes from a coarse picture of the same
// (base/space_sky.cpp), whose continents and clouds are these: both ask the same noise.
module space_eyes;

// Must match SpaceEyes in base/space_sky.h.
public struct SpaceEyes {
    public float4 to_sun;           // w: strength
    public float4 to_planet;        // w: sine of half its width; 0: there is none
    public float4 ring;             // xyz: its axis, w: strength; 0: no ring
    public uint4 size;              // x: texels to a side of the map of nebulae, which follows: the ball of all directions folded into a square, 11, 11 and 10 bits a texel
};
static const float PI = 3.14159265358979;

float chance(int3 p)
{
    uint h = uint(p.x) * 0x9E3779B1u ^ uint(p.y) * 0x85EBCA77u ^ uint(p.z) * 0xC2B2AE3Du;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h = (h ^ (h >> 12)) * 0x297A2D39u;
    return float((h ^ (h >> 15)) >> 8) / 16777216.0;
}
float noise(float3 p)
{
    const float3 low = floor(p), part = p - low, s = part * part * (3 - 2 * part);
    const int3 c = int3(low);
    const float4 a = float4(chance(c), chance(c + int3(1, 0, 0)), chance(c + int3(0, 1, 0)), chance(c + int3(1, 1, 0)));
    const float4 b = float4(chance(c + int3(0, 0, 1)), chance(c + int3(1, 0, 1)), chance(c + int3(0, 1, 1)), chance(c + int3(1, 1, 1)));
    const float4 m = lerp(a, b, s.z);
    const float2 n = lerp(m.xy, m.zw, s.y);
    return lerp(n.x, n.y, s.x);
}
// `sum` is made of the first `same` layers as space_sky.cpp has them, so large things lie in the same places; the finer ones only here. footprint: what a pixel covers, in units of p; layers finer than that are left out.
float layers(float3 p, int same, int count, float footprint)
{
    float sum = 0, weight = 0.5, all = 0;
    for (int i = 0; i < count; ++i) {
        const float seen = i < same ? saturate(2 - 2.5 * footprint) : saturate(1.5 - 2.5 * footprint);
        sum += weight * lerp(0.5, noise(p), seen);
        if (i < same) all += weight;
        weight *= 0.5;
        p = p * 2.03 + 11.7;
        footprint *= 2.03;
    }
    return sum / all - (count > same ? 0.5 * (1 - exp2(-float(count)) - all) / all : 0);
}

// ---- The ground -----------------------------------------------------------------------
struct Ground {
    float3 colour;
    float high, sea;
};
Ground ground_at(float3 place, float footprint)
{
    Ground g;
    const float high = layers(place * 2.1 + 40, 6, 11, 2.1 * footprint), dry = layers(place * 3.3 - 17, 4, 7, 3.3 * footprint);
    g.high = max(high, 0.52);
    g.sea = smoothstep(0.523, 0.517, high);
    const float3 water = lerp(float3(0.010, 0.030, 0.068), float3(0.020, 0.080, 0.100), smoothstep(0.47, 0.52, high));
    float3 land = lerp(float3(0.045, 0.070, 0.028), float3(0.30, 0.20, 0.115), smoothstep(0.42, 0.60, dry));
    land = lerp(land, float3(0.19, 0.155, 0.13), smoothstep(0.60, 0.72, high));             // bare rock,
    land = lerp(land, float3(0.75, 0.78, 0.82), smoothstep(0.74, 0.78, high + 0.35 * pow(abs(place.y), 4)));      // snow, and more of it towards the poles
    g.colour = lerp(land, water, g.sea);
    return g;
}
float cloud_at(float3 place, float footprint)
{
    const float3 stirred = place + 0.22 * float3(noise(place * 4), noise(place * 4 + 50), noise(place * 4 + 90));
    return smoothstep(0.50, 0.66, layers(stirred * float3(3.2, 7.0, 3.2), 6, 10, 5 * footprint));
}

// ---- Air ------------------------------------------------------------------------------
static const float THIN = 0.012;                // height, in radii of the planet, in which air loses two thirds of its density. The Earth's is ten times thinner; this one can be seen
static const float3 AIR = float3(3.2, 7.4, 17.5);     // how much of the light a radius of dense air scatters
// Air on the way from p to the sun, in radii of dense air; much where the planet is in between.
float air_towards(float3 p, float3 d)
{
    const float r = length(p), c = dot(p, d) / r, high = max(r - 1, 0);
    const float flat = sqrt(0.5 * PI / THIN);         // that many times as much along the horizon as straight up
    const float dense = THIN * exp(-high / THIN);
    if (c > 0) return dense / (c + 1 / flat);
    const float lowest = r * sqrt(max(1 - c * c, 0)) - 1;         // the ray goes down first, and up again
    return lowest < 0 ? 100 : 2 * THIN * flat * exp(-lowest / THIN) - dense / (-c + 1 / flat);
}

// book-begin: ring
// Ice in the plane of the equator: bands and gaps of all widths. How much of what is behind it a ring hides at a distance from the middle.
float ring_dense(float r, float footprint)
{
    if (r < 1.35 || r > 2.35) return 0;
    const float edge = smoothstep(1.35, 1.40, r) * smoothstep(2.35, 2.30, r);
    const float wide = noise(float3(r * 7, 3.5, 0.5)), middle = noise(float3(r * 31, 8.5, 0.5)), fine = lerp(0.5, noise(float3(r * 140, 1.5, 0.5)), saturate(1.5 - 200 * footprint));
    const float gap = smoothstep(0.0, 0.012, abs(r - 1.93) - 0.022);
    return edge * gap * saturate(1.5 * (0.45 * wide + 0.35 * middle + 0.35 * fine) - 0.20);
}
// book-end: ring

// rgb: light, a: how much shows of what is behind.
float4 ring_seen(SpaceEyes* s, float3 eye, float3 d, float until, float turns)
{
    const float slope = dot(d, s->ring.xyz);
    if (s->ring.w == 0 || abs(slope) < 1e-5) return float4(0, 0, 0, 1);
    const float t = -dot(eye, s->ring.xyz) / slope;
    if (t <= 0 || t >= until) return float4(0, 0, 0, 1);
    const float3 p = eye + t * d;
    const float r = length(p), dense = ring_dense(r, turns * t / max(abs(slope), 0.05));
    if (dense <= 0) return float4(0, 0, 0, 1);
    const float along = dot(p, s->to_sun.xyz), beside = length(p - along * s->to_sun.xyz);
    const float lit = along < 0 ? smoothstep(0.97, 1.03, beside) : 1;                     // the planet's shadow lies across it
    const float hides = 1 - exp(-2.2 * dense / max(abs(slope), 0.1));
    const float facing = dot(d, s->to_sun.xyz), same = dot(eye, s->ring.xyz) * dot(s->to_sun.xyz, s->ring.xyz) > 0 ? 1 : 0.35;
    const float scatters = same * 0.24 + 0.5 * pow(saturate(0.5 + 0.5 * facing), 8);        // against the light its dust glows
    const float3 colour = lerp(float3(0.62, 0.55, 0.46), float3(0.80, 0.80, 0.82), noise(float3(r * 11, 0.5, 9.5)));
    return float4(s->to_sun.w / PI * scatters * lit * hides * colour, 1 - hides);
}

// d: of length 1. turns: the angle that a pixel covers.
public float3 space_for_eyes(SpaceEyes* s, float3 d, float turns)
{
    // ---- Behind everything
    const float2 folded = d.xz / (abs(d.x) + abs(d.y) + abs(d.z));
    const float2 square = d.y >= 0 ? folded : (1 - abs(folded.yx)) * select(folded >= 0, float2(1), float2(-1));
    const float side = float(s->size.x);
    const float2 at = clamp((square * 0.5 + 0.5) * side - 0.5, float2(0), float2(side - 1.001)), low = floor(at), part = at - low;
    const uint first = uint(low.y) * s->size.x + uint(low.x);
    float3 light = 0;
    uint* nebulae = (uint*)(s + 1);
    for (uint i = 0; i < 4; ++i) {
        const uint v = nebulae[first + (i & 1) + (i >> 1) * s->size.x];
        const float share = ((i & 1) != 0 ? part.x : 1 - part.x) * ((i >> 1) != 0 ? part.y : 1 - part.y);
        const float3 c = float3(float(v & 2047), float(v >> 11 & 2047), float(v >> 22)) / float3(2047, 2047, 1023);
        light += share * c * c;                      // stored as roots: dark ones need the finer steps
    }
    const float half = s->to_planet.w;
    if (half <= 0) return light;

    // ---- The planet, a ball of radius 1 around the origin
    const float3 eye = -s->to_planet.xyz / half, sun = s->to_sun.xyz;
    const float ahead = -dot(eye, d), passes2 = dot(eye, eye) - ahead * ahead, top = 1 + 9 * THIN;
    const bool meets = ahead > 0 && passes2 < 1;
    const float ground_at_t = meets ? ahead - sqrt(1 - passes2) : 1e9;
    float3 through = 1;
    if (meets) {
        const float3 n = normalize(eye + ground_at_t * d);
        const float footprint = turns * ground_at_t / max(-dot(n, d), 0.15);
        const Ground g = ground_at(n, footprint);
        // Relief: how the height changes a little farther on, along two directions of the surface.
        const float step = max(0.0025, 1.5 * footprint);
        const float3 a = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), b = cross(n, a);
        const float right = ground_at(normalize(n + step * a), footprint).high, up = ground_at(normalize(n + step * b), footprint).high;
        const float3 rough = normalize(n - 0.30 * ((right - g.high) * a + (up - g.high) * b) / step);
        const float cloud = cloud_at(n, footprint), shade = 1 - 0.75 * cloud_at(normalize(n + 0.010 * (sun - n * dot(sun, n)) / max(dot(sun, n), 0.12)), footprint);
        const float up_there = dot(n, sun), day = saturate(up_there);
        const float3 sunlight = s->to_sun.w / PI * exp(-AIR * min(air_towards(n, sun), 20.0));
        // Sky light from above, a mirror of the sun in the sea, and what the clouds hide of all that.
        const float3 sky = s->to_sun.w / PI * 0.10 * float3(0.35, 0.6, 1.0) * smoothstep(-0.12, 0.25, up_there);
        float3 seen = g.colour * (sunlight * saturate(dot(rough, sun)) * shade + sky);
        const float3 h = normalize(sun - d);
        seen += g.sea * sunlight * shade * day * 1.3 * pow(saturate(dot(n, h)), 90) * (0.3 + 0.7 * pow(1 - saturate(dot(h, -d)), 5) * 8);
        const float cloud_up = cloud_at(normalize(n + step * 1.5 * sun), footprint);
        seen = lerp(seen, 0.68 * (sunlight * day * saturate(1 + 1.3 * (cloud - cloud_up)) + 1.3 * sky), cloud);
        // Its ring throws a shadow on it.
        if (s->ring.w > 0) {
            const float slope = dot(sun, s->ring.xyz), t = -dot(n, s->ring.xyz) / slope;
            if (abs(slope) > 1e-4 && t > 0) seen *= 1 - 0.75 * ring_dense(length(n + t * sun), 0.01);
        }
        // On its night side somebody has the lights on.
        const float towns = smoothstep(0.62, 0.80, layers(n * 9 + 5, 4, 6, 9 * footprint)) * (1 - g.sea) * (1 - 0.8 * cloud) * smoothstep(0.05, -0.12, up_there);
        light = seen + towns * float3(0.10, 0.060, 0.022) * (0.4 + 1.6 * noise(n * 260));
    }
    // book-begin: air-seen
    // The air before it, or beside it: at ten places on the way, how much light of the sun arrives, and how much of that reaches us.
    if (ahead > 0 && passes2 < top * top) {
        const float half_way = sqrt(top * top - passes2), from = max(ahead - half_way, 0), to = min(ahead + half_way, ground_at_t);
        const float facing = dot(d, sun), phase = 0.75 * (1 + facing * facing), hazy = 0.35 * (1 - 0.6 * 0.6) / pow(1 + 0.6 * 0.6 - 2 * 0.6 * facing, 1.5);
        float dense_so_far = 0;
        float3 glow = 0;
        for (uint i = 0; i < 10; ++i) {
            const float x0 = float(i) / 10, x1 = float(i + 1) / 10;
            // Short steps where the air is dense: at the ground, or in the middle.
            const float t0 = meets ? to - (to - from) * (1 - x0) * (1 - x0) : from + (to - from) * x0, t1 = meets ? to - (to - from) * (1 - x1) * (1 - x1) : from + (to - from) * x1;
            const float3 p = eye + 0.5 * (t0 + t1) * d;
            const float dense = exp(-max(length(p) - 1, 0) / THIN) * (t1 - t0);
            const float lit = air_towards(p, sun);
            if (lit < 50) glow += exp(-AIR * (lit + dense_so_far + 0.5 * dense)) * dense * (AIR * phase + hazy * 2.5);
            dense_so_far += dense;
        }
        through = exp(-AIR * dense_so_far);
        light = light * through + s->to_sun.w / (4 * PI) * glow;
    }
    // book-end: air-seen
    const float4 ring = ring_seen(s, eye, d, ground_at_t, turns);
    return light * ring.a + ring.rgb;
}
