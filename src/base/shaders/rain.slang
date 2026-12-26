// Rain that falls (base/rain.h): streaks in front of the finished picture.
//
//   cs_rain_light  the light in the air, for a coarse grid of cells in the world.
//                  Drops scatter it evenly, so it does not depend on the camera,
//                  and a mean over many frames has nothing to forget.
//   cs_rain_rows   which drops one may meet in each direction of the compass.
//                  They fall in rows, one row for each square of the ground,
//                  and which rows a line of sight passes does not depend on how
//                  high it looks. So this is found out once for all pixels
//                  above each other.
//                  Also which splashes: where drops have just landed. And the
//                  strings of drops that fall from edges (drips.slang).
//   cs_rain        for every pixel of the output the drops its line of sight
//                  passes. No particles and no memory: where a drop is follows
//                  from its square and from the clock.
import air_light;
import drips;
import environment;
import gbuffer;
import half_float;
import lights;
import rain_data;
import rain_rings;
import random;
import raytrace;
import scene_data;

// A row of falling drops that passes close to a direction.
struct Row {
    float2 line;                // where it falls, from the camera, in metres along x and z
    int square;                 // x: lower 16 bits, z: upper 16
    float phase;                // where in the row its first drop is
};
// Where a drop has just hit something close to a direction.
struct Splash {
    float3 from_camera;         // metres
    uint bits;                  // when, in 1/65536 s; from bit 16 its own number; from 24, in the first of a direction, how many there are
};
// Must match RainFrame in base/rain.h.
struct RainFrame {
    ViewRays view;              // at output size
    float4 to_sun, sun_light;   // as in PathLight
    float4 grid;                // xyz: number of the first cell of light along each axis of the world, w: cells per metre
    uint4 cells;                // xyz: how many along each axis, w: the first one whose turn it is
    uint4 options;              // x: number of the frame, y: most frames in the mean, zw: size of the depth picture
    SceneRef scene;
    float4* light;              // two per cell; rgb: light, w: frames in the mean; xyz: from where, times its brightness, w: which cell of the world this is
    EnvironmentRef environment;
    LightListRef lights;
    Rain rain;
    Row* rows;                  // MOST_ROWS for each direction, the closest first; the last one is further away than anything
    Splash* splashes;           // MOST_SPLASHES for each direction
    Drip* drips;                // of this frame, the closest first
    uint* drip_sectors;         // where the numbers of each sector of the compass begin, and behind that the numbers
    uint* drip_rows;            // MOST_DRIPS for each direction: how many, then their numbers
    float2 leans;               // with the wind: metres per metre of height
};
typealias Frame = ConstantBuffer<RainFrame, ScalarDataLayout>;
[[vk::binding(7, 1)]] Frame whole_frame;    // not behind an address, see fog.slang

[[vk::binding(0, 1)]] Texture2D<float> stored_depth;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;

static const uint TRIES = 2;            // places per cell whose turn it is, kRainTries
// In metres. FALLS * PER_METRE drops pass a place in a second. That is a whole
// number: then all is as it was when the clock starts again.
static const float SQUARE = 0.25;       // one line of falling drops for each square of the ground
static const float PER_METRE = 3, FALLS = 8;    // so many in a line
static const float EXPOSURE = 1.0 / 48; // seconds: a film camera takes 24 pictures a second, and is open half of the time
static const float STREAK = FALLS * EXPOSURE;   // how far a drop falls while the picture is taken
static const float DROP = 0.003;        // how wide it is
static const float SWAY = 0.008;        // from its top to its end a streak moves aside by up to half of this: air is never calm
static const float FROM = 0.4, TO = 12; // how close and how far one sees single drops,
static const float NEAREST_END = 7;     // where the first rows of drops are lost,
static const float CLEAR = 1.5;         // and from where on as clearly as they are
static const float LENS = 0.006, FOCUS = 4;     // how wide the opening of the camera is, and how far away what it sees sharply; closer drops are blurred
static const uint STEPS = 74;           // squares on a line of sight: TO / SQUARE * sqrt(2), and some more
static const uint MOST_ROWS = STEPS + 1;        // kRainRows
static const uint DIRECTIONS = 8192;    // of the compass, kRainDirections
// How much of what is behind it a streak wider than a pixel hides in its middle, and how much light it adds
// there, as a share of the light that arrives. Two things: a drop passes too quickly to hide much, but it is a
// lens, and in front of a dark wall one sees the lamps in it. A drop of 3 mm covers a place for DROP / STREAK, 1.8 %
// of the time, and in a cubic metre of heavy rain fall some 700 drops of more than a millimetre. Ours has 48, so
// each stands for many.
static const float HIDES = 0.12, SHINES = 1.1;
static const float STRING_HIDES = 0.3, STRING_SHINES = 0.8;     // of drops from edges: larger, and one behind the other
static const float SPRAY_HIDES = 0.3, SPRAY_SHINES = 1.0;       // and of what flies up where one lands

// Splashes: a drop breaks into SPRAY droplets that fly up and outwards. In
// metres and seconds; none is in the air for longer than LANDED.
static const uint MOST_SPLASHES = 10, SPRAY = 7;         // kRainSplashes
static const float SPLASH_TO = 8, DROPLET = 0.003, REACHES = 0.11, LANDED = 0.26, GRAVITY = 9.81;

static const uint MOST_DRIPS = 16;       // four times kDripRows; one of them says how many
static const uint SECTORS = 256;        // kDripSectors
static const float DRIPS_TO = 14;       // kDripsSeenTo

// Deliberate mistakes (--set break=N): falls through roofs; stands still;
// streaks as bright however thin they are; seen through walls.
static const uint kThroughRoofs = 200, kRainStands = 201, kAlwaysWide = 202, kRainThroughWalls = 203;
// Droplets of a splash that do not fall back; splashes on what is not there any more.
static const uint kSprayHangs = 217, kSplashesOnNothing = 218;
// The light of a cell that has been left behind is taken for that of the one in its place; drops scatter light
// to all sides instead of being lenses; close drops are as sharp as all others.
static const uint kLightLeftBehind = 680, kNoLens = 681, kAllSharp = 682;

// book-begin: rain-light
// The cells lie around the camera. One that is left behind makes room for one that
// comes into reach on the other side, and the rest stay where they are in the world.
// The rest of a division by the number of cells. Of a negative number a card may make what it likes (OpSRem), so there
// are none: nobody gets as far as 2^24 times all the cells.
uint3 wrapped(int3 cell, uint3 cells) { return (uint3(cell) + (cells << 24)) % cells; }
float3 sensible(float3 light) { return select(light > 0, min(light, 65000), float3(0)); }

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_rain_light(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    const uint3 cells = f.cells.xyz;
    const uint count = cells.x * cells.y * cells.z;
    if (count == 0) return;
    const uint number = (f.cells.w + id.x) % count;
    const int3 slot = int3(int(number % cells.x), int(number / (cells.x * cells.z)), int(number / cells.x % cells.z));
    const int3 first = int3(f.grid.xyz), cell = first + int3(wrapped(slot - first, cells));
    const AirLight air = {f.scene, f.environment, f.to_sun, f.sun_light, 0, true, false};

    Random random = random_start(uint2(number, 78), f.options.x);
    float3 light = 0, from = 0;
    for (uint i = 0; i < TRIES; ++i) {
        const float x = random_next(random), y = random_next(random);
        const float3 at = (float3(cell) + float3(x, y, random_next(random))) / f.grid.w;
        const float3 up = float3(0, 1, 0);          // scattered evenly, any direction will do
        // Added up at once: whatever waits for the next ray has to be remembered (tools/measure/live.py). A comparison with
        // what is not a number is false.
        light += sensible(sun_and_sky(world, air, at, up, random, from));
        // As if no lamp were closer than a cell is wide: one drop beside it must not outshine it.
        // Lamps that travel first: the ray to the others has most to remember, and need not remember the place for one more.
        light += sensible(free_lamp_at(world, air, f.lights.free, at, up, 1 / f.grid.w, f.rain.mistake, random, from));
        light += sensible(lamp_at(world, air, f.lights, at, up, 1 / f.grid.w, f.rain.mistake, random, from));
    }
    from = select(abs(from) < 65000, from, float3(0));
    const float own = float((cell.x & 255) | (cell.y & 255) << 8 | (cell.z & 255) << 16);
    const float4 past = f.light[2 * number], past_from = f.light[2 * number + 1];
    const float frames = past_from.w == own || f.rain.mistake == kLightLeftBehind && past.w > 0 ? min(past.w, float(f.options.y) - 1) + 1 : 1;
    f.light[2 * number] = float4(lerp(past.rgb, light / float(TRIES), 1 / frames), frames);
    f.light[2 * number + 1] = float4(lerp(past_from.xyz, from / float(TRIES), 1 / frames), own);
}

// The light that a drop shows whoever looks along `way`: of the cells it falls through, between the middles of two of
// them. From one column of cells to the next it jumps. Nobody sees that, for no drop lies on both sides. It is a lens and
// bends light by little: one sees in it what is behind it, and next to nothing of what is behind oneself. For light from
// all sides that makes no difference; before a single lamp a drop is 2.5 times as bright.
float3 light_at(Frame f, float3 at, float3 way)
{
    const int3 first = int3(f.grid.xyz), last = first + int3(f.cells.xyz) - 1;
    const float3 place = clamp(at * f.grid.w - float3(0, 0.5, 0), float3(first), float3(last));
    const int3 cell = int3(floor(place));
    const uint3 low = wrapped(cell, f.cells.xyz);
    const uint above = wrapped(min(cell + 1, last), f.cells.xyz).y, column = low.z * f.cells.x + low.x, layer = f.cells.z * f.cells.x;
    const uint a = 2 * (low.y * layer + column), b = 2 * (above * layer + column);
    const float part = place.y - float(cell.y);
    const float3 light = lerp(f.light[a].rgb, f.light[b].rgb, part), from = lerp(f.light[a + 1].xyz, f.light[b + 1].xyz, part);
    return light * max(1 + (f.rain.mistake == kNoLens ? 0 : 1.5) * dot(way, from) / max(brightness(light), 1e-9), 0.1);
}
// book-end: rain-light

// Rain that leans becomes upright if the whole world leans the other way.
float2 upright(float3 v) { return v.xz - whole_frame.leans * v.y; }
float pixel_angle(Frame f) { return 2 * length(f.view.down.xyz) / float(f.view.size.y); }    // roughly
// How far away the drops of a row are still seen: each row fades out in a distance of its own, so that there are fewer of them
// the further one looks, and none ever vanishes at once.
float reach_of(float phase) { return lerp(NEAREST_END, TO, frac(phase)); }
// How wide a drop is drawn: at least as wide as a pixel, and more if it is closer
// than what the camera sees sharply.
float drop_width(float pixel, float distance) { return max(pixel, DROP + (whole_frame.rain.mistake == kAllSharp ? 0 : LENS) * max(1 - distance / FOCUS, 0)); }
// The cosine of the steepest angle in the picture, up or down.
float steepest(Frame f)
{
    const float3 ahead = normalize(f.view.ahead.xyz);
    const float up = abs(ahead.y), level = sqrt(max(1 - up * up, 0)), half = length(f.view.down.xyz) / length(f.view.forward.xyz);
    return max((level - up * half) / sqrt(1 + half * half), 0.01);
}

// book-begin: rain-rows
// The compass from 0 to 4, by the corners of a square instead of angles: no
// sines, and the steps are even enough.
float2 of_compass(float turn)
{
    const float side = frac(turn);
    const uint quarter = uint(turn) & 3;
    const float2 d = float2(1 - side, side);
    return normalize(quarter == 0 ? d : quarter == 1 ? float2(-d.y, d.x) : quarter == 2 ? -d : float2(d.y, -d.x));
}
float compass(float2 d)
{
    const float share = abs(d.y) / (abs(d.x) + abs(d.y));
    if (d.y >= 0) return d.x > 0 ? share : 2 - share;
    return d.x < 0 ? 2 + share : 4 - share;
}

// From square to square of the ground, as a walker over tiles. (Amanatides
// and Woo, "A Fast Voxel Traversal Algorithm for Ray Tracing", 1987.)
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_rain_rows(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    if (id.x >= DIRECTIONS) return;
    const float2 o = upright(f.view.camera.xyz), d = of_compass((float(id.x) + 0.5) * (4.0 / DIRECTIONS));
    // f.rows[first + i], not a pointer to the first row that is kept: at that
    // Intel's compiler (Vulkan 1.4.348) crashes, and the program with it.
    const uint first = id.x * MOST_ROWS;
    // Two neighbouring directions are at most 2 * 4 / DIRECTIONS apart. A drop is as wide as the widest pixel that
    // may see it. That one looks up or down the most: to be as far from there as seen from above it goes the longest way.
    const float opens = 4.0 / DIRECTIONS, angle = pixel_angle(f), longest = 1.1 / steepest(f);

    int2 square = int2(floor(o / SQUARE));
    const int2 onward = int2(d.x < 0 ? -1 : 1, d.y < 0 ? -1 : 1);
    const float2 speed = max(abs(d), 1e-9), each = SQUARE / speed;
    float2 next = ((float2(square) + float2(max(onward, 0))) * SQUARE - o) * float2(onward) / speed;
    float at = 0;
    uint count = 0;
    for (uint i = 0; i < STEPS && at < TO; ++i) {
        const float3 random = rain_random(square, 0);
        const float2 line = (float2(square) + 0.1 + 0.8 * random.xy) * SQUARE - o;
        const float ahead = dot(line, d), beside = abs(line.x * d.y - line.y * d.x);
        const float phase = 7 * random.x + 3 * random.y;
        if (random.z < f.rain.amount && ahead > 0 && ahead < 1.1 * reach_of(phase) && beside < drop_width(angle * min(ahead * longest, TO), 0.9 * ahead) + 0.25 * SWAY + opens * ahead) {
            f.rows[first + count].line = line;
            f.rows[first + count].square = (square.x & 0xffff) | (square.y << 16);
            f.rows[first + count].phase = phase;
            ++count;
        }
        if (next.x < next.y) {
            at = next.x;
            next.x += each.x;
            square.x += onward.x;
        } else {
            at = next.y;
            next.y += each.y;
            square.y += onward.y;
        }
    }
    f.rows[first + count].line = d * 1e6;
    uint splashes = 0;
    if ((f.rain.parts & 2) != 0) splashes_along(f, id.x, o, d, splashes);
    if ((f.rain.parts & 4) != 0) drips_along(f, id.x, d, splashes);
    if (splashes == 0) f.splashes[id.x * MOST_SPLASHES].bits = 0;
    else f.splashes[id.x * MOST_SPLASHES].bits |= splashes << 24;
}
// book-end: rain-rows

// book-begin: splashes
// Whether the camera sees the place, and something is there: what has moved
// away since the map was made catches no drops where it was.
bool in_sight(Frame f, float3 from_camera)
{
    if (f.rain.mistake == kSplashesOnNothing) return true;
    const ViewRays view = f.view;
    const float ahead = dot(from_camera, view.ahead.xyz);
    if (!(ahead > 0.1)) return false;
    const float3 off = from_camera / ahead - view.forward.xyz;
    const float2 at = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz), dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz)) * 0.5 + 0.5;
    if (!(all(at >= 0) && all(at < 1))) return false;
    const float stored = stored_depth.Load(int3(int2(at * float2(f.options.zw)), 0));
    return stored > 0 && abs(view.camera.w / stored - ahead) < 0.05 + 0.04 * ahead;
}

void note_splash(Frame f, uint direction, float2 d, float3 at, float seconds, uint own, inout uint count)
{
    const float3 there = at - f.view.camera.xyz;
    const float2 line = upright(there);
    const float ahead = dot(line, d), sideways = abs(line.x * d.y - line.y * d.x);
    if (count >= MOST_SPLASHES || !(ahead > 0 && ahead < SPLASH_TO && sideways < REACHES + ahead * 4.0 / DIRECTIONS) || !in_sight(f, there)) return;
    const uint slot = direction * MOST_SPLASHES + count;
    f.splashes[slot].from_camera = there;
    f.splashes[slot].bits = min(uint(seconds * 65536), 65535) | own << 16;
    ++count;
}

// The drops that have just landed near a direction: the same that make rings
// (rain_rings.slang), on whatever is highest there. A line of sight crosses a
// column of squares in one or two of them; with what reaches in from beside it
// and the slant of the rain, three are enough.
void splashes_along(Frame f, uint direction, float2 o, float2 d, inout uint count)
{
    const bool by_x = abs(d.x) >= abs(d.y);
    const float slope = by_x ? d.y / d.x : d.x / d.y;
    const float2 from = o / WATER_SQUARE;
    const int step = (by_x ? d.x : d.y) < 0 ? -1 : 1;
    const uint columns = uint(SPLASH_TO / WATER_SQUARE) + 2;
    for (uint i = 0; i < columns; ++i) {
        const int column = int(floor(by_x ? from.x : from.y)) + step * int(i);
        const float crosses = (by_x ? from.y : from.x) + (float(column) + 0.5 - (by_x ? from.x : from.y)) * slope;
        for (int beside = -1; beside <= 1; ++beside) {
            const int other = int(floor(crosses)) + beside;
            const int2 square = by_x ? int2(column, other) : int2(other, column);
            for (uint which = 0; which < DROPS; ++which) {
                float2 middle;
                float seconds;
                uint own;
                if (count >= MOST_SPLASHES || !drop_landed(f.rain, square, which, middle, seconds, own) || seconds >= LANDED) continue;
                const float height = highest_at(f.rain, middle);
                note_splash(f, direction, d, float3(middle.x, height, middle.y), seconds, own, count);
            }
        }
    }
}

// What falls from edges: which strings a direction passes, and their splashes.
void drips_along(Frame f, uint direction, float2 d, inout uint splashes)
{
    const uint first = direction * MOST_DRIPS;
    const float3 eye = f.view.camera.xyz;
    const float opens = 4.0 / DIRECTIONS, wide = pixel_angle(f);
    uint count = 0;
    const uint sector = direction / (DIRECTIONS / SECTORS), from = f.drip_sectors[sector], to = min(f.drip_sectors[sector + 1], from + 512);
    for (uint k = from; k < to; ++k) {
        const uint number = f.drip_sectors[SECTORS + 1 + k];
        const Drip drip = f.drips[number];
        const float2 line = drip.from.xz - eye.xz;          // these fall straight down, whatever the wind
        const float ahead = dot(line, d), beside = abs(line.x * d.y - line.y * d.x);
        if (ahead > 0 && beside < max(wide * ahead, 1.2 * DRIP) + opens * ahead && count + 1 < MOST_DRIPS) f.drip_rows[first + ++count] = number;
        if (ahead > SPLASH_TO + 0.5 || beside > 2 * REACHES + opens * ahead) continue;
        for (uint before = 0; before < LANDING; ++before) {
            float seconds;
            uint own;
            if (drip_landed(f.rain, drip, before, LANDED, seconds, own)) note_splash(f, direction, d, float3(drip.from.x, drip.lands, drip.from.z), seconds, own, splashes);
        }
    }
    f.drip_rows[first] = count;
}

// How much of the pixel the droplets hide that fly there now.
float spray(Frame f, Splash s, float3 way, float pixel, float seen, out float distance)
{
    distance = dot(s.from_camera, way);
    if (!(distance > FROM && distance < SPLASH_TO && distance < seen + 0.03)) return 0;
    const float3 off = way * distance - s.from_camera;
    if (dot(off, off) > REACHES * REACHES) return 0;
    // In the plane through the splash that faces the pixel.
    const float3 right = normalize(float3(-way.z, 0, way.x)), up = cross(right, way);
    const float2 at = float2(dot(off, right), dot(off, up));
    const float until = float(s.bits & 0xffff) / 65536, since = max(until - EXPOSURE, 0), width = max(pixel * distance, DROPLET);
    float share = 0;
    for (uint i = 0; i < SPRAY; ++i) {
        const float3 random = rain_random(int2(int(s.bits >> 16 & 255), int(i)), 70000);
        const float turn = 6.2831853 * random.x, outwards = lerp(0.10, 0.40, random.y), upwards = lerp(0.5, 1.25, random.z);
        const float falls = f.rain.mistake == kSprayHangs ? 0 : 0.5 * GRAVITY;
        if (upwards < falls * until) continue;                  // it has fallen back
        // From where to where it flies while the picture is taken.
        const float3 aside = float3(cos(turn), 0, sin(turn)) * outwards;
        const float2 across = float2(dot(aside, right), dot(aside, up));
        const float2 a = across * since + float2(0, up.y * (upwards - falls * since) * since), b = across * until + float2(0, up.y * (upwards - falls * until) * until);
        const float2 way_of_it = b - a;
        const float metres = length(way_of_it), miss = length(at - a - way_of_it * saturate(dot(at - a, way_of_it) / max(metres * metres, 1e-9)));
        if (miss < width) share += DROPLET * DROPLET / (width * (width + metres)) * 1.5 * (1 - miss / width);
    }
    const float beyond = distance / SPLASH_TO;
    return min(share, 1) * (1 - beyond * beyond);
}
// book-end: splashes

// book-begin: streak
// The drops of one row fall one after the other. How much of the one that is there
// now the pixel sees, from 0 to 1. `d`: the line of sight seen from above, in rain
// made upright, one metre of it.
float streak(Frame f, Row row, float distance, float3 origin, float3 way, float2 d, float pixel, float seen)
{
    const float reach = reach_of(row.phase);
    if (!(distance > FROM && distance < min(seen, reach))) return 0;
    const float width = drop_width(pixel * distance, distance), aside = row.line.x * d.y - row.line.y * d.x;
    if (abs(aside) >= width + 0.25 * SWAY) return 0;

    // How far along the row that is.
    const int2 square = int2((row.square << 16) >> 16, row.square >> 16);
    const float y = origin.y + distance * way.y;
    const float clock = f.rain.mistake == kRainStands ? 0 : f.rain.clock;
    const float place = (y + FALLS * clock) * PER_METRE + row.phase;
    const float along = frac(place) / (PER_METRE * STREAK);
    if (along >= 1) return 0;
    const float2 own = rain_random(square, 1 + (uint(int(floor(place))) & 1023)).xy;       // not all drops are alike
    const float miss = abs(aside + SWAY * (own.y - 0.5) * (along - 0.5));
    if (miss >= width) return 0;
    const float2 falls = upright(origin) + row.line + f.leans * y;
    if (f.rain.mistake != kThroughRoofs && !open_to_sky(f.rain, float3(falls.x, y, falls.y))) return 0;
    // Many small ones, few large ones. A drop thinner than a pixel, or blurred, is fainter by as much as it is drawn too wide.
    const float size = 0.15 + 0.85 * own.x * own.x, thin = f.rain.mistake == kAlwaysWide ? 1 : DROP / width, beyond = distance / reach;
    return thin * (1 - miss / width) * 4 * along * (1 - along) * size * smoothstep(FROM, CLEAR, distance) * (1 - beyond * beyond);
}
// book-end: streak

// book-begin: string
// The same for a string of drops that fall from an edge.
float string_of_drops(Frame f, Drip d, float3 origin, float3 way, float pixel, float seen, out float distance)
{
    const float2 line = d.from.xz - origin.xz;
    distance = dot(line, way.xz) / dot(way.xz, way.xz);
    if (!(distance > 0.2 && distance < seen)) return 0;
    const float miss = length(distance * way.xz - line);
    if (miss >= max(pixel * distance, 1.2 * DRIP)) return 0;
    float drop;
    const float share = drip_at(f.rain, d, origin.y + distance * way.y, drop);
    const float width = max(pixel * distance, drop), beyond = distance / DRIPS_TO;
    return miss < width ? share * (drop / width) * (1 - miss / width) * smoothstep(0.2, 0.8, distance) * (1 - beyond * beyond) : 0;
}
// book-end: string

// book-begin: rain-mix
// What a pixel has met so far.
struct Met {
    float through;              // the share of what lies behind that can still be seen
    float shines;               // how much light has been added, as a share of what arrives there
    float most, distance;       // of the one that added most: how much, and where it is
    [mutating] void add(float share, float where, float hides, float adds)
    {
        const float more = through * share * adds;
        if (more > most) most = more, distance = where;
        shines += more;
        through *= 1 - share * hides;
    }
};

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_rain(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    const uint2 pixel = id.xy, size = f.view.size.xy, depths = f.options.zw;
    if (any(pixel >= size)) return;
    const float3 ray = view_ray(pixel, f.view), origin = f.view.camera.xyz;
    const float metres = length(ray);
    const float3 way = ray / metres;
    const float2 d = upright(way);
    if (!(dot(d, d) > 1e-8)) return;                                        // straight up or down: no streaks to be seen
    const float stored = stored_depth.Load(int3(int2(pixel * depths / size), 0));
    const float surface = stored > 0 && f.rain.mistake != kRainThroughWalls ? metres * f.view.camera.w / stored : TO, seen = min(surface, TO), seen_drips = min(surface, DRIPS_TO);

    const uint direction = min(uint(compass(d) * (DIRECTIONS / 4)), DIRECTIONS - 1);
    const uint first = direction * MOST_ROWS;
    const float wide = pixel_angle(f);
    const float longer = 1 / length(d);
    Met met = {1, 0, 0, 0};
    for (uint i = 0; i < MOST_ROWS && (f.rain.parts & 1) != 0; ++i) {
        const Row row = f.rows[first + i];
        const float distance = dot(row.line, d) * longer * longer;
        if (distance > seen + 1.5 * SQUARE * longer) break;         // so are all that follow
        const float share = streak(f, row, distance, origin, way, d * longer, wide, seen);
        if (share > 0) met.add(share, distance, HIDES, SHINES);
    }
    if ((f.rain.parts & 4) != 0 && dot(way.xz, way.xz) > 1e-8) {
        const uint first_drip = min(uint(compass(way.xz) * (DIRECTIONS / 4)), DIRECTIONS - 1) * MOST_DRIPS, drips = min(f.drip_rows[first_drip], MOST_DRIPS - 1);
        for (uint i = 1; i <= drips; ++i) {
            float distance;
            const float share = string_of_drops(f, f.drips[f.drip_rows[first_drip + i]], origin, way, wide, seen_drips, distance);
            if (share > 0) met.add(share, distance, STRING_HIDES, STRING_SHINES);
        }
    }
    if ((f.rain.parts & 6) != 0) {
        const uint first_splash = direction * MOST_SPLASHES, splashes = min(f.splashes[first_splash].bits >> 24, MOST_SPLASHES);
        for (uint k = 0; k < splashes; ++k) {
            float distance;
            const float share = spray(f, f.splashes[first_splash + k], way, wide, seen, distance);
            if (share > 0) met.add(share, distance, SPRAY_HIDES, SPRAY_SHINES);
        }
    }
    if (met.through == 1) return;
    // The light is asked for once, where the brightest drop is: a pixel hardly ever meets two that are worth telling
    // apart. Not in the middle between them, or a streak would change its light wherever a faint one crosses it.
    const float4 lit = hdr[pixel];
    const float3 light = lit.rgb * met.through + met.shines * light_at(f, origin + met.distance * way, way);
    hdr[pixel] = round_to_half(float4(select(light > 0, min(light, 65000), float3(0)), lit.a));
}
// book-end: rain-mix
