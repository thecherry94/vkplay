// Shots, beams, flashes, smoke, shields and stars over the finished picture (base/effects.h). Each is two triangles that face the eye.

// Must match ViewRays in base/gbuffer.h. Not imported from there, since that module brings its own images along.
struct ViewRays {
    float4 camera, right, down, forward;
    uint4 size;
    float4 ahead;
};

struct StoredEffect {
    float4 place;               // from the camera; w: size
    float4 other;               // w: the look
    float4 light;               // a: hides
};
static const uint PATCH_SIDE = 13;              // kPatchSide
struct StoredPatch {            // must match the one in effects.cpp
    float4 light;               // w: radius
    float4 more;                // x: how strong the shield is, y: how far the ring has come
    float4 net[2 * PATCH_SIDE * PATCH_SIDE];        // place from the camera, normal; w: the place among the cells
};
// Must match EffectsFrame in effects.cpp.
struct EffectsFrame {
    float4x4 to_screen;
    ViewRays view, drawn;
    float4 stars;               // x: strength, y: cosine of the planet's edge, z: sine of half its width
    float4 ring;
    float4 to_sun, sun;
    float4 to_planet;
    float4 others[8];           // more of them: a direction, w: the sine of half its width
    StoredEffect* list;
    StoredPatch* patches;
};
[[vk::binding(0, 0)]] Texture2D<float> depth;
[[vk::binding(1, 0)]] ConstantBuffer<EffectsFrame, ScalarDataLayout> frame;

static const uint DOT = 0, STREAK = 1, BEAM = 2, FLASH = 3, SMOKE = 4, DISC = 5, FLAME = 6, FIRE = 7, GLARE = 8, GHOST = 9, RIFT = 10;    // Look

struct Corner {
    float4 position : SV_Position;
    float2 at : AT;                             // -1 to 1 over the two triangles; along a line y runs from its head to its end
    nointerpolation float4 light : LIGHT;
    nointerpolation float4 more : MORE;         // x: the look, y: over how many metres it fades where something stands in it, z: length over width of a line
    nointerpolation float3 towards : TOWARDS;
    float ahead : AHEAD;                        // metres from the eye, along the viewing direction
};

static const float2 CORNERS[6] = {float2(-1, -1), float2(1, -1), float2(1, 1), float2(-1, -1), float2(1, 1), float2(-1, 1)};
static const float THICKEST = 0.006;            // of a line, seen from the eye: its radius over its distance
static const float LEAST = 0.8;                 // pixels: nothing is drawn with a smaller radius; it gets fainter instead, or it would flicker

float pixel_at(float metres) { return 2 * length(frame.view.down.xyz) / float(frame.view.size.y) * metres; }

// How far one sees here, along the viewing direction. The G-buffer is smaller than the picture.
float open_until(float2 pixel)
{
    const uint2 there = min(uint2(pixel / float2(frame.view.size.xy) * float2(frame.drawn.size.xy)), frame.drawn.size.xy - 1);
    const float d = depth.Load(int3(int2(there), 0));
    return d > 0 ? frame.drawn.camera.w / d : 1e30;
}

// book-begin: soft-edges
// How open the way is to something `ahead` metres away that fades out over `soft` metres where it goes into something. Each of the four pixels of
// the G-buffer around this place is asked, and the answers are mixed, never the depths: edges stay edges, without the steps of a smaller picture.
float open_to(float2 pixel, float ahead, float soft, float more)
{
    const float2 size = float2(frame.drawn.size.xy), at = clamp(pixel / float2(frame.view.size.xy) * size - 0.5, 0, size - 1), low = floor(at), part = at - low;
    const int2 a = int2(low), b = min(a + 1, int2(size) - 1);
    const float4 d = float4(depth.Load(int3(a, 0)), depth.Load(int3(b.x, a.y, 0)), depth.Load(int3(a.x, b.y, 0)), depth.Load(int3(b, 0)));
    const float4 until = select(d > 0, frame.drawn.camera.w / max(d, 1e-12), float4(1e30)), open = saturate((until - ahead) / soft + more);
    return lerp(lerp(open.x, open.y, part.x), lerp(open.z, open.w, part.x), part.y);
}
// book-end: soft-edges
// The same four answers for something that is looked through step by step: how far one sees in each of them, and how much each counts.
void open_ways(float2 pixel, out float4 until, out float4 counts)
{
    const float2 size = float2(frame.drawn.size.xy), at = clamp(pixel / float2(frame.view.size.xy) * size - 0.5, 0, size - 1), low = floor(at), part = at - low;
    const int2 a = int2(low), b = min(a + 1, int2(size) - 1);
    const float4 d = float4(depth.Load(int3(a, 0)), depth.Load(int3(b.x, a.y, 0)), depth.Load(int3(a.x, b.y, 0)), depth.Load(int3(b, 0)));
    until = select(d > 0, frame.drawn.camera.w / max(d, 1e-12), float4(1e30));
    counts = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
}

// book-begin: glare-seen
// How much of a round light one sees: sixteen looks at the depth, spread over its disc. Outside of the picture nobody knows; there it is as good as gone when it is far out.
float share_seen(float4 middle, float metres, float radius)
{
    const float2 size = float2(frame.view.size.xy), at = (middle.xy / middle.w * 0.5 + 0.5) * size;
    const float wide = max(radius / max(pixel_at(metres), 1e-9), 1.5);
    float seen = 0;
    for (uint i = 0; i < 16; ++i) {
        const float a = 2.3999632 * float(i), r = wide * sqrt((float(i) + 0.5) / 16);
        const float2 p = at + r * float2(cos(a), sin(a));
        if (all(p >= 0) && all(p < size)) seen += open_until(p) > 0.98 * metres - radius ? 1.0 / 16 : 0;
    }
    return seen;
}
// book-end: glare-seen

[shader("vertex")]
Corner vs_effects(uint vertex : SV_VertexID, uint number : SV_InstanceID)
{
    const StoredEffect e = frame.list[number];
    const float2 at = CORNERS[vertex];
    const uint look = uint(e.other.w);
    const float3 ahead = frame.view.ahead.xyz;
    Corner c;
    c.at = at;
    c.towards = e.other.xyz;
    float3 place = e.place.xyz;
    float light = 1, wide = e.place.w, stretched = 1;
    if (look == GLARE || look == GHOST) {
        const float metres = dot(place, ahead);
        const float4 middle = mul(frame.to_screen, float4(place, 1));
        const float seen = metres > 0.15 ? share_seen(middle, metres, e.other.x) : 0;
        const float2 where = middle.xy / max(middle.w, 1e-6) * (look == GHOST ? e.other.y : 1);
        const float aspect = float(frame.view.size.y) / float(frame.view.size.x);
        const float2 half = look == GLARE ? float2(max(5 * wide * aspect, wide * aspect), wide) : float2(wide * aspect, wide);
        c.position = seen > 0 ? float4(where + at * 2 * half, 0.5, 1) : float4(2, 2, 0, 1);
        c.at = look == GLARE ? at * float2(5, 1) : at;
        c.ahead = 0;
        c.light = e.light * seen;
        c.more = float4(float(look), 1, 1, 0);
        return c;
    }
    if (look == STREAK || look == BEAM || look == FLAME) {
        const float3 head = place, end = e.other.xyz;           // only what is before the eye (line_before_eye in effects.cpp)
        const float3 along = end - head;
        const float3 mid = at.y < 0 ? head : end;
        // Close to the eye a line a hand wide would fill half of the picture. Nobody wants to look through a laser: it is never seen wider than THICKEST.
        const float metres = max(dot(mid, ahead), 0), r = max(min(wide, THICKEST * metres), LEAST * pixel_at(metres));
        light = min(wide / r, 1);
        const float3 side = cross(along, mid);
        const float s = length(side), l = length(along);
        place = mid + (s > 1e-6 * l ? side / s : float3(0, 1, 0)) * at.x * r + (l > 1e-6 ? along / l : ahead) * at.y * r;
        stretched = l / r;
        wide = r;
    } else {
        const float metres = max(dot(place, ahead), 0), r = max(wide, LEAST * pixel_at(metres));
        light = (wide / r) * (wide / r);
        wide = r;
        place += (normalize(frame.view.right.xyz) * at.x - normalize(frame.view.down.xyz) * at.y) * r;
    }
    c.ahead = dot(place, ahead);
    c.position = mul(frame.to_screen, float4(place, 1));
    if (c.ahead < 0.15) c.position = float4(2, 2, 0, 1);        // not into the eye
    c.light = e.light * light;
    if (look == FIRE || look == RIFT) stretched = wide;
    c.more = float4(float(look), look == SMOKE ? 0.6 * wide : look == FLASH ? 0.3 * wide : 0.4, stretched, 0);
    return c;
}

float chance(uint a, uint b)
{
    uint h = a * 0x9E3779B1u ^ b * 0x85EBCA77u;
    h = (h ^ (h >> 15)) * 0xC2B2AE3Du;
    h = (h ^ (h >> 13)) * 0x27D4EB2Fu;
    return float((h ^ (h >> 16)) >> 8) / 16777216.0;
}

// book-begin: fire
float lattice(int3 p)
{
    uint h = uint(p.x) * 0x9E3779B1u ^ uint(p.y) * 0x85EBCA77u ^ uint(p.z) * 0xC2B2AE3Du;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    return float((h ^ (h >> 13)) >> 8) / 16777216.0;
}
float noise(float3 p)
{
    const float3 low = floor(p), part = p - low, s = part * part * (3 - 2 * part);
    const int3 c = int3(low);
    const float4 a = float4(lattice(c), lattice(c + int3(1, 0, 0)), lattice(c + int3(0, 1, 0)), lattice(c + int3(1, 1, 0)));
    const float4 b = float4(lattice(c + int3(0, 0, 1)), lattice(c + int3(1, 0, 1)), lattice(c + int3(0, 1, 1)), lattice(c + int3(1, 1, 1)));
    const float4 m = lerp(a, b, s.z);
    const float2 n = lerp(m.xy, m.zw, s.y);
    return lerp(n.x, n.y, s.x);
}
// A turn about an odd axis. The noise has its values at the corners of cubes; when all sizes of lumps have the same cubes, fire looks like a printed circuit.
static const float3x3 LEANS = float3x3(0.48, 0.64, -0.60, -0.80, 0.60, 0.0, 0.36, 0.48, 0.80);
// Lumps on lumps, that roll outwards while it grows: cauliflower, as gas that pushes its way through other gas has it.
float lumps(float3 p, float age, float own, int fine)
{
    const float3 q = p * (2.6 - 0.9 * age) + own * 61.0 - normalize(p + 1e-4) * age * 1.1;
    float sum = 0, weight = 0.55;
    float3 r = mul(LEANS, q);
    for (int i = 0; i < fine; ++i) {
        sum += weight * abs(2 * noise(r) - 1);
        weight *= 0.5;
        r = mul(LEANS, r) * 2.17 + float3(3.1, 7.7, 1.9);
    }
    return 1 - sum;                             // 1 on the lumps, less in the folds between them
}
float gas(float3 p, float age, float lump)
{
    const float r = length(p);
    return saturate(3.4 * (1 - r) - 2.9 * (1 - lump) * (0.60 + 0.9 * age) - 0.5 * age * age);
}
// What gas of this heat sends out: dark red, orange, nearly white. 1 is as hot as it gets.
float3 glow_of(float heat)
{
    return float3(1.0, 0.27, 0.045) * pow(heat, 2.6) + float3(1.4, 1.25, 0.85) * pow(heat, 5.5);
}
// rgb: its light, a: how much of what is behind it it hides. `until`: how far one can look into it, in its radii from its middle.
float4 burning(Corner c, float until)
{
    const float r2 = dot(c.at, c.at);
    if (r2 >= 1) return 0;
    const float age = c.towards.x, own = c.towards.y, deep = sqrt(1 - r2), to = min(deep, until);
    if (to <= -deep) return 0;
    const float3 right = normalize(frame.view.right.xyz), up = -normalize(frame.view.down.xyz), ahead = frame.view.ahead.xyz;
    const uint steps = 11;
    const float step = (to + deep) / float(steps), start = frac(52.9829189 * frac(dot(floor(c.position.xy), float2(0.06711056, 0.00583715))));
    float3 light = 0;
    float through = 1;
    for (uint i = 0; i < steps && through > 0.02; ++i) {
        const float z = -deep + (float(i) + start) * step;
        const float3 p = right * c.at.x + up * c.at.y + ahead * z;
        const float lump = lumps(p, age, own, 3), dense = gas(p, age, lump);
        if (dense <= 0) continue;
        const float stops = 1 - exp(-dense * step * 7.5);
        // It cools from the outside, and in the folds one looks at what is still hot.
        const float heat = saturate(c.towards.z * 1.10 - 1.25 * age - 0.42 * length(p) + 1.9 * (0.60 - lump));
        const float shade = exp(-2.4 * gas(p + 0.28 * frame.to_sun.xyz, age, lumps(p + 0.28 * frame.to_sun.xyz, age, own, 1)));
        const float3 soot = 0.055 * frame.sun.rgb / 3.14159 * (0.12 + 0.88 * shade);
        light += through * stops * (c.light.rgb * glow_of(heat) + soot);
        through *= 1 - stops;
    }
    const float fades = smoothstep(1, 0.62, age);
    return float4(light, 1 - through) * fades;
}
// book-end: fire

// book-begin: rift
float layers(float3 p, int fine)
{
    float sum = 0, weight = 0.53;
    float3 r = mul(LEANS, p);
    for (int i = 0; i < fine; ++i) {
        sum += weight * noise(r);
        weight *= 0.5;
        r = mul(LEANS, r) * 2.13 + float3(5.3, 1.9, 8.1);
    }
    return sum;
}
// Where a place in the storm was before it was wound up: the middle turns fastest.
float3 unwound(float3 p, float3 axis, float t, float along)
{
    const float3 q = p - along * axis;
    const float out = length(q), a = 1.5 / (out + 0.22) - 0.85 * t / (0.5 + 2.2 * out), s = sin(a), c = cos(a);
    return (q * c + cross(axis, q) * s) * 4.0 - q / max(out, 1e-3) * 0.25 * t + axis * along * 2.8;
}
float storm_gas(float3 p, float3 axis, float t, float open, int fine)
{
    const float along = dot(p, axis), out = length(p - along * axis), hole = 0.36 * open;
    const float lump = saturate((layers(unwound(p, axis, t, along), fine) - 0.30) * 2.5);      // sums of noise are all of middle height: this pulls them apart into wisps and gaps
    const float thick = (0.11 + 0.30 * saturate(1 - out) + 0.08 * open) * (along > 0 ? 1.7 : 1);        // what comes out drags it along
    const float disc = exp(-along * along / (thick * thick)) * (open > 0 ? smoothstep(0.55 * hole, 1.25 * hole, out + 0.10 * (lump - 0.4)) : 1);
    return saturate(2.3 * (lump * disc - 0.10 - 0.62 * smoothstep(0.35, 1.0, out)));
}
// rgb: its light, a: how much of what is behind it it hides.
float4 storm(Corner c)
{
    const float r2 = dot(c.at, c.at);
    if (r2 >= 1) return 0;
    float4 ways, counts;
    open_ways(c.position.xy, ways, counts);
    ways = (ways - c.ahead) / max(c.more.z, 1e-3);
    const float deep = sqrt(1 - r2), to = min(deep, max(max(ways.x, ways.y), max(ways.z, ways.w)));
    if (to <= -deep) return 0;
    const float t = length(c.towards) - 1, dense = floor(c.light.a) / 100, open = frac(c.light.a) / 0.99;
    const float3 axis = normalize(c.towards), right = normalize(frame.view.right.xyz), up = -normalize(frame.view.down.xyz), ahead = frame.view.ahead.xyz;
    const uint steps = 34;
    const float step = (to + deep) / float(steps), start = frac(52.9829189 * frac(dot(floor(c.position.xy), float2(0.06711056, 0.00583715))) + 0.61803399 * floor(t * 120));      // another place in each picture: an eye takes the mean
    const uint beat = uint(t * 13);
    const float strikes = chance(beat, 77) > 0.45 ? 0.35 + chance(beat, 5) : 0;
    float3 light = 0;
    float through = 1;
    for (uint i = 0; i < steps && through > 0.02; ++i) {
        const float z = -deep + (float(i) + start) * step, open_here = dot(counts, select(ways > z, float4(1), float4(0)));       // edges of what stands in it stay smooth
        const float3 p = right * c.at.x + up * c.at.y + ahead * z;
        const float along = dot(p, axis), out2 = dot(p, p) - along * along;
        // The light that stands in its middle, where one looks through to wherever it comes from.
        const float wide = 0.006 + 0.075 * open * open;
        light += open_here * through * step * c.light.rgb * 5 * exp(-out2 / wide - along * along / 0.010);
        const float gas = dense * storm_gas(p, axis, t, open, 4);
        if (gas <= 0) continue;
        const float stops = open_here * (1 - exp(-gas * step * 11));
        // Lit from the middle, through whatever lies between; and by lightning that runs along the seams of the gas.
        const float shade = exp(-3.4 * dense * (storm_gas(0.72 * p, axis, t, open, 3) + storm_gas(0.45 * p, axis, t, open, 2))), near = 1 / (1 + 34 * dot(p, p));
        // One seam is a sheet, and where two of them cross there is a line: a bolt with branches.
        const float3 q = unwound(p, axis, t, along) * 1.1 + float3(beat * 3.7, 0, beat * 1.3);
        const float seams = (1 - abs(2 * noise(q) - 1)) * (1 - abs(2 * noise(q * 1.31 + 17.7) - 1));
        const float bolt = strikes * (9 * pow(seams, 24) + 0.25 * pow(seams, 5));
        const float3 cold = lerp(float3(0.30, 0.55, 1.0), float3(1), saturate(1.6 * near * shade));         // the farther it has come through gas, the bluer
        light += through * stops * (c.light.rgb * cold * (1.25 * near * shade + bolt * (0.12 + near)) + 0.016 * frame.sun.rgb / 3.14159 * float3(0.8, 0.9, 1.1));
        through *= 1 - stops;
    }
    const float edge = smoothstep(1.0, 0.82, sqrt(r2));
    return float4(light, 1 - through) * edge;
}
// book-end: rift

[shader("fragment")]
float4 fs_effects(Corner c) : SV_Target
{
    const uint look = uint(c.more.x);
    const float r2 = dot(c.at, c.at);
    float shown = 0;
    float3 light = c.light.rgb;
    if (look == GLARE) {
        const float r = sqrt(r2), a = atan2(c.at.y, c.at.x);
        const float halo = 0.030 * pow(saturate(1 - r), 3) / (r + 0.03);
        const float rays = pow(abs(cos(3 * a + 0.4)), 60) * pow(saturate(1 - r), 4) * 0.10 / (r + 0.08);
        const float across = exp(-abs(c.at.y) * 170) * pow(saturate(1 - abs(c.at.x) / 5), 5) * 0.35;
        return float4(light * (halo + rays) + light * across * float3(0.45, 0.7, 1.35), 0);
    }
    if (look == FIRE) return burning(c, (open_until(c.position.xy) - c.ahead) / max(c.more.z, 1e-3));
    if (look == RIFT) return storm(c);
    if (look == GHOST) {
        const float r = sqrt(r2);
        return float4(light * (0.35 * smoothstep(1, 0.96, r) + 0.65 * smoothstep(0.80, 0.97, r) * smoothstep(1, 0.97, r)), 0);
    }
    float hides = c.light.a;
    if (look == DOT) shown = exp(-5 * r2) * saturate(2 - 2 * r2);
    else if (look == DISC) shown = smoothstep(1, 0.9, sqrt(r2));
    else if (look == FLASH) {
        const float halo = saturate(1 - r2);
        shown = 0.11 * halo * halo * halo + exp(-14 * r2);
        light = lerp(light, float3(dot(light, 0.4)), 0.5 * exp(-20 * r2));      // its middle is nearly white
    } else if (look == SMOKE) {
        const float soft = saturate(1 - r2);
        shown = soft * soft * saturate(0.35 + 1.1 * noise(float3(c.at * 2.3, 7 * frac(c.more.y * 3.7))) * (0.6 + 0.8 * noise(float3(c.at * 5.1, 3 * frac(c.more.y * 9.1)))));
        hides *= shown;
    } else {                                                                    // along a line: round at its ends
        const float reach = c.more.z + 2, y = (c.at.y * 0.5 + 0.5) * reach - 1;   // in widths from its head
        const float beyond = max(max(-y, y - c.more.z), 0), across = c.at.x * c.at.x + beyond * beyond;
        shown = exp(-5 * across) * saturate(2 - 2 * across);
        if (look == FLAME) {
            // Gas that shoots out faster than sound is squeezed and widens again, in even steps: that makes the knots.
            const float left = saturate(1 - y / max(c.more.z, 1e-3)), thin = lerp(0.35, 1, left);
            const float body = exp(-4 * across / (thin * thin)), core = exp(-22 * across / (thin * thin));
            const float knots = 1 + 0.9 * pow(0.5 + 0.5 * cos(3.4 * y), 4) * exp(-0.35 * max(y, 0));
            return float4((light * body * left * left + float3(dot(light, 0.5)) * core * knots * left) * open_to(c.position.xy, c.ahead, 0.5, 1), 0);
        }
        if (look == STREAK) shown *= saturate(1 - y / max(c.more.z, 1e-3));
        light = lerp(light, float3(dot(light, 0.4)), 0.6 * exp(-14 * across));
    }
    // Whatever stands before it hides it, and where it goes into something it fades out.
    const float open = open_to(c.position.xy, c.ahead, c.more.y, look == SMOKE || look == FLASH ? 0.5 : 1);
    return look == SMOKE ? float4(light * shown, hides) * open : float4(light * shown * open, 0);
}

// ---- Where a shield is hit ------------------------------------------------------------------
struct PatchCorner {
    float4 position : SV_Position;
    float2 at : AT;                             // -1 to 1 over the net
    float2 cell : CELL;                         // metres
    float3 normal : NORMAL;
    float3 place : PLACE;                       // from the camera
    nointerpolation float4 light : LIGHT;
    nointerpolation float4 more : MORE;
};
[shader("vertex")]
PatchCorner vs_patches(uint vertex : SV_VertexID, uint number : SV_InstanceID)
{
    const uint2 square = uint2(vertex / 6 % (PATCH_SIDE - 1), vertex / 6 / (PATCH_SIDE - 1)), corner = square + uint2(CORNERS[vertex % 6] * 0.5 + 0.5);
    StoredPatch* patch = frame.patches + number;
    const float4 place = patch.net[2 * (corner.y * PATCH_SIDE + corner.x)], normal = patch.net[2 * (corner.y * PATCH_SIDE + corner.x) + 1];
    PatchCorner c;
    c.position = mul(frame.to_screen, float4(place.xyz, 1));
    c.at = 2 * float2(corner) / float(PATCH_SIDE - 1) - 1;
    c.cell = float2(place.w, normal.w);
    c.normal = normal.xyz;
    c.place = place.xyz;
    c.light = patch.light;
    c.more = patch.more;
    return c;
}

// book-begin: shield-spot
// Six-sided cells. xy: which one, z: metres to its edge.
float3 honeycomb(float2 p, float wide)
{
    const float2 s = float2(1, 1.7320508) * wide, a = p - s * round(p / s), b = p - s * (round(p / s - 0.5) + 0.5);
    const float2 in_it = dot(a, a) < dot(b, b) ? a : b, q = abs(in_it);
    return float3(p - in_it, 0.5 * wide - max(q.x, dot(q, float2(0.5, 0.8660254))));
}
// A curtain of force before a hall: all of its net, thin enough to be looked through, with large cells whose edges glow where slow waves run over them, and brighter towards the frame that carries it.
float4 curtain(PatchCorner c)
{
    const float t = c.more.z, wide = c.light.w;
    const float3 cell = honeycomb(c.cell, wide);
    const float luck = chance(uint(int(round(cell.x / wide * 2))) + 7919, uint(int(round(cell.y / wide * 2)))), pixel = max(fwidth(cell.z), 1e-4);
    const float2 p = c.cell / 60;
    const float waves = 0.5 + 0.5 * sin(3.1 * p.x + 1.7 * p.y - 0.8 * t + 1.6 * sin(1.3 * p.y + 0.31 * t)), other = 0.5 + 0.5 * sin(-2.2 * p.x + 3.7 * p.y - 0.53 * t);
    // Farther away its edges are thinner than a pixel: then they are drawn as wide as one, and that much fainter.
    const float thin = 0.035 * wide, edge = (1 - smoothstep(thin, thin + 1.5 * pixel, cell.z)) * thin / (thin + 0.75 * pixel);
    const float2 to_frame = 1 - abs(c.at);
    const float frame_near = exp(-9 * min(to_frame.x * 1.9, to_frame.y));
    const float shown = 0.020 + 0.035 * waves * other + edge * (0.10 + 0.75 * waves * waves * other) + 0.10 * luck * pow(0.5 + 0.5 * sin(6.28 * luck + 0.9 * t), 12) + 0.45 * frame_near;
    const float along = clamp(1 / max(abs(dot(normalize(c.normal), normalize(c.place))), 1e-3), 1, 3);
    // Whoever is about to fly through it looks through it.
    const float close = 0.12 + 0.88 * smoothstep(6, 90, length(c.place));
    return float4(c.light.rgb * 0.55 * close * shown * lerp(1, along, 0.5) * open_to(c.position.xy, dot(c.place, frame.view.ahead.xyz), 0.35, 1), 0);
}
// Only here does one ever see a shield: hot where it is hit, cells around that, a ring that runs outwards and is gone within an arm's length or two. Beyond the radius there is nothing.
[shader("fragment")]
float4 fs_patches(PatchCorner c) : SV_Target
{
    if (c.more.z > 0) return curtain(c);
    const float r = length(c.at);
    if (r >= 1) discard;
    const float radius = c.light.w, wide = 0.42 + 0.05 * radius;
    const float3 cell = honeycomb(c.cell, wide);
    const float luck = chance(uint(int(round(cell.x / wide * 2))) + 7919, uint(int(round(cell.y / wide * 2)))), pixel = max(fwidth(cell.z), 1e-4);
    // The weaker the shield, the more cells stay dark, and the edges of these burn.
    const float whole = smoothstep(-0.02, 0.10, c.more.x * 1.25 - 0.10 - luck);
    const float edge = 1 - smoothstep(0.02 * wide, 0.07 * wide + pixel, cell.z);
    const float out_there = 1 - r * r, ring = exp(-pow((r - c.more.y) / 0.09, 2)) * (1 - c.more.y);
    const float cells = (0.10 + 0.55 * luck * luck) * whole + edge * (0.75 + 1.1 * (1 - whole));
    const float shown = out_there * out_there * (cells * (0.25 + 0.75 * exp(-4 * r * r)) + 1.1 * ring * (0.35 + 0.65 * edge)) + 1.2 * exp(-26 * r * r);
    // A thin layer is brighter where one looks along it.
    const float along = clamp(1 / max(abs(dot(normalize(c.normal), normalize(c.place))), 1e-3), 1, 2.5);
    const float3 light = lerp(c.light.rgb, float3(dot(c.light.rgb, 0.45)), 0.7 * exp(-30 * r * r));
    return float4(light * shown * lerp(1, along, 0.6) * open_to(c.position.xy, dot(c.place, frame.view.ahead.xyz), 0.35, 1), 0);
}
// book-end: shield-spot

// ---- Stars -------------------------------------------------------------------------
struct StarCorner {
    float4 position : SV_Position;
    float2 at : AT;
    nointerpolation float3 light : LIGHT;
};

// book-begin: stars-seen
// Points of light: as many pixels wide everywhere, however the picture is turned. For each step of brightness there are a few times as many fainter ones.
[shader("vertex")]
StarCorner vs_stars(uint vertex : SV_VertexID, uint number : SV_InstanceID)
{
    const float y = 1 - 2 * chance(number, 1), a = 6.2831853 * chance(number, 2), r = sqrt(max(1 - y * y, 0));
    float3 way = float3(r * cos(a), y, r * sin(a));
    // Two of three belong to our own galaxy, seen from the inside: they are drawn towards its plane, and in places crowd together.
    const float3 pole = normalize(float3(0.35, 0.80, -0.48));
    if (number % 3 != 0) {
        const float off = dot(way, pole), closer = off * (0.12 + 0.5 * chance(number, 5) * chance(number, 6));
        way = normalize(way + pole * (closer - off));
    }
    const float strong = 0.014 * min(60, pow(1 - chance(number, 3), -0.8)) * (number % 3 != 0 ? 0.55 : 1);
    const float3 colour = lerp(float3(1.0, 0.78, 0.58), float3(0.70, 0.83, 1.0), chance(number, 4));
    const float wide = 1.3 + 0.7 * saturate(strong);        // pixels
    StarCorner c;
    c.at = CORNERS[vertex];
    c.light = frame.stars.x * strong * colour;
    c.position = mul(frame.to_screen, float4(way * 1e6, 1));
    c.position.xy += c.at * wide * 2 / float2(frame.view.size.xy) * c.position.w;
    // The ring lies in a plane through the middle of the planet, from 1.35 to 2.35 of its radii (space_eyes.slang).
    const float slope = dot(way, frame.ring.xyz), until = slope != 0 ? dot(frame.to_planet.xyz, frame.ring.xyz) / (max(frame.stars.z, 1e-3) * slope) : -1;
    const float from_middle = length(way * until - frame.to_planet.xyz / max(frame.stars.z, 1e-3));
    if (until > 0 && from_middle > 1.36 && from_middle < 2.34) c.light *= 0.12;
    bool hidden = dot(way, frame.to_planet.xyz) > frame.stars.y || dot(way, frame.view.ahead.xyz) < 0;
    for (uint i = 0; i < 8; ++i) hidden |= frame.others[i].w > 0 && dot(way, frame.others[i].xyz) > sqrt(1 - frame.others[i].w * frame.others[i].w);
    if (hidden) c.position = float4(2, 2, 0, 1);
    return c;
}
[shader("fragment")]
float4 fs_stars(StarCorner c) : SV_Target
{
    if (open_until(c.position.xy) < 1e29) discard;
    return float4(c.light * exp(-3 * dot(c.at, c.at)), 0);
}
// book-end: stars-seen
