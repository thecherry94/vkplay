// Fog that light falls through (base/fog.h). Between the camera and a surface
// lies some fog; it hides part of the surface and shows, in its place, the
// light that arrives in the fog and is turned towards the camera. How much is
// hidden is known exactly for every pixel. The light needs rays, and is
// therefore found for one pixel in four, at one random place per frame:
//
//   cs_scatter    one point in the fog, a ray to the sun and one to the surroundings;
//                 another point and a ray to a lamp
//   cs_remember   the mean with earlier frames, which saw the same fog
//   cs_blur       the mean with neighbours who look through as much fog
//   cs_apply      into the picture, at its full size
//
// The light is kept as "seen through nothing but fog", before it is mixed
// with the surface. So it changes slowly from pixel to pixel, even across the
// edge of an object, and the edge stays sharp although the light is coarse.
import air_light;
import environment;
import fog_lamps;
import fog_medium;
import gbuffer;
import half_float;
import lights;
import random;
import raytrace;
import scene_data;
import sun_ray;

// Must match FogFrame in base/fog.h.
struct FogFrame {
    ViewRays view, previous;
    float4 moved;               // xyz: camera position now minus before
    float4 to_sun;              // xyz: unit vector, w: the sun's apparent radius, as a tangent
    float4 sun_light;           // rgb: light arriving from the sun, w: strength of the surroundings
    float4 medium;              // x: density at height 0, y: 1 / height, z: forward
    float4 switched;            // xyz: a lamp that has just been switched, w: so many metres around it forget; 0: none
    float4 room, room_axis;     // as in base/fog.h: the hall that the fog is in; room.w 0: all of the world
    uint4 options;              // x: number of the frame, y: 1 = there is a past, z: most frames in the mean, w: deliberate mistake
    SceneRef scene;
    uint beams;                 // bits. 1: the images of beams.slang hold the frame before, 2: beams go past the denoiser, and have to be calm by themselves
    uint unused;                // puts the four-component members of `environment` where Vulkan wants them
    EnvironmentRef environment;
    LightListRef lights;        // candidates: 0 = lamps do not light the fog
};
// Must match Push in base/fog.cpp.
struct Push {
    uint first_row, row_count;  // cs_scatter: this dispatch's band
    int spacing;                // cs_blur: distance between the pixels it reads
};
[[vk::push_constant]] ConstantBuffer<Push> push;
// book-begin: fog-frame
// A uniform buffer, as in realtime_paths.slang. Behind an address, each number
// read would take up a register of every thread, and wait for memory.
[[vk::binding(12, 1)]] ConstantBuffer<FogFrame, ScalarDataLayout> fog;
// book-end: fog-frame

// Bindings 0 to 4 are the G-buffer's; the fog needs nothing of it but the
// depth and reads that directly.
[[vk::binding(0, 1)]] Texture2D<float> stored_depth;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] Texture2D<float4> found;              // rgb: light in the fog, a: opacity of the fog
[[vk::binding(8, 1)]] Texture2D<float4> past_found;
[[vk::binding(9, 1)]] Texture2D<float4> past_mean;          // rgb: light in the fog, a: number of frames
[[vk::binding(10, 1)]] Texture2D<float4> from;
[[vk::binding(11, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> to;

// Deliberate mistakes (--set break=N); 135 is made in fog.cpp.
static const uint kSameAtEveryHeight = 130, kTurnedBack = 131, kHistoryNotMoved = 132, kEdgesIgnored = 133, kNoShadows = 134, kFogLeavesRoom = 137;

static const float kFarthest = 10000;       // metres of fog in front of the sky
static const float kMost = 65000;           // nearly the largest 16-bit float

uint2 fog_extent() { return (fog.view.size.xy + 1) / 2; }

// The pixel of the picture whose ray a pixel of the fog follows, and back:
// where in the fog's picture (centres at halves) a place of the picture lies.
uint2 looked_at(uint2 fog_pixel) { return min(2 * fog_pixel + 1, fog.view.size.xy - 1); }
float2 in_fog(float2 place) { return (place - 0.5) / 2; }

// The way through the fog to what a pixel shows.
struct Way {
    float3 origin;              // where the fog begins: the eye, or where the line enters the hall
    float3 direction;
    float length;
    float depth;                // optical depth
    float opacity;
};
Way way_through(uint2 pixel)
{
    const float3 ray = view_ray(pixel, fog.view);
    const float metres = length(ray), stored = stored_depth.Load(int3(int2(pixel), 0));
    Way w;
    w.direction = ray / metres;
    w.length = stored > 0 ? min(metres * fog.view.camera.w / stored, kFarthest) : kFarthest;
    w.origin = fog.view.camera.xyz;
    if (fog.room.w > 0 && fog.options.w != kFogLeavesRoom) {
        float from = 0;
        if (!in_room(fog.room, fog.room_axis, w.origin, w.direction, from, w.length)) from = w.length = 0;
        w.origin += from * w.direction;
        w.length -= from;
    }
    w.depth = optical_depth(medium_of(), w.origin.y, w.direction.y, w.length);
    w.opacity = opacity(w.depth);
    return w;
}
Medium medium_of()
{
    Medium m = {fog.medium.x, fog.options.w == kSameAtEveryHeight ? 0 : fog.medium.y};
    return m;
}
float3 place_at(Way w, float depth)
{
    return w.origin + w.direction * distance_at(medium_of(), w.origin.y, w.direction.y, w.length, depth, w.depth);
}

// How far two pixels may share their light: fully if they look through as
// much fog, not at all from a third less on. Behind enough fog everything
// looks alike, however far away it is, and so it counts here.
float alike(float opacity_a, float opacity_b)
{
    if (fog.options.w == kEdgesIgnored) return 1;
    return saturate(3 * (min(opacity_a, opacity_b) + 1e-4) / (max(opacity_a, opacity_b) + 1e-4) - 2);
}

// ---- One point --------------------------------------------------------------------

// The light of one lamp, chosen together with a place of its own.
float3 lamp_light_in(Way way, inout Random random)
{
    const float3 camera = way.origin;
    const float margin = min(leaving_offset(camera + way.length * way.direction, fog.view.camera.xyz), 0.5 * way.length);    // not into the surface
    const FogLine line = {camera, way.direction, way.length - margin, way.opacity, fog.medium.z, medium_of()};
    const uint mistake = fog.options.w;
    const LampInFog lamp = choose_lamp_in_fog(fog.lights, fog.scene, line, mistake, random);
    if (!any(lamp.light > 0)) return 0;
    if (mistake != kNoShadows) {
        bool gave_up;
        if (ray_blocked_checked(world, fog.scene, lamp.place, lamp.ray, 0, 1, gave_up)) return 0;
    }
    return lamp.light;
}

// book-begin: steps
// A number that differs from that of the neighbours as much as it can, and
// from frame to frame moves on by the golden ratio: a few pixels and a few
// frames together cover 0 to 1 evenly, which random numbers do only in the
// long run. (Jimenez, "Next Generation Post Processing in Call of Duty:
// Advanced Warfare", 2014.)
float spread_out(uint2 pixel, uint frame)
{
    const float start = frac(52.9829189 * frac(dot(float2(pixel % 1024), float2(0.06711056, 0.00583715))));
    return frac(start + 0.61803399 * float(frame % 1024));
}
// book-end: steps

// book-begin: scatter
void scatter(uint3 id)
{
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= fog_extent()) || id.y >= push.row_count) return;

    const Way way = way_through(looked_at(pixel));
    if (!(way.opacity > 1e-6)) {
        to[pixel] = 0;
        return;
    }
    // A place in the fog, chosen as often as light from there arrives here.
    // So every place counts the same, and their mean is the light.
    Random random = random_start(pixel, fog.options.x);
    const float hidden = way.opacity * spread_out(pixel, fog.options.x);
    float3 at = place_at(way, depth_hiding(hidden));
    at -= way.direction * min(leaving_offset(at, fog.view.camera.xyz), 0.5 * distance(at, fog.view.camera.xyz));   // not into the surface

    const AirLight air = {fog.scene, fog.environment, fog.to_sun, fog.sun_light, fog.medium.z, fog.options.w != kNoShadows, fog.options.w == kTurnedBack};
    float3 light = sun_and_sky(world, air, at, way.direction, random);
    if (fog.lights.count > 0 && fog.lights.candidates > 0) light += lamp_light_in(way, random);
    // Whatever is no plain number ends here: a comparison with NaN is false.
    to[pixel] = round_to_half(float4(select(light > 0, min(light, kMost), float3(0)), way.opacity));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_scatter(uint3 id : SV_DispatchThreadID) { scatter(id); }
// For kSmallGroups, see pathfast.slang.
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_scatter_small(uint3 id : SV_DispatchThreadID) { scatter(id); }
// book-end: scatter

// ---- Mean with earlier frames ---------------------------------------------------------

// Where a point (relative to the previous camera) was on the previous picture.
float2 place_before(float3 point, ViewRays view)
{
    const float ahead = dot(point, view.ahead.xyz);
    if (!(ahead > 0)) return -1e6;
    const float3 off = point / ahead - view.forward.xyz;
    const float2 at = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz),
                             dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz));
    return (at + 1) * 0.5 * float2(view.size.xy);
}

// book-begin: remember
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_remember(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    if (any(pixel >= fog_extent())) return;
    const float4 now = found.Load(int3(int2(pixel), 0));
    float4 mean = float4(now.rgb, 1);
    if (fog.options.y != 0 && now.a > 1e-6) {
        // Light in fog has no single place. The one in the middle stands for
        // all: as much of what is seen comes from before it as from behind.
        const Way way = way_through(looked_at(pixel));
        const float3 middle = place_at(way, depth_hiding(0.5 * way.opacity)) - fog.view.camera.xyz;
        float2 place = in_fog(place_before(middle + fog.moved.xyz, fog.previous));
        if (fog.options.w == kHistoryNotMoved) place = float2(pixel) + 0.5;

        const float2 low = floor(place - 0.5), part = place - 0.5 - low;
        const float4 weights = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
        float4 sum = 0;
        float total = 0;
        for (int i = 0; i < 4 && all(abs(low) < 30000); ++i) {
            const int2 at = int2(low) + int2(i & 1, i >> 1);
            if (any(at < 0) || any(at >= int2(fog_extent()))) continue;
            const float weight = weights[i] * alike(past_found.Load(int3(at, 0)).a, now.a);
            if (weight > 0) sum += weight * past_mean.Load(int3(at, 0));
            total += weight;
        }
        if (total > 0.05) {
            // The less of the past fits, the less it counts.
            float frames = min(sum.a / total * saturate(total * 1.5), float(fog.options.z) - 1);
            if (fog.switched.w > 0) {
                // Its haze must go when the lamp goes. What it gives a line of sight depends on how close that passes by.
                const float3 lamp = fog.switched.xyz - fog.view.camera.xyz;
                const float miss = length(lamp - clamp(dot(lamp, way.direction), 0, way.length) * way.direction);
                frames *= saturate(1.25 * miss / fog.switched.w - 0.25);
            }
            mean = float4(lerp(sum.rgb / total, now.rgb, 1 / (frames + 1)), frames + 1);
        }
    }
    to[pixel] = round_to_half(mean);     // it is read again every frame: what is cut off would add up
}
// book-end: remember

// ---- Mean with neighbours ---------------------------------------------------------------

// book-begin: blur
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_blur(uint3 id : SV_DispatchThreadID)
{
    const int2 pixel = int2(id.xy), size = int2(fog_extent());
    if (any(pixel >= size)) return;
    const float here = found.Load(int3(pixel, 0)).a;
    float4 sum = 0;
    float total = 0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int2 at = pixel + push.spacing * int2(x, y);
            if (any(at < 0) || any(at >= size)) continue;
            const float weight = (2 - abs(x)) * (2 - abs(y)) * alike(found.Load(int3(at, 0)).a, here);
            sum += weight * from.Load(int3(at, 0));
            total += weight;
        }
    }
    to[uint2(pixel)] = round_to_half(sum / total);       // the pixel itself always counts
}
// book-end: blur

// ---- Into the picture --------------------------------------------------------------------

// book-begin: apply
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_apply(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    if (any(pixel >= fog.view.size.xy)) return;
    const float hidden = way_through(pixel).opacity;     // exact, for this pixel
    if (!(hidden > 1e-6)) return;

    const float2 place = in_fog(float2(pixel) + 0.5), low = floor(place - 0.5), part = place - 0.5 - low;
    const float4 weights = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
    float3 sum = 0;
    float total = 0;
    for (int i = 0; i < 4; ++i) {
        const int3 at = int3(clamp(int2(low) + int2(i & 1, i >> 1), 0, int2(fog_extent()) - 1), 0);
        // Never nothing at all: a leaf no pixel of the fog has looked at gets
        // the light around it.
        const float weight = weights[i] * (alike(found.Load(at).a, hidden) + 0.001);
        sum += weight * from.Load(at).rgb;
        total += weight;
    }
    const float4 lit = hdr[pixel];
    hdr[pixel] = round_to_half(float4(lit.rgb * (1 - hidden) + sum / total * hidden, lit.a * (1 - hidden)));     // alpha: how much of the surface is seen
}
// book-end: apply
