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
    uint count;                 // in the first of a direction: how many there are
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
    float4 grid;                // xyz: corner of the first cell of light, w: cells per metre
    uint4 cells;                // xyz: how many along each axis
    uint4 options;              // x: number of the frame, y: most frames in the mean, zw: size of the depth picture
    SceneRef scene;
    float4* light;              // per cell; rgb: light, w: frames in the mean
    EnvironmentRef environment;
    LightListRef lights;
    Rain rain;
    Row* rows;                  // MOST_SQUARES for each direction, the closest first
    Splash* splashes;           // MOST_SPLASHES for each direction
    Drip* drips;                // of this frame, the closest first
    uint* drip_sectors;         // where the numbers of each sector of the compass begin, and behind that the numbers
    uint* drip_rows;            // MOST_DRIPS for each direction: how many, then their numbers
    float2 leans;               // with the wind: metres per metre of height
    uint first_direction, unused;   // cs_rain_rows begins with this one: the others are not in the picture
    uint4 near_first, near_count;   // the cells around the camera. Each has a turn once in near_first.w frames; this is number near_count.w
};
typealias Frame = ConstantBuffer<RainFrame, ScalarDataLayout>;
[[vk::binding(7, 1)]] Frame whole_frame;    // not behind an address, see fog.slang

[[vk::binding(0, 1)]] Texture2D<float> stored_depth;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;

static const uint TRIES = 2;            // places per cell whose turn it is, kRainTries
// In metres. FALLS / APART must be a whole number, and so many drops pass a
// place in a second: then all is as it was when the clock starts again.
static const float SQUARE = 0.3;        // one line of falling drops for each square of the ground
static const float APART = 1.0, FALLS = 8;
static const float STREAK = 0.22;       // how far a drop falls while the picture is taken
static const float DROP = 0.003;       // how wide it is
static const float FROM = 0.4, TO = 12; // how close and how far one sees single drops,
static const float CLEAR = 1.5;         // and from where on as clearly as they are: closer ones would be out of focus
static const uint MOST_SQUARES = 60;    // on a line of sight: TO / SQUARE * sqrt(2), and some more; kRainRows
static const uint DIRECTIONS = 4096;    // of the compass, kRainDirections
static const float HIDES = 0.8;        // of what is behind, in the middle of a streak wider than a pixel
static const float SHINES = 3;           // a drop is a lens: it shows lamps brighter than an even scatterer would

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

// book-begin: rain-light
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_rain_light(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    // Of eight cells in a row one has its turn, if near_first.w is 8, and in the next row it is another. Which one depends
    // on its place in the world, so that nobody is left out when the camera moves on. The last thread of a row may be one too many.
    const uint3 first = f.near_first.xyz, count = f.near_count.xyz;
    const uint every = max(f.near_first.w, 1), in_row = max((count.x + every - 1) / every, 1), row = id.x / in_row;
    const uint y = row / max(count.z, 1), z = row % max(count.z, 1);
    const uint skipped = (f.near_count.w + every - (first.x + 3 * (first.y + y) + 5 * (first.z + z)) % every) % every, x = skipped + id.x % in_row * every;
    if (x >= count.x || y >= count.y) return;
    const uint3 cell = first + uint3(x, y, z), cells = f.cells.xyz;
    const uint number = (cell.y * cells.z + cell.z) * cells.x + cell.x;
    const AirLight air = {f.scene, f.environment, f.to_sun, f.sun_light, 0, true, false};

    Random random = random_start(uint2(number, 78), f.options.x);
    float3 light = 0;
    for (uint i = 0; i < TRIES; ++i) {
        const float x = random_next(random), y = random_next(random);
        const float3 at = f.grid.xyz + (float3(cell) + float3(x, y, random_next(random))) / f.grid.w;
        const float3 up = float3(0, 1, 0);          // scattered evenly, any direction will do
        float3 one = sun_and_sky(world, air, at, up, random);
        one += lamp_at(world, air, f.lights, at, up, 0.5 / f.grid.w, f.rain.mistake, random);
        light += select(one > 0, min(one, 65000), float3(0));      // not a number: a comparison with it is false
    }
    const float4 past = f.light[number];
    const float frames = min(past.w, float(f.options.y) - 1) + 1;
    f.light[number] = float4(lerp(past.rgb, light / float(TRIES), 1 / frames), frames);
}

// Between the middles of the cells around a place.
float3 light_at(Frame f, float3 at)
{
    const float3 cells = float3(f.cells.xyz);
    const float3 place = clamp((at - f.grid.xyz) * f.grid.w - 0.5, float3(0), cells - 1);
    const uint3 low = min(uint3(place), max(f.cells.xyz, 2) - 2), high = min(low + 1, f.cells.xyz - 1);
    const float3 part = place - float3(low);
    float3 sum = 0;
    for (uint i = 0; i < 8; ++i) {
        const bool3 up = bool3((i & 1) != 0, (i & 2) != 0, (i & 4) != 0);
        const uint3 c = select(up, high, low);
        const float3 w = select(up, part, 1 - part);
        sum += w.x * w.y * w.z * f.light[(c.y * f.cells.z + c.z) * f.cells.x + c.x].rgb;
    }
    return sum;
}
// book-end: rain-light

// Rain that leans becomes upright if the whole world leans the other way.
float2 upright(float3 v) { return v.xz - whole_frame.leans * v.y; }
float pixel_angle(Frame f) { return 2 * length(f.view.down.xyz) / float(f.view.size.y); }    // roughly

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
    const uint direction = (f.first_direction + id.x) % DIRECTIONS;
    const float2 o = upright(f.view.camera.xyz), d = of_compass((float(direction) + 0.5) * (4.0 / DIRECTIONS));
    // f.rows[first + i], not a pointer to the first row that is kept: at that
    // Intel's compiler (Vulkan 1.4.348) crashes, and the program with it.
    const uint first = direction * MOST_SQUARES;
    // Two neighbouring directions are at most 2 * 4 / DIRECTIONS apart. A drop
    // is as wide as the widest pixel that may see it, which is the farthest.
    const float opens = 4.0 / DIRECTIONS, wide = max(pixel_angle(f) * TO, DROP);

    int2 square = int2(floor(o / SQUARE));
    const int2 onward = int2(d.x < 0 ? -1 : 1, d.y < 0 ? -1 : 1);
    const float2 speed = max(abs(d), 1e-9), each = SQUARE / speed;
    float2 next = ((float2(square) + float2(max(onward, 0))) * SQUARE - o) * float2(onward) / speed;
    float at = 0;
    uint count = 0;
    for (uint i = 0; i < MOST_SQUARES && at < TO; ++i) {
        const float3 random = rain_random(square, 0);
        const float2 line = (float2(square) + 0.1 + 0.8 * random.xy) * SQUARE - o;
        const float ahead = dot(line, d), beside = abs(line.x * d.y - line.y * d.x);
        if (random.z < f.rain.amount && ahead > 0 && beside < wide + opens * ahead) {
            f.rows[first + count].line = line;
            f.rows[first + count].square = (square.x & 0xffff) | (square.y << 16);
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
    f.rows[first].count = count;
    uint splashes = 0;
    if ((f.rain.parts & 2) != 0) splashes_along(f, direction, o, d, splashes);
    if ((f.rain.parts & 4) != 0) drips_along(f, direction, d, splashes);
    if (splashes == 0) f.splashes[direction * MOST_SPLASHES].bits = 0;
    else f.splashes[direction * MOST_SPLASHES].bits |= splashes << 24;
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
    const float t = float(s.bits & 0xffff) / 65536, width = max(pixel * distance, DROPLET);
    float share = 0;
    for (uint i = 0; i < SPRAY; ++i) {
        const float3 random = rain_random(int2(int(s.bits >> 16 & 255), int(i)), 70000);
        const float turn = 6.2831853 * random.x, outwards = lerp(0.10, 0.40, random.y), upwards = lerp(0.5, 1.25, random.z);
        const float height = upwards * t - (f.rain.mistake == kSprayHangs ? 0 : 0.5 * GRAVITY * t * t);
        if (height < 0) continue;
        const float3 place = float3(cos(turn) * outwards * t, height, sin(turn) * outwards * t);
        const float miss = length(at - float2(dot(place, right), dot(place, up)));
        if (miss < width) share += DROPLET * DROPLET / (width * width) * 1.5 * (1 - miss / width);
    }
    const float beyond = distance / SPLASH_TO;
    return HIDES * min(share, 1) * (1 - beyond * beyond);
}
// book-end: splashes

// book-begin: streak
// The drops of one row fall one after the other. How much of the pixel the one
// hides that is there now, and at what distance; 0: none. `d`: the line of
// sight seen from above, in rain made upright.
float streak(Frame f, Row row, float3 origin, float3 way, float2 d, float pixel, float seen, out float distance)
{
    distance = dot(row.line, d) / dot(d, d);
    if (!(distance > FROM && distance < seen)) return 0;
    const float width = max(pixel * distance, DROP), miss = length(distance * d - row.line);
    if (miss >= width) return 0;

    // How far along the row that is. A drop thinner than a pixel hides as much
    // of it as it is wide.
    const int2 square = int2((row.square << 16) >> 16, row.square >> 16);
    const float3 random = rain_random(square, 0);
    const float y = origin.y + distance * way.y;
    const float clock = f.rain.mistake == kRainStands ? 0 : f.rain.clock;
    const float place = (y + FALLS * clock) / APART + 7 * random.x + 3 * random.y;
    const float along = frac(place) * (APART / STREAK);
    if (along >= 1) return 0;
    const float2 falls = upright(origin) + row.line + f.leans * y;
    if (f.rain.mistake != kThroughRoofs && !open_to_sky(f.rain, float3(falls.x, y, falls.y))) return 0;
    const float each = rain_random(square, 1 + (uint(int(floor(place))) & 1023)).x;       // not all drops are alike
    const float thin = f.rain.mistake == kAlwaysWide ? 1 : DROP / width;
    const float beyond = distance / TO;
    return HIDES * thin * (1 - miss / width) * 4 * along * (1 - along) * (0.35 + 0.65 * each) * smoothstep(FROM, CLEAR, distance) *
           (1 - beyond * beyond);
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
    return miss < width ? HIDES * share * (drop / width) * (1 - miss / width) * smoothstep(0.2, 0.8, distance) * (1 - beyond * beyond) : 0;
}
// book-end: string

// book-begin: rain-mix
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
    const uint first = direction * MOST_SQUARES, count = min(f.rows[first].count, MOST_SQUARES);
    const float wide = pixel_angle(f);
    float3 light = 0;
    float through = 1;
    for (uint i = 0; i < count && (f.rain.parts & 1) != 0; ++i) {
        float distance;
        const float hides = streak(f, f.rows[first + i], origin, way, d, wide, seen, distance);
        if (hides > 0) {
            light += through * hides * SHINES * light_at(f, origin + distance * way);
            through *= 1 - hides;
        }
    }
    if ((f.rain.parts & 4) != 0 && dot(way.xz, way.xz) > 1e-8) {
        const uint first_drip = min(uint(compass(way.xz) * (DIRECTIONS / 4)), DIRECTIONS - 1) * MOST_DRIPS, drips = min(f.drip_rows[first_drip], MOST_DRIPS - 1);
        for (uint i = 1; i <= drips; ++i) {
            float distance;
            const float hides = string_of_drops(f, f.drips[f.drip_rows[first_drip + i]], origin, way, wide, seen_drips, distance);
            if (hides > 0) {
                light += through * hides * SHINES * light_at(f, origin + distance * way);
                through *= 1 - hides;
            }
        }
    }
    if ((f.rain.parts & 6) != 0) {
        const uint first_splash = direction * MOST_SPLASHES, splashes = min(f.splashes[first_splash].bits >> 24, MOST_SPLASHES);
        for (uint k = 0; k < splashes; ++k) {
            float distance;
            const float hides = spray(f, f.splashes[first_splash + k], way, wide, seen, distance);
            if (hides > 0) {
                light += through * hides * SHINES * light_at(f, origin + distance * way);
                through *= 1 - hides;
            }
        }
    }
    if (through == 1) return;
    const float4 lit = hdr[pixel];
    light += lit.rgb * through;
    hdr[pixel] = round_to_half(float4(select(light > 0, min(light, 65000), float3(0)), lit.a));
}
// book-end: rain-mix
