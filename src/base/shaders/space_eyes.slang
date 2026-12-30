// Space as eyes see it, for each pixel of the sky: nebulae from a fine map, and before them planets and moons with their air and their rings, worked out on the spot. Where these stand is
// said anew in every frame (base/space_bodies.h). Light comes from a coarse picture of the same (base/space_sky.cpp), whose continents and clouds are these: both ask the same noise.
module space_eyes;

// Must match StoredBody in base/space_bodies.h and SpaceEyes in base/space_sky.h.
public struct StoredBody {
    public float4 to;               // w: sine of half its width
    public float4 was;              // the same a frame ago
    public float4 axis;             // w: strength of its ring; 0: none
    public float4 tint;             // w: how much air
    public float4 more;             // x: the ground, y: seed
};
static const uint MOST_BODIES = 8, SEAS = 0, ROCK = 1, GAS = 2, ICE = 3;       // kMostBodies, Ground
public struct SpaceEyes {
    public float4 to_sun;           // w: strength
    public uint4 size;              // x: texels to a side of the map of nebulae, which follows: the ball of all directions folded into a square, 11, 11 and 10 bits a texel; y: how many bodies, the farthest first
    public StoredBody bodies[MOST_BODIES];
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
    const float3 water = lerp(float3(0.010, 0.030, 0.068), float3(0.030, 0.125, 0.130), smoothstep(0.485, 0.522, high) * smoothstep(0.485, 0.522, high));
    float3 land = lerp(float3(0.045, 0.070, 0.028), float3(0.30, 0.20, 0.115), smoothstep(0.42, 0.60, dry));
    // Woods, fields, dry valleys: what a country looks like from above, down to what a pixel can show.
    const float spots = layers(place * 23 + 3, 3, 8, 23 * footprint), veins = 1 - abs(2 * layers(place * 13 - 8, 3, 7, 13 * footprint) - 1);
    land *= 0.55 + 0.90 * spots;
    land = lerp(land, land * float3(0.55, 0.75, 0.60), smoothstep(0.90, 0.98, veins));
    land = lerp(land, float3(0.19, 0.155, 0.13) * (0.6 + 0.8 * spots), smoothstep(0.60, 0.70, high));             // bare rock,
    land = lerp(land, float3(0.75, 0.78, 0.82), smoothstep(0.74, 0.78, high + 0.35 * pow(abs(place.y), 4)));      // snow, and more of it towards the poles
    g.colour = lerp(land, water, g.sea);
    return g;
}
// book-begin: weather
// Clouds, from storms as wide as a country down to single heaps. The large ones lie where space_sky.cpp has them. n: the place on the ball, place: the same for this planet's noise. whole: with everything
// small; without it for the shadows that they throw, which nobody looks at that closely.
// tower: how high they stand, also where they hide everything.
float cloud_at(float3 place, float3 n, float footprint, bool whole, out float tower)
{
    // Storms: in some cubes of a grid lies an eye, and the air around it is wound up, the more the closer.
    float3 q = place;
    float storm = 0;
    const float3 g = place * 1.7;
    const int3 low = int3(floor(g - 0.5));
    for (int k = 0; k < 8; ++k) {
        const int3 c = low + int3(k & 1, k >> 1 & 1, k >> 2);
        const float any = chance(c + 71);
        if (any < 0.42) continue;
        const float3 off = place - (float3(c) + 0.5 + 0.20 * (frac(any * float3(91.7, 173.3, 311.9)) - 0.5)) / 1.7, flat = off - n * dot(off, n);
        // No wider than what these eight cubes know of, or it would end at a straight edge.
        const float wide = 0.11 + 0.12 * frac(any * 37.7), t = 1 - length(flat) / wide;
        if (t <= 0) continue;
        const float turn = (frac(any * 517.1) < 0.5 ? -5.2 : 5.2) * t * t;
        q += flat * (cos(turn) - 1) + cross(n, flat) * sin(turn);
        storm += 0.13 * t * smoothstep(1.0, 0.90, t);          // and in its eye the sky is clear
    }
    q += 0.20 * (float3(noise(q * 4), noise(q * 4 + 50), noise(q * 4 + 90)) - 0.5) + 0.06 * (float3(noise(q * 14), noise(q * 14 + 50), noise(q * 14 + 90)) - 0.5);
    const float base = layers(q * float3(3.2, 7.0, 3.2), 5, 5, 7 * footprint);
    // What is small has formed where it is: wound up as far as the storm, it would be drawn out into threads.
    const float3 here = lerp(place, q, 0.45), bent = here + 0.018 * (float3(noise(here * 45), noise(here * 45 + 50), noise(here * 45 + 90)) - 0.5);
    const float heaps = layers(bent * 24, 4, whole ? 9 : 4, 24 * footprint), torn = abs(2 * layers(bent * 61 + 9, 3, whole ? 6 : 3, 61 * footprint) - 1);
    const float cover = base + storm + 0.50 * (heaps - 0.5) - 0.16 * torn + 0.03;
    tower = 0.45 * cover + 0.55 * heaps - 0.30 * torn;
    const float thick = smoothstep(0.51, 0.63, cover) * (0.62 + 0.38 * smoothstep(0.58, 0.74, cover));
    if (!whole) return thick;
    // Veils that the wind has drawn out, and over open water fields of small heaps.
    const float veil = 0.42 * smoothstep(0.50, 0.70, layers(q * float3(9, 30, 9) + 70, 3, 8, 28 * footprint)) * smoothstep(0.38, 0.52, base) * smoothstep(0.30, 0.62, heaps);
    const float puffs = 0.60 * smoothstep(0.55, 0.72, layers(bent * 130, 2, 5, 130 * footprint)) * smoothstep(0.52, 0.62, heaps) * smoothstep(0.38, 0.45, base);
    return saturate(max(thick, max(veil, puffs)));
}
// book-end: weather

// book-begin: craters
// Ground that has been hit for ages. In each cube of a grid lies a ball; where the ground cuts it there is a crater with a rim. Seven sizes, each a third of the one before; those that no
// pixel could show are left out. xyz: how the height changes in each direction, w: the height.
float4 craters(float3 place, float footprint)
{
    float4 sum = 0;
    float often = 3.1, high = 1;
    for (int size = 0; size < 7; ++size) {
        const float seen = saturate(1.6 - 3 * footprint * often);
        if (seen <= 0) break;
        const float3 p = place * often + 19.0 * float(size), low = floor(p - 0.5);
        for (int k = 0; k < 8; ++k) {
            const int3 c = int3(low) + int3(k & 1, k >> 1 & 1, k >> 2);
            const float any = chance(c);
            if (any < 0.35) continue;
            const float wide = 0.16 + 0.34 * frac(any * 57.31) * frac(any * 57.31);
            const float3 off = p - (float3(c) + 0.5 + 0.3 * (frac(any * float3(91.7, 173.3, 311.9)) - 0.5));
            const float x = length(off) / wide;
            if (x >= 1.7) continue;
            // A bowl, a rim at 1, a slope that runs out.
            const float t = (1.7 - x) / 0.7, h = x < 1 ? 0.9 * x * x - 0.68 : 0.22 * t * t * t, slope = x < 1 ? 1.8 * x : -0.22 * 3 * t * t / 0.7;
            sum += seen * high * float4(slope * off / max(length(off), 1e-4) * often, h * wide);
        }
        often *= 3.07;
        high *= 0.36;
    }
    return sum;
}
// book-end: craters

// What a ground is like without water and clouds. bump: how its height changes, as far as light notices.
float3 bare_ground(StoredBody* b, float3 n, float footprint, out float3 bump)
{
    const uint ground = uint(b->more.x);
    const float3 place = n + b->more.y * float3(3.17, 1.73, 2.41);
    bump = 0;
    if (ground == GAS) {
        // Bands along its circles of latitude, pushed about by storms.
        const float up = dot(n, b->axis.xyz);
        // The wind blows along the bands: everything is drawn out that way. Between two bands that go past each other it curls, and there one looks up what is farther on along both.
        const float3 along = (place - up * b->axis.xyz) * 2.6 + b->axis.xyz * up * 17;
        const float3 curl = float3(layers(along, 3, 4, 17 * footprint), layers(along + 40, 3, 4, 17 * footprint), layers(along + 80, 3, 4, 17 * footprint)) - 0.5;
        const float wild = noise(float3(up * 11, b->more.y, 0.5)), torn = layers(along * 2.3 + 2.4 * curl, 5, 9, 40 * footprint) - 0.5;
        const float stirred = up + (0.012 + 0.05 * wild * wild) * (2 * torn + 1.2 * curl.x);
        const float band = layers(float3(stirred * 6 + b->more.y, 0.5, 0.5), 5, 5, 6 * footprint), fine = saturate(0.5 + 0.8 * torn + 0.7 * (layers(float3(stirred * 31, 7.5, b->more.y), 3, 3, 31 * footprint) - 0.5));
        const float3 colour = lerp(float3(0.42, 0.24, 0.13), float3(0.72, 0.62, 0.48), smoothstep(0.32, 0.66, band));
        return colour * (0.80 + 0.4 * fine) * lerp(float3(1), float3(0.62, 0.70, 0.85), smoothstep(0.75, 0.97, abs(up)));
    }
    if (ground == ICE) {
        const float3 bent = place + 0.18 * (float3(noise(place * 2.6), noise(place * 2.6 + 40), noise(place * 2.6 + 80)) - 0.5);
        const float4 hit = craters(place, footprint);
        bump = 0.10 * hit.xyz;
        float cracks = 0;
        for (int k = 0; k < 3; ++k) {
            const float often = k == 0 ? 2.3 : k == 1 ? 6.1 : 17.0, line = 1 - abs(2 * layers(bent * often + 13 * k, 3, 5, often * footprint) - 1);
            cracks = max(cracks, smoothstep(0.93, 0.99, line) * (k == 0 ? 1.0 : 0.6) * saturate(1.5 - 12 * footprint * often));
        }
        return lerp(float3(0.62, 0.66, 0.70) * (0.75 + 0.45 * layers(place * 3.7, 5, 9, 3.7 * footprint)), float3(0.30, 0.17, 0.10), 0.75 * cracks);
    }
    // Rock: old bright highlands, dark plains that ran full of lava and have been hit less since.
    const float plains = smoothstep(0.50, 0.60, layers(place * 1.6 + 5, 5, 8, 1.6 * footprint));
    const float4 hit = craters(place, footprint);
    const float dust = layers(place * 14, 4, 8, 14 * footprint);
    bump = (0.17 - 0.10 * plains) * hit.xyz + 0.05 * (1 - plains) * saturate(1.5 - 60 * footprint) * (float3(noise(place * 60), noise(place * 60 + 31), noise(place * 60 + 67)) - 0.5);
    return lerp(float3(0.17, 0.16, 0.15), float3(0.065, 0.063, 0.062), plains) * (0.75 + 0.5 * dust) * (1 + 0.9 * clamp(hit.w, -0.25, 0.25));
}

// ---- Air ------------------------------------------------------------------------------
static const float THIN = 0.012;                // height, in radii of the planet, in which air loses two thirds of its density. The Earth's is ten times thinner; this one can be seen
static const float3 AIR = float3(3.2, 7.4, 17.5);     // how much of the light a radius of dense air scatters; times what a body has of it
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
    const float edge = smoothstep(1.35, 1.40, r) * smoothstep(2.35, 2.33, r);
    float sum = 0.40 * noise(float3(r * 6, 3.5, 0.5)) + 0.27 * noise(float3(r * 27, 8.5, 0.5)), often = 95, weight = 0.17;
    for (int i = 0; i < 4; ++i) sum += weight * lerp(0.5, noise(float3(r * often, 1.5 + i, 0.5)), saturate(1.5 - 1.5 * often * footprint)), often *= 3.1, weight *= 0.72;       // down to grooves of a few kilometres
    // Two wide gaps, and thin ones where moons have swept.
    const float gap = smoothstep(0.0, 0.010, abs(r - 1.93) - 0.020) * smoothstep(0.0, 0.004, abs(r - 2.21) - 0.005) * smoothstep(0.0, 0.003, abs(r - 1.62) - 0.003);
    const float dense = saturate(3.4 * sum - 1.42);
    return edge * gap * dense * lerp(0.30, 1, smoothstep(1.42, 1.60, r));      // the inner part is a veil
}
// book-end: ring

// rgb: light, a: how much shows of what is behind.
float4 ring_seen(SpaceEyes* s, StoredBody* b, float3 eye, float3 d, float until, float turns)
{
    const float slope = dot(d, b->axis.xyz);
    if (b->axis.w == 0 || abs(slope) < 1e-5) return float4(0, 0, 0, 1);
    const float t = -dot(eye, b->axis.xyz) / slope;
    if (t <= 0 || t >= until) return float4(0, 0, 0, 1);
    const float3 p = eye + t * d;
    const float r = length(p), dense = ring_dense(r, turns * t / max(abs(slope), 0.05));
    if (dense <= 0) return float4(0, 0, 0, 1);
    const float along = dot(p, s->to_sun.xyz), beside = length(p - along * s->to_sun.xyz);
    const float lit = along < 0 ? smoothstep(0.97, 1.03, beside) : 1;                     // the planet's shadow lies across it
    const float hides = 1 - exp(-2.2 * dense / max(abs(slope), 0.1));
    const float facing = dot(d, s->to_sun.xyz), same = dot(eye, b->axis.xyz) * dot(s->to_sun.xyz, b->axis.xyz) > 0 ? 1 : 0.35;
    const float scatters = same * 0.17 + 0.5 * pow(saturate(0.5 + 0.5 * facing), 8);        // against the light its dust glows
    const float3 colour = lerp(float3(0.50, 0.40, 0.31), float3(0.78, 0.76, 0.75), smoothstep(0.25, 0.75, noise(float3(r * 9, 0.5, 9.5)))) * (0.75 + 0.5 * noise(float3(r * 61, 4.5, 2.5)));
    return float4(s->to_sun.w / PI * scatters * lit * hides * colour, 1 - hides);
}

// Continents, seas, clouds and what lights them; n: the place, sunlight: what of the sun arrives there.
float3 seas_seen(SpaceEyes* s, StoredBody* b, float3 n, float3 d, float footprint, float3 sunlight)
{
    const float3 sun = s->to_sun.xyz;
    const float up_there = dot(n, sun), day = saturate(up_there);
    const float3 own = n + b->more.y * float3(3.17, 1.73, 2.41);
    const Ground g = ground_at(own, footprint);
    // Relief: how the height changes a little farther on, along two directions of the surface.
    const float step = max(0.0025, 1.5 * footprint);
    const float3 a = normalize(cross(n, abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0))), c = cross(n, a);
    const float right = ground_at(normalize(n + step * a) + own - n, footprint).high, up = ground_at(normalize(n + step * c) + own - n, footprint).high;
    const float3 rough = normalize(n - 0.30 * ((right - g.high) * a + (up - g.high) * c) / step);
    float tower, tower_up, none;
    const float cloud = cloud_at(own, n, footprint, true, tower), shade = 1 - 0.80 * cloud_at(own - n + normalize(n + 0.007 * (sun - n * dot(sun, n)) / max(dot(sun, n), 0.12)), n, footprint, false, none);
    // Sky light from above, a mirror of the sun in the sea, and what the clouds hide of all that.
    const float3 sky = s->to_sun.w / PI * 0.10 * float3(0.35, 0.6, 1.0) * smoothstep(-0.12, 0.25, up_there);
    float3 seen = b->tint.rgb * g.colour * (sunlight * saturate(dot(rough, sun)) * shade + sky);
    const float3 h = normalize(sun - d);
    seen += g.sea * sunlight * shade * day * 1.3 * pow(saturate(dot(n, h)), 90) * (0.3 + 0.7 * pow(1 - saturate(dot(h, -d)), 5) * 8);
    // Towers of cloud are lit on the side of the sun, and dark behind.
    const float to_there = 0.0025 + 1.5 * footprint;
    (void)cloud_at(own - n + normalize(n + to_there * (sun - n * dot(sun, n))), n, footprint, true, tower_up);
    const float steep = (tower - tower_up) / to_there * 0.010;
    seen = lerp(seen, 0.50 * (sunlight * day * clamp(1 + 1.5 * steep, 0.42, 1.45) + 1.3 * sky), cloud);
    // On its night side somebody has the lights on.
    const float towns = smoothstep(0.62, 0.80, layers(own * 9 + 5, 4, 6, 9 * footprint)) * (1 - g.sea) * (1 - 0.8 * cloud) * smoothstep(0.05, -0.12, up_there);
    return seen + towns * float3(0.10, 0.060, 0.022) * (0.4 + 1.6 * noise(own * 260));
}

// One body over the light that is behind it: a ball of radius 1 around the origin.
float3 body_over(SpaceEyes* s, StoredBody* b, float3 d, float turns, float3 light)
{
    const float half = b->to.w;
    if (half <= 0) return light;
    const float3 eye = -b->to.xyz / half, sun = s->to_sun.xyz, air = AIR * b->tint.w;
    const float ahead = -dot(eye, d), passes2 = dot(eye, eye) - ahead * ahead, top = 1 + 9 * THIN;
    if (passes2 > (b->axis.w > 0 ? 5.6 : top * top) || (ahead < 0 && b->axis.w == 0 && dot(eye, eye) > top * top)) return light;
    const bool meets = ahead > 0 && passes2 < 1;
    const float ground_at_t = meets ? ahead - sqrt(1 - passes2) : 1e9;
    float3 through = 1;
    if (meets) {
        const float3 n = normalize(eye + ground_at_t * d);
        const float footprint = turns * ground_at_t / max(-dot(n, d), 0.15);
        const float up_there = dot(n, sun);
        const float3 sunlight = s->to_sun.w / PI * exp(-air * min(air_towards(n, sun), 20.0));
        if (uint(b->more.x) != SEAS) {
            float3 bump;
            const float3 colour = b->tint.rgb * bare_ground(b, n, footprint, bump), leans = normalize(n - (bump - n * dot(bump, n)));
            // Dust throws light back the way it came: a full moon has no dark edge.
            const float lit = saturate(dot(leans, sun)) * smoothstep(-0.03, 0.06, up_there), seen_lit = lerp(lit, 2 * lit / max(lit + saturate(-dot(n, d)), 0.05), uint(b->more.x) == GAS ? 0.0 : 0.7);
            light = colour * sunlight * seen_lit;
        } else {
            light = seas_seen(s, b, n, d, footprint, sunlight);
        }
        // Its ring throws a shadow on it.
        if (b->axis.w > 0) {
            const float slope = dot(sun, b->axis.xyz), t = -dot(n, b->axis.xyz) / slope;
            if (abs(slope) > 1e-4 && t > 0) light *= 1 - 0.75 * ring_dense(length(n + t * sun), 0.01);
        }
    }
    // book-begin: air-seen
    // The air before it, or beside it: at ten places on the way, how much light of the sun arrives, and how much of that reaches us.
    if (b->tint.w > 0 && (ahead > 0 || dot(eye, eye) < top * top) && passes2 < top * top) {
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
            if (lit < 50) glow += exp(-air * (lit + dense_so_far + 0.5 * dense)) * dense * (air * phase + hazy * 2.5 * b->tint.w);
            dense_so_far += dense;
        }
        through = exp(-air * dense_so_far);
        light = light * through + s->to_sun.w / (4 * PI) * glow;
    }
    // book-end: air-seen
    const float4 ring = ring_seen(s, b, eye, d, ground_at_t, turns);
    return light * ring.a + ring.rgb;
}

// book-begin: body-motion
// The sky is infinitely far away and moves only when somebody turns. A body in it does not: it comes closer and grows. now: the place on the nearest one that is seen in this direction, from
// the eye, in its radii; before: where the same place of its ground was a frame ago. False: there is only sky.
public bool body_motion(SpaceEyes* s, float3 d, out float3 now, out float3 before)
{
    now = before = d;
    for (int i = int(min(s->size.y, MOST_BODIES)) - 1; i >= 0; --i) {       // the nearest first
        StoredBody* b = &s->bodies[i];
        if (b->to.w <= 0 || b->was.w <= 0) continue;
        const float3 middle = b->to.xyz / b->to.w;
        const float ahead = dot(middle, d), passes2 = dot(middle, middle) - ahead * ahead;
        if (ahead <= 0 || passes2 >= 1) continue;
        now = (ahead - sqrt(1 - passes2)) * d;
        before = now + (b->was.xyz / b->was.w - middle);
        return true;
    }
    return false;
}
// book-end: body-motion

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
    // ---- Before it the bodies, the farthest first
    for (uint i = 0; i < min(s->size.y, MOST_BODIES); ++i) light = body_over(s, &s->bodies[i], d, turns, light);
    return light;
}
