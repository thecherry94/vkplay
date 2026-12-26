// Steam over a pot (base/steam.h). Two things with nothing in common:
//
//   how dense it is   changes all the time and has fine detail, but needs no
//                     rays. Every pixel of the picture walks through it itself,
//                     in steps that depend on nothing random.
//   how bright it is  needs rays, but hardly changes, because lamps and walls
//                     stay where they are. So the light is kept in the world, in
//                     a small box of cells around each plume, as a mean of many
//                     frames. However the camera moves, nothing has to be found
//                     again in an earlier picture.
import air_light;
import environment;
import fog_medium;
import gbuffer;
import half_float;
import lights;
import random;
import raytrace;
import scene_data;
import steam_column;

static const uint MAX_PLUMES = 8;           // kMaxPlumes in base/steam.h
static const uint3 CELLS = uint3(4, 16, 4); // of one plume, kSteamCells
static const uint CELLS_PER_PLUME = 256;
static const uint SHARES = 4, TRIES = 4;    // kSteamShares, kSteamTries: threads per cell, places for each

// Must match SteamFrame in base/steam.h.
struct SteamFrame {
    ViewRays view;
    float4 to_sun, sun_light;   // as in PathLight
    float4 fog;                 // x: density at height 0, y: 1 / height, z: forward, for fog and steam, w: 1 = there is a past
    uint4 options;              // x: number of the frame, y: whose light is looked for, see plume_of; z: plumes, w: deliberate mistake
    SceneRef scene;
    float4* light;              // per cell; rgb: light turned towards the camera, w: frames in the mean.
                                // Behind that, this frame's: SHARES for each cell
    EnvironmentRef environment;
    LightListRef lights;
    Plume plumes[MAX_PLUMES];
};
typealias Frame = ConstantBuffer<SteamFrame, ScalarDataLayout>;
[[vk::binding(8, 1)]] Frame whole_frame;    // not behind an address, see fog.slang

[[vk::binding(0, 1)]] Texture2D<float> stored_depth;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] Texture2D<float4> fog_light;      // the fog's, a quarter of the pixels; not read without fog

// Deliberate mistakes (--set break=N).
static const uint kThroughWalls = 151, kFogForgotten = 152, kSteamStands = 153;     // the last is made in steam.cpp

// Not every plume has a turn in every frame (steam_turns in base/steam.cpp). The threads are shared
// out among those that have one.
uint plume_of(Frame f, uint turn) { return f.options.y >> (3 * turn) & 7; }

// book-begin: steam-light
// A share of one cell. Any place in the cell will do, new ones each time.
// Four threads for each cell, because a GPU has far more of them than there are
// cells: a few threads with many rays each would keep the rest waiting.
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_steam_light(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    const uint number = id.x / SHARES, plume = plume_of(f, number / CELLS_PER_PLUME), rest = number % CELLS_PER_PLUME;
    const uint3 cell = uint3(rest % CELLS.x, rest / (CELLS.x * CELLS.z), rest / CELLS.x % CELLS.z);
    const Plume p = f.plumes[plume];
    const AirLight air = {f.scene, f.environment, f.to_sun, f.sun_light, f.fog.z, true, false};

    Random random = random_start(uint2((plume * CELLS_PER_PLUME + rest) * SHARES + id.x % SHARES, 77), f.options.x);
    float3 light = 0;
    for (uint i = 0; i < TRIES; ++i) {
        const float x = random_next(random), y = random_next(random);
        const float3 share = (float3(cell) + float3(x, y, random_next(random))) / float3(CELLS), at = steam_place(p, share);
        const float half_cell = steam_widest(p, share.y) / float(CELLS.x);
        const float3 way = normalize(at - f.view.camera.xyz);
        float3 one = sun_and_sky(world, air, at, way, random);
        // These first: the ray to the other lamps has most to remember, and need not remember the place for one more.
        one += free_lamp_at(world, air, f.lights.free, at, way, half_cell, f.options.w, random);
        one += lamp_at(world, air, f.lights, at, way, half_cell, f.options.w, random);
        light += select(one > 0, min(one, 65000), float3(0));      // not a number: a comparison with it is false
    }
    f.light[MAX_PLUMES * CELLS_PER_PLUME + id.x] = float4(light / float(TRIES), 0);
}

// The mean with earlier frames.
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_steam_remember(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    const uint plume = plume_of(f, id.x / CELLS_PER_PLUME), number = plume * CELLS_PER_PLUME + id.x % CELLS_PER_PLUME;
    float3 now = 0;
    for (uint i = 0; i < SHARES; ++i) now += f.light[MAX_PLUMES * CELLS_PER_PLUME + id.x * SHARES + i].rgb / float(SHARES);
    const float4 past = f.fog.w > 0 && f.plumes[plume].more.z > 1 ? f.light[number] : float4(0);
    const float frames = min(past.w, f.plumes[plume].more.z - 1) + 1;
    f.light[number] = float4(lerp(past.rgb, now, 1 / frames), frames);
}

// The light at a place, between the middles of the cells around it.
float3 light_in(Frame f, uint plume, float3 at)
{
    const Plume p = f.plumes[plume];
    const float3 place = clamp(steam_share(p, at) * float3(CELLS) - 0.5, float3(0), float3(CELLS) - 1);
    const uint3 low = min(uint3(place), CELLS - 2);
    const float3 part = place - float3(low);
    float3 sum = 0;
    for (uint i = 0; i < 8; ++i) {
        const uint3 o = uint3(i & 1, i >> 1 & 1, i >> 2), c = low + o;
        const float3 w = select(o == 1, part, 1 - part);
        sum += w.x * w.y * w.z * f.light[plume * CELLS_PER_PLUME + c.y * CELLS.x * CELLS.z + c.z * CELLS.x + c.x].rgb;
    }
    return sum;
}
// book-end: steam-light

// book-begin: steam-mix
// Into the finished picture, the nearest plume first, until nothing behind can
// be seen any more. In front of a plume lies fog, and it keeps its light; what the
// plume hides are the fog behind it and the surface. What it adds is dimmed by
// the fog in front.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_steam(uint3 id : SV_DispatchThreadID)
{
    const Frame f = whole_frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f.view.size.xy)) return;
    const float3 ray = view_ray(pixel, f.view), origin = f.view.camera.xyz;
    const float metres = length(ray), stored = stored_depth.Load(int3(int2(pixel), 0));
    const float3 way = ray / metres;
    const float seen = stored > 0 && f.options.w != kThroughWalls ? metres * f.view.camera.w / stored : 10000;

    float2 crossings[MAX_PLUMES];
    const uint count = min(f.options.z, MAX_PLUMES);
    uint left = 0;                      // one bit for each plume that is still to come
    for (uint i = 0; i < count; ++i) {
        crossings[i] = steam_crossing(f.plumes[i], origin, way, seen);
        if (crossings[i].x < crossings[i].y) left |= 1u << i;
    }
    if (left == 0) return;

    const Medium fog = {f.fog.x, f.fog.y};
    const int2 last = int2((f.view.size.xy + 1) / 2) - 1;
    const float3 in_fog = f.fog.x > 0 ? fog_light.Load(int3(min(int2(pixel / 2), last), 0)).rgb : float3(0);
    float3 light = 0;
    float through = 1;                  // share of what lies behind that can be seen
    for (uint n = 0; n < count && left != 0 && through > 0.004; ++n) {
        uint next = 0;
        float nearest = 1e30;
        for (uint i = 0; i < count; ++i) {
            if ((left >> i & 1) != 0 && crossings[i].x < nearest) {
                nearest = crossings[i].x;
                next = i;
            }
        }
        left &= ~(1u << next);
        const Plume p = f.plumes[next];
        for (uint part = 0; part < STEAM_PARTS && through > 0.004; ++part) {
            const SteamPart s = steam_part(p, origin, way, crossings[next], part);
            if (!(s.depth > 0)) continue;
            const float hides = opacity(s.depth);
            const float before = f.fog.x > 0 && f.options.w != kFogForgotten
                                     ? opacity(optical_depth(fog, origin.y, way.y, s.distance)) : 0;     // what the fog in front hides
            const float3 shines = light_in(f, next, origin + s.distance * way);
            light += through * hides * (in_fog * before + shines * (1 - before));
            through *= 1 - hides;
        }
    }
    if (through == 1) return;
    const float4 lit = hdr[pixel];
    light += lit.rgb * through;
    hdr[pixel] = round_to_half(float4(select(light > 0, min(light, 65000), float3(0)), lit.a * through));     // alpha as in fog.slang
}
// book-end: steam-mix
