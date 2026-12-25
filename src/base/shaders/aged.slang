// What the years make of a surface: it fades, dirt sticks to it, most at its foot and below ledges, and iron rusts. For every reader
// of a surface, so that all renderers show the same used world, and before the rain (wet.slang), which wets the dirt as well.
// Nothing here changes with time. How old each thing is, where its ground is and what leaves marks: base/ages.h.
module aged;

import pbr;
import rain_data;
import wet;

// Must match AgedThing in base/ages.h, where it is explained.
public struct AgedThing {
    public uint look;               // 8 bits each: age, pale, rust; bit 24: stands still. 0: as new
    public uint first, counts;      // the heights of the ground along its four sides
    public float low;               // height of its lower edge
    public float2 middle, along, half;
};
// Must match AgeMark there.
public struct AgeMark {
    public float3 at;               // on the wall, the middle of the edge that water runs off
    public float half_wide;
    public float2 way;              // which way the wall looks
    public float length;
    public uint more;               // 8 bits each: strength, share of rust; from bit 16 a number of its own
};
// Must match AgeData in base/ages_data.h.
public struct AgeRef {
    public AgedThing* things;
    public float* ground;
    public AgeMark* marks;
    public uint* cells;
    public uint* members;
    public float much;
    public uint mistake;
    public float4 grid;             // xyz: corner of the first cell, w: cells per metre
    public uint4 size;              // xyz: cells along each axis
};

// Deliberate mistakes (--set break=N; 720 to 723 are in base/ages.h): dirt stays behind when a thing moves; patterns finer than a pixel are
// drawn all the same; chalk lies on enamel as on plaster; streaks run on what looks another way; what light meets after a bounce is as
// new; the ground is at height 0 everywhere; grey is mixed in before the picture of the material, not after it; rust is anywhere.
static const uint kDirtStaysBehind = 724, kDirtTooFine = 725, kChalkOnEnamel = 726, kStreaksEverywhere = 727, kNewLater = 728, kGroundAtZero = 729, kRustAnywhere = 731;

static const float3 DIRT = float3(0.070, 0.056, 0.042);         // soot, dust and earth, damp and dried many times
static const float3 CHALK = float3(0.52, 0.50, 0.46);           // the white of old paint: its binder is gone, the pigment lies bare
static const float3 WARM = float3(1.03, 1.00, 0.95);            // grey as weather leaves it
static const float3 DARK_RUST = float3(0.060, 0.030, 0.018), RUST = float3(0.150, 0.060, 0.025), STAIN = float3(0.130, 0.065, 0.032);

// ---- Patterns --------------------------------------------------------------------

// book-begin: rough
// Something like clouds: noise of several sizes on top of each other, each turned against the last, so that no wall runs along its
// grid; from about -1 to 1. Sizes that a pixel cannot show are left out, and `clear` says how much of it is left.
static const float3x3 TURNED = float3x3(0.629205, -0.244045, 0.737931, 0.690527, 0.611312, -0.386614, -0.356755, 0.752821, 0.553161);
float rough(float3 at, float size, uint octaves, float footprint, out float clear)
{
    float sum = 0, much = 0.62, all = 0;
    clear = 0;
    for (uint i = 0; i < octaves; ++i) {
        const float seen = 1 - smoothstep(0.3 * size, 0.8 * size, footprint);
        all += much;
        if (seen > 0) {
            at = mul(TURNED, at) + 5.1;
            sum += much * seen * (2 * wet_noise(at / size).x - 1);
            clear += much * seen;
        }
        size *= 0.46;
        much *= 0.66;
    }
    clear /= all;
    return sum;
}
// book-end: rough

// Colour that lies on a surface and hides a share of it.
void laid_on(inout Surface s, float3 color, float roughness, float much)
{
    s.base_color = lerp(s.base_color, color, much);
    s.metallic *= 1 - much;
    s.roughness = lerp(s.roughness, roughness, much);
}

// ---- The foot --------------------------------------------------------------------

// book-begin: ground
// How high the ground is before this wall: looked up along the side of the thing that looks the same way. Between two places it goes on
// straight, as on a slope, but over a step it jumps.
public float ground_at(AgeRef age, AgedThing t, float3 at, float3 facing)
{
    const float2 across = float2(-t.along.y, t.along.x), off = at.xz - t.middle;
    const float2 looks = float2(dot(facing.xz, t.along), dot(facing.xz, across)), place = float2(dot(off, t.along), dot(off, across)) / max(t.half, 1e-3);
    const bool first_axis = abs(looks.x) > abs(looks.y);
    const uint side = (first_axis ? 0 : 2) + ((first_axis ? looks.x : looks.y) > 0 ? 0 : 1);
    const uint count = t.counts >> (8 * side) & 0xff;
    if (count < 2) return -1e9;
    uint before = 0;
    for (uint i = 0; i < side; ++i) before += t.counts >> (8 * i) & 0xff;
    const float along = saturate(0.5 * (first_axis ? place.y : place.x) + 0.5) * float(count - 1), low = min(floor(along), float(count - 2)), part = along - low;
    const float a = age.ground[t.first + before + uint(low)], b = age.ground[t.first + before + uint(low) + 1];
    return abs(a - b) < 0.05 ? lerp(a, b, part) : part < 0.5 ? a : b;
}
// book-end: ground

// ---- Marks below ledges ------------------------------------------------------------

struct Runs {
    float dirt, rust;
};
// book-begin: runs
// Water that runs off a sill takes the dust of the glass and the sill along, most at both ends, and leaves it on the wall in threads, each
// with a length of its own. Below a bolt it takes rust.
Runs runs_at(AgeRef age, float3 at, float3 facing, float footprint)
{
    Runs runs = {0, 0};
    const float3 place = (at - age.grid.xyz) * age.grid.w;
    if (!(all(place >= 0) && all(place < float3(age.size.xyz)))) return runs;
    const uint3 cell = min(uint3(place), age.size.xyz - 1);
    const uint list = age.cells[(cell.y * age.size.z + cell.z) * age.size.x + cell.x], count = min(list >> 24, 8u);
    for (uint i = 0; i < count; ++i) {
        const AgeMark m = age.marks[age.members[(list & 0xffffff) + i]];
        const float2 off = at.xz - m.at.xz;
        const float down = m.at.y - at.y, along = dot(off, float2(m.way.y, -m.way.x)), beside = abs(along) - m.half_wide, own = float(m.more >> 16) / 65535;
        if (down < -0.06 || down > m.length || beside > 0.08 || abs(dot(off, m.way)) > 0.10) continue;
        if (dot(facing.xz, m.way) < 0.7 && age.mistake != kStreaksEverywhere) continue;
        const float strength = float(m.more & 0xff) / 255, rusty = float(m.more >> 8 & 0xff) / 255, t = max(down, 0) / m.length;
        // Two sizes of threads, from the same noise. Thinner than a pixel they are their own mean.
        float thread = 0;
        float2 wide = float2(0.055, 0.017);
        for (uint k = 0; k < 2; ++k) {
            const float3 r = wet_noise(float3(along / wide[k], 0.9 * down, 97 * own + 31 * k));
            const float one = smoothstep(0.42, 0.72, r.x) * saturate(1.15 * (1 - t / (0.30 + 0.70 * r.y)));
            thread = max(thread, lerp(one, THREADS * saturate(1 - 1.5 * t), smoothstep(0.35, 0.9, footprint / wide[k])));
        }
        const float ends = exp(-beside * beside / 0.008), inside = 1 - smoothstep(0, 0.08, beside);
        float much = inside * step(0, down) * (thread * lerp(0.60, 1, ends) + 0.55 * ends * saturate(1 - 1.3 * t) + 0.35 * exp(-down / 0.08));
        // Around a bolt rust creeps to all sides.
        const float2 from = float2(max(beside, 0), down);
        if (rusty > 0) much = max(much, exp(-dot(from, from) / 0.0012));
        much *= strength;
        runs.rust = max(runs.rust, rusty * much);
        runs.dirt = max(runs.dirt, (1 - rusty) * much);
    }
    return runs;
}
// book-end: runs

// ---- What it looks like --------------------------------------------------------------

// Shares of a surface, on average over all places: what `film_at` and the threads make of the noise. For what is seen from too far away, and after a
// bounce (test_ages measures them).
static const float SLOW_MEAN = 0.125, FINE_MEAN = 0.10, THREADS = 0.36;

// Dirt that is everywhere, thicker in patches.
float film_at(float slow, float fine) { return 0.10 + 0.30 * slow + 0.16 * fine; }
// How much of it is seen: on what soaks it up more than on enamel, from which rain washes it.
float holds_dirt(float porosity, float metallic) { return lerp(0.50, 0.80, porosity) * (1 - 0.3 * metallic); }
// Chalk is for what was painted and is porous now. Enamel and plastic only get duller.
float chalk_of(float porosity, uint mistake) { return mistake == kChalkOnEnamel ? 1 : smoothstep(0.3, 0.8, porosity); }

float3 paler(float3 color, float pale)
{
    return lerp(color, dot(color, float3(0.2126, 0.7152, 0.0722)) * WARM, pale) * (1 - 0.1 * pale);
}

// book-begin: aged
public bool is_aged(AgeRef age, uint number) { return age.things[number].look != 0; }

public void aged(inout Surface s, AgeRef age, uint number, WetPlace p)
{
    const AgedThing t = age.things[number];
    if (t.look == 0) return;
    const float years = float(t.look & 0xff) / 255 * age.much, pale = float(t.look >> 8 & 0xff) / 255 * age.much, rusts = float(t.look >> 16 & 0xff) / 255 * age.much;
    const bool stands = (t.look >> 24 & 1) != 0;
    if (age.mistake == kDirtStaysBehind) p.home = home_in_world(p.position);
    if (p.home.lost) p.footprint = 1e3;
    const float footprint = age.mistake == kDirtTooFine ? 0 : p.footprint, metallic = s.metallic;

    float seen_slow, seen_fine;
    const float slow = rough(p.home.at, 1.1, 3, footprint, seen_slow), fine = rough(p.home.at + 3, 0.11, 4, footprint, seen_fine);
    const float patches = lerp(SLOW_MEAN, smoothstep(0, 0.8, slow), seen_slow), spots = lerp(FINE_MEAN, smoothstep(0.1, 0.7, fine), seen_fine);

    // Faded, and chalky where it was painted once.
    s.base_color = paler(s.base_color, pale);
    laid_on(s, CHALK, 0.85, years * chalk_of(p.porosity, age.mistake) * saturate(0.07 + 0.10 * slow));
    // Dirt: the film, the foot and the streaks.
    float dirt = film_at(patches, spots), low = 0;
    Runs runs = {0, 0};
    const float upright = 1 - smoothstep(0.3, 0.7, abs(p.facing.y));
    if (stands && upright > 0) {
        const float up = p.position.y - (age.mistake == kGroundAtZero ? 0 : ground_at(age, t, p.position, p.facing));
        // Splashed up by rain, kicked and brushed: a ragged edge, and a paler tide above it.
        const float reach = max(lerp(0.14, 0.34, p.porosity) * (1 + 1.1 * slow + 0.9 * fine), 0.03);
        low = upright * step(-0.15, up) * (1 - smoothstep(0.25 * reach, reach + 0.03, up));     // nobody sees what is deeper in the ground
        dirt += 0.75 * low + 0.22 * upright * step(-0.15, up) * (1 - smoothstep(0.2, 1.3, up + 0.5 * slow)) * (0.6 + fine);
        if (age.size.x != 0) runs = runs_at(age, p.position, p.facing, footprint);
        dirt += 1.25 * upright * runs.dirt;
    }
    laid_on(s, DIRT * (1 + 0.5 * fine), 0.85, saturate(years * dirt) * holds_dirt(p.porosity, metallic));
    laid_on(s, lerp(STAIN, RUST, saturate(0.5 + fine)), 0.85, 0.7 * years * upright * saturate(runs.rust * (0.8 + 0.5 * fine)));

    // Painted iron rusts where water stays: at its foot, along its lower edge and around bolts.
    if (rusts > 0 && stands) {
        const float edge = upright * (1 - smoothstep(0, 0.11, p.position.y - t.low)), weak = age.mistake == kRustAnywhere ? 1 : max(max(1.15 * edge, 0.42 * low), runs.rust);
        if (weak > 0.05) {
            float seen;
            const float chips = rough(p.home.at + 9, 0.032, 3, footprint, seen);
            const float over = 0.85 * weak * years + 0.55 * chips - 0.49;
            laid_on(s, STAIN, 0.85, 0.40 * rusts * smoothstep(-0.16, 0.02, over));
            laid_on(s, lerp(DARK_RUST, RUST, saturate(0.35 + 0.9 * chips)), 0.80, saturate(1.3 * rusts) * smoothstep(0, 0.10, over));
        }
    }
}
// book-end: aged

// book-begin: aged-on-average
// The same for what a path meets after a bounce: how bright a wall is and of which colour counts there, not where its spots are. One number is read.
public void aged_on_average(inout Surface s, AgeRef age, uint number, float porosity)
{
    const uint look = age.things[number].look;
    if (look == 0 || age.mistake == kNewLater) return;
    const float years = float(look & 0xff) / 255 * age.much, pale = float(look >> 8 & 0xff) / 255 * age.much;
    s.base_color = paler(s.base_color, pale);
    laid_on(s, CHALK, 0.85, years * chalk_of(porosity, age.mistake) * 0.07);
    laid_on(s, DIRT, 0.85, years * film_at(SLOW_MEAN, FINE_MEAN) * holds_dirt(porosity, s.metallic));
}
// book-end: aged-on-average
