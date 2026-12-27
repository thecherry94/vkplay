// What rain makes of a surface that it reaches: how wet a point is, and what
// water does to a material. For every reader of a surface, so that all
// renderers show the same wet world: model.slang for the rasterizer,
// path_surface.slang for rays. Nothing here changes with time.
module wet;

import pbr;
import rain_data;
import scene_data;

// Water, seen from below: the share of diffuse light that its surface sends
// back down. 1 - (1 - R) / n^2, with n = 1.33 and R = 0.0659, the mean of
// Fresnel's reflectance over all directions from above (test_wet.cpp).
static const float SENT_BACK = 0.4719;
static const float DRIFT = 0.12;            // metres that gusts carry rain sideways per metre that it falls
// Roughness: of water that stands, of a stone that is only wet, of a wall that
// water runs down, and of paint between its drops as a share of the dry one.
static const float STANDING = 0.12, WET_STONE = 0.15, RUNNING = 0.30, RINSED = 0.7;
static const float STONES_LEAN = 0.55, DROPS_LEAN = 0.75;       // slope at the rim of a stone, of a drop
static const float STONES_TILT = 0.15;      // how askew the flat top of a stone may stand: slope along each of two axes
static const float STONES_FROM_AFAR = 0.284;    // the rim that a drop would need for the same highlight (test_wet.cpp)
static const float LARGE_DROPS = 0.015, SMALL_DROPS = 0.007;    // metres; the size of cells with one drop at most in each,
static const float LARGE_CHANCE = 0.40, SMALL_CHANCE = 0.45;    // and how many have one

// Deliberate mistakes (--set break=N): light that water sends back down is
// lost; metal and paint soak water up, too; roofs keep nothing dry; drops stay
// behind when a thing moves; drops finer than a pixel are drawn all the same;
// walls are as wet as the ground; stones are as round as drops. 215 is in
// path_surface.slang, 230 in rain_map.h. A hood keeps nothing dry: 320. What
// has no skin that mirrors gets none from water either: 860. Drops have one
// size on everything: 870.
static const uint kLightLost = 210, kEverythingSoaks = 211, kNoRoofs = 212, kDropsStayBehind = 213, kDropsTooFine = 214, kWallsLikeGround = 216, kStonesLikeBeads = 231, kNoHoods = 320, kStaysBare = 860, kOneSizeOfDrops = 870;

// ---- Where a pattern sticks ------------------------------------------------------

// Drops and stones must stay where they are on a thing that moves. So they are
// given places not in the world but at the thing's own home: the world for what
// stands still, the object's space for what moves in one piece, the texture
// coordinates for what bends.
public struct Home {
    public float3 at;           // metres
    public float3 x, y, z;      // what a step of 1 along each axis there is in the world
    public bool lost;           // it has none: drops and stones only as roughness
};
public Home home_in_world(float3 at)
{
    Home h;
    h.at = at;
    h.x = float3(1, 0, 0);
    h.y = float3(0, 1, 0);
    h.z = float3(0, 0, 1);
    h.lost = false;
    return h;
}
public Home home_in_object(Instance i, float3 at)
{
    // The rows of `normal` are at right angles to the columns of `world`: turned
    // over and divided by the determinant it leads back.
    const float3x3 to = (float3x3)i.world, back = transpose((float3x3)i.normal);
    const float3 origin = float3(i.world[0].w, i.world[1].w, i.world[2].w);
    Home h;
    h.x = float3(to[0].x, to[1].x, to[2].x);
    h.y = float3(to[0].y, to[1].y, to[2].y);
    h.z = float3(to[0].z, to[1].z, to[2].z);
    const float determinant = dot(h.x, float3(i.normal[0].x, i.normal[1].x, i.normal[2].x));
    h.lost = !(abs(determinant) > 1e-12);           // flattened to a plane
    h.at = h.lost ? float3(0) : mul(back, at - origin) / determinant;
    return h;
}
// density: log2 of texture coordinates per metre. Rounded, so that triangles
// beside each other have the same grid.
public Home home_in_texture(float2 uv, float density, float3 tangent, float3 bitangent, float3 normal)
{
    Home h;
    // Without texture coordinates, or where they do not change, a whole stretch
    // would lie in one drop.
    h.lost = !(density > -10 && density < 10 && dot(tangent, tangent) > 1e-12 && dot(bitangent, bitangent) > 1e-12);
    h.at = h.lost ? float3(0) : float3(uv * exp2(-round(density)), 0);
    h.x = unit(tangent);
    h.y = unit(bitangent);
    h.z = normal;
    return h;
}

// ---- Patterns --------------------------------------------------------------------

// Three slow random numbers from 0 to 1, smooth in space: whole numbers at the
// corners of a grid of 1, and a smooth passage between them.
public float3 wet_noise(float3 at)
{
    const float3 low = floor(at), x = at - low, part = x * x * (3 - 2 * x);
    const int3 cell = int3(low);
    float3 sum = 0;
    for (uint i = 0; i < 8; ++i) {
        const int3 k = int3(i & 1, i >> 1 & 1, i >> 2);
        const float3 w = select(k == 1, part, 1 - part);
        sum += w.x * w.y * w.z * rain_random(cell.xz + k.xz, uint(cell.y + k.y) + 9000u);
    }
    return sum;
}

// book-begin: round
// Something round on a surface, a drop or the top of a stone. Space is a grid
// of cells with one ball in each, and where a ball cuts the surface there is a
// disc. No texture coordinates, no seams, on any curve, for one random place.
// The share of the surface that discs cover is the share of space that balls
// fill. (Delesse, 1847, for minerals in cut rock.)
// The grid stands askew, so that no wall or floor runs along it.
static const float3x3 ASKEW = float3x3(0.629205, -0.244045, 0.737931, 0.690527, 0.611312, -0.386614, -0.356755, 0.752821, 0.553161);
static const float SMALLEST = 0.28, LARGEST = 0.5;      // radius of the balls, in cells

// lean: from the middle of the disc outwards in the world, 1 long at its rim.
// swell: 1, less for discs that are smaller, as stones deeper under water.
// own: a slope along the surface that belongs to this one alone, up to 1 along each axis.
bool round_at(Home home, float size, uint kind, float chance, float swell, float3 facing, out float3 lean, out float3 own)
{
    lean = 0;
    own = 0;
    const float3 at = mul(ASKEW, home.at) / size, low = floor(at);
    const int3 cell = int3(low);
    const float3 place = rain_random(cell.xz, uint(cell.y) * 4 + kind), more = rain_random(cell.xz, uint(cell.y) * 4 + kind + 1);
    if (more.x >= chance) return false;
    const float radius = lerp(SMALLEST, LARGEST, more.y);
    const float3 off = mul(transpose(ASKEW), at - low - radius - (1 - 2 * radius) * place) * size;
    const float3 way = home.x * off.x + home.y * off.y + home.z * off.z;
    const float height = dot(way, facing);
    const float3 across = way - facing * height;
    const float disc2 = (radius * radius * size * size - height * height) * swell;
    if (!(dot(across, across) < disc2)) return false;
    lean = across / sqrt(disc2);
    const float3 askew = 2 * place - 1;
    own = home.x * askew.x + home.y * askew.y + home.z * askew.z;
    own -= facing * dot(own, facing);
    return true;
}
// The share of a surface under discs: the mean of 4/3 pi r^3.
static const float COVERED = 4.18879 * (LARGEST * LARGEST * LARGEST * LARGEST - SMALLEST * SMALLEST * SMALLEST * SMALLEST) / (4 * (LARGEST - SMALLEST));
// book-end: round

// ---- How wet ---------------------------------------------------------------------

struct Wetness {
    float soaked;               // how much water has got into what is porous
    float water;                // how much stands or runs on it
    float drops;                // how many hang on what is not
};
// Whether `grain` means stones. On paint, plastic and oilcloth it is the size of the largest drops; 0: as large as LARGE_DROPS.
bool has_stones(float porosity, float grain) { return grain > 0 && porosity > 0.5; }

// What wetness has to know of a surface.
public struct WetPlace {
    public float3 position, facing;     // in the world; the way it faces without the relief of a normal map
    public Home home;
    public float porosity, grain;       // of the material; grain: metres, size of its stones, or of the drops on what is not porous; below 0: sheltered wherever it goes
    public float smooth_around;         // roughness of the material within a few decimetres: puddles are painted into it
    public float footprint;             // metres that a pixel, or the cone of a ray, covers here; 0: a point
};

// book-begin: blown-in
// The share of the rain that gets to a place under a roof. Gusts carry it in,
// the further the higher the roof is, or the lintel of the door that it has to
// come through. `shift` moves the border, as a share of its distance.
float blown_in(RainSquare square, float y, float shift)
{
    const float lid = square_lid(square);
    if (y < lid && square_indoors(square)) return 0;
    const float reach = 0.1 + DRIFT * min((y < lid ? lid : square.height) - y, 8);
    return 1 - smoothstep(0.3 * reach, reach, square_shelter(square) + shift * reach);
}
// book-end: blown-in

// book-begin: wetness
Wetness wetness(Rain r, WetPlace p)
{
    Wetness wet = {};
    if (p.facing.y < -0.3) return wet;                      // rain does not come from below
    // A little in front of a wall is the ground before it.
    const float2 place = (p.position.xz + 0.06 * p.facing.xz - r.corner) * r.per_metre;
    if (!(all(place >= 0) && all(place < float2(r.size)))) return wet;
    const float2 from = max(place - 0.5, 0), part = frac(from);
    const uint2 low = min(uint2(from), r.size - 1), high = min(low + 1, r.size - 1);
    const float3 noise = wet_noise(p.home.at * 2.5);
    float reached = 0, above_ground = 0, foot = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint x = (i & 1) != 0 ? high.x : low.x, z = (i & 2) != 0 ? high.y : low.y;
        const float w = ((i & 1) != 0 ? part.x : 1 - part.x) * ((i & 2) != 0 ? part.y : 1 - part.y);
        const RainSquare square = r.squares[z * r.size.x + x];
        const float height = p.position.y - square.height;
        foot += w * square_foot(square);
        if (height > -0.03) {
            reached += w;
            above_ground += w * max(height, 0);
        } else {
            reached += w * blown_in(square, p.position.y, noise.x - 0.5);
            above_ground += w;
        }
    }
    if (r.mistake == kNoRoofs) reached = 1;
    reached *= r.wet;
    if (!(reached > 0)) return wet;                         // most of a street under roofs, and all rooms
    // Walls: spray at the foot, and streaks where water runs down.
    const float spray = 1 - smoothstep(0.1, 0.25 + 0.5 * noise.y, above_ground);
    const float level = r.mistake == kWallsLikeGround ? 1 : smoothstep(0.1, 0.6, p.facing.y);
    const float streak = level < 1 ? smoothstep(0.5, 0.75, wet_noise(p.home.at * float3(7, 0.45, 7)).x) : 0;
    // What soaks water up does so in blotches; stones of a street are wet all over.
    const float blotches = has_stones(p.porosity, p.grain) ? 1 : lerp(0.45, 1, smoothstep(0.35, 0.6, noise.y));
    wet.soaked = reached * lerp(max(spray, 0.8 * streak), blotches, level);
    // Level ground: water gathers in patches, by puddles, and at the foot of
    // kerbs and walls.
    const float slow = level > 0 ? wet_noise(p.home.at * 0.9 + 17).y : 0;
    const float gathers = noise.z * 0.6 + 0.4 * slow + 0.5 * saturate(1 - p.smooth_around / 0.42) + 0.25 * (1 - smoothstep(0.05, 0.35, foot));
    wet.water = reached * lerp(0.7 * streak, smoothstep(0.4, 0.8, gathers), level);
    wet.drops = reached * lerp(0.7, 1, level);
    return wet;
}
// book-end: wetness

// ---- What water does -------------------------------------------------------------

// A surface of which a share is round and the rest is flat, seen from so far
// away that they cannot be told apart: the roughness whose highlight is as
// bright in its middle as the two together. Square slopes add up; at the rim
// they are `lean`, on average over the disc half of its square.
float seen_from_afar(float flat, float round, float share, float lean)
{
    const float a = ggx_alpha(flat), b2 = ggx_alpha(round) * ggx_alpha(round) + 0.5 * lean * lean;
    return sqrt(sqrt(1 / ((1 - share) / (a * a) + share / b2)));
}

// book-begin: wetted
// Light that comes back out of the material meets the surface of the water
// from below, and part of it is sent down again and again: a geometric
// series. (Angstrom 1925; Lekner and Dorf, "Why some things are darker when
// wet", 1988.)
public float3 soaked_color(float3 color, uint mistake)
{
    return (1 - SENT_BACK) * color / (mistake == kLightLost ? float3(1) : 1 - SENT_BACK * color);
}

// Dry soil has no skin that mirrors (kBare in pbr.slang). Water on it is one.
void skin_of_water(inout Surface s, float reached, uint mistake)
{
    if (s.finish == kBare && reached > 0 && mistake != kStaysBare) s.finish = kSkin;
}

public void wetted(inout Surface s, Rain rain, WetPlace p)
{
    if (rain.mistake == kDropsStayBehind) p.home = home_in_world(p.position);
    if (rain.mistake == kDropsTooFine) p.footprint = 0;
    if (p.home.lost) p.footprint = 1;
    if (p.grain < 0 && rain.mistake != kNoHoods) return;
    const Wetness wet = wetness(rain, p);
    skin_of_water(s, wet.soaked + wet.water + wet.drops, rain.mistake);
    const float into = rain.mistake == kEverythingSoaks ? 1 : p.porosity * (1 - s.metallic);
    s.base_color = lerp(s.base_color, soaked_color(s.base_color, rain.mistake), wet.soaked * into);
    if (s.roughness <= 0.1) return;                         // a puddle, glass: as smooth as water already

    const float dry = s.roughness;
    float3 lean, own;
    if (has_stones(p.porosity, p.grain)) {
        // Water stands between the stones; where there is little, they are only
        // wet, and between them it is as dark and matt as before.
        const float size = 1.6 * p.grain, swell = 1 - 0.6 * wet.water, share = saturate(2 * COVERED * swell);
        const float between = lerp(dry, STANDING, wet.water), stone = lerp(dry, WET_STONE, wet.soaked);
        const float clear = 1 - smoothstep(0.25 * size, 0.7 * size, p.footprint);
        float near_by = between;
        if (clear > 0 && (round_at(p.home, size, 20000, 1, swell, p.facing, lean, own) || round_at(p.home, 0.8 * size, 30000, 1, swell, p.facing, lean, own))) {
            near_by = stone;
            // Broken stone is flat on top, a little askew, and falls off at its
            // rim. So few of them mirror the same lamp, and those that do flash.
            const float outwards = length(lean), rim = rain.mistake == kStonesLikeBeads ? outwards : smoothstep(0.75, 1, outwards);
            const float3 slope = lerp(STONES_TILT * own, STONES_LEAN / max(outwards, 1e-4) * lean, rim);
            s.n = normalize(s.n + clear * wet.soaked * slope);
        }
        s.roughness = min(dry, lerp(seen_from_afar(between, stone, share, STONES_FROM_AFAR), near_by, clear));
        return;
    }
    // Without stones: a film on what is porous, drops on what is not.
    s.roughness = min(dry, lerp(dry, lerp(RUNNING, STANDING, wet.water * smoothstep(0.5, 0.9, p.facing.y)), wet.water * into));
    const float on_top = wet.drops * (1 - p.porosity);
    if (!(on_top > 0)) return;
    const float share = COVERED * (LARGE_CHANCE + SMALL_CHANCE) * on_top, rinsed = lerp(s.roughness, RINSED * s.roughness, on_top);
    // Smaller drops are the same ones in a world that is larger by as much.
    const float finer = p.grain > 0 && rain.mistake != kOneSizeOfDrops ? LARGE_DROPS / p.grain : 1;
    Home home = p.home;
    home.at *= finer;
    const float2 clear = 1 - smoothstep(0.25 * float2(LARGE_DROPS, SMALL_DROPS), 0.7 * float2(LARGE_DROPS, SMALL_DROPS), p.footprint * finer);
    s.roughness = lerp(seen_from_afar(rinsed, STANDING, share, DROPS_LEAN), rinsed, clear.x);
    float seen = 0;
    if (clear.x > 0 && round_at(home, LARGE_DROPS, 40000, LARGE_CHANCE * on_top, 1, p.facing, lean, own)) seen = clear.x;
    else if (clear.y > 0 && round_at(home, SMALL_DROPS, 50000, SMALL_CHANCE * on_top, 1, p.facing, lean, own)) seen = clear.y;
    if (seen > 0) {
        s.roughness = lerp(s.roughness, STANDING, seen);
        s.n = normalize(s.n + DROPS_LEAN * seen * lean);
    }
}
// book-end: wetted

// book-begin: wetted-on-average
// The same for what a path meets after a bounce, where nobody sees single
// drops or patches, but their light must be right: one look at the map, and
// the mean of the noise instead of the noise. (BLOTCHES and STREAKS: of what
// `wetness` makes of it; the mean of `gathers` is again nearly a smoothstep.)
static const float BLOTCHES = 0.752, STREAKS = 0.272;

public void wetted_on_average(inout Surface s, Rain r, float3 position, float3 facing, float porosity, float grain)
{
    if (facing.y < -0.3 || (grain < 0 && r.mistake != kNoHoods)) return;
    const float2 place = (position.xz + 0.06 * facing.xz - r.corner) * r.per_metre;
    if (!(all(place >= 0) && all(place < float2(r.size)))) return;
    const uint2 at = min(uint2(place), r.size - 1);
    const RainSquare square = r.squares[at.y * r.size.x + at.x];
    const float height = position.y - square.height;
    const float reached = r.wet * (height > -0.03 || r.mistake == kNoRoofs ? 1 : blown_in(square, position.y, 0));
    if (!(reached > 0)) return;
    skin_of_water(s, reached, r.mistake);
    const float level = r.mistake == kWallsLikeGround ? 1 : smoothstep(0.1, 0.6, facing.y);
    const float spray = height > -0.03 ? 1 - smoothstep(0.1, 0.5, height) : 0;
    const float soaked = reached * lerp(max(spray, 0.8 * STREAKS), has_stones(porosity, grain) ? 1 : BLOTCHES, level);
    const float water = reached * lerp(0.7 * STREAKS, smoothstep(-0.24, 0.44, 0.05 + 0.25 * (1 - smoothstep(0.05, 0.35, square_foot(square)))), level);
    const float into = r.mistake == kEverythingSoaks ? 1 : porosity * (1 - s.metallic);
    s.base_color = lerp(s.base_color, soaked_color(s.base_color, r.mistake), soaked * into);
    if (s.roughness <= 0.1) return;
    const float dry = s.roughness;
    if (has_stones(porosity, grain)) {
        const float share = saturate(2 * COVERED * (1 - 0.6 * water));
        s.roughness = min(dry, seen_from_afar(lerp(dry, STANDING, water), lerp(dry, WET_STONE, soaked), share, STONES_FROM_AFAR));
        return;
    }
    s.roughness = min(dry, lerp(dry, lerp(RUNNING, STANDING, water * smoothstep(0.5, 0.9, facing.y)), water * into));
    const float on_top = reached * lerp(0.7, 1, level) * (1 - porosity);
    if (on_top > 0) s.roughness = seen_from_afar(lerp(s.roughness, RINSED * s.roughness, on_top), STANDING, COVERED * (LARGE_CHANCE + SMALL_CHANCE) * on_top, DROPS_LEAN);
}
// book-end: wetted-on-average
