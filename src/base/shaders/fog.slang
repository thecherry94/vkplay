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
    uint4 options;              // x: number of the frame, y: 1 = there is a past, z: most frames in the mean, w: deliberate mistake
    SceneRef scene;
    uint2 unused;               // puts the four-component members of `environment` where Vulkan wants them
    EnvironmentRef environment;
    LightListRef lights;        // candidates: 0 = lamps do not light the fog
};
// Must match Push in base/fog.cpp.
struct Push {
    FogFrame* frame;
    uint first_row, row_count;  // cs_scatter: this dispatch's band
    int spacing;                // cs_blur: distance between the pixels it reads
};
[[vk::push_constant]] ConstantBuffer<Push> push;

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

// Deliberate mistakes (--set break=N); 135 is made in model_scene.cpp.
static const uint kSameAtEveryHeight = 130, kTurnedBack = 131, kHistoryNotMoved = 132, kEdgesIgnored = 133, kNoShadows = 134;

static const float kFarthest = 10000;       // metres of fog in front of the sky
static const float kMost = 65000;           // nearly the largest 16-bit float
static const float kTableShare = 0.25;      // of the rays to the surroundings, chosen by brightness

uint2 fog_extent() { return (push.frame->view.size.xy + 1) / 2; }

// The pixel of the picture whose ray a pixel of the fog follows, and back:
// where in the fog's picture (centres at halves) a place of the picture lies.
uint2 looked_at(uint2 fog_pixel) { return min(2 * fog_pixel + 1, push.frame->view.size.xy - 1); }
float2 in_fog(float2 place) { return (place - 0.5) / 2; }

// The way through the fog to what a pixel shows.
struct Way {
    float3 direction;
    float length;
    float depth;                // optical depth
    float opacity;
};
Way way_through(uint2 pixel, FogFrame* f)
{
    const float3 ray = view_ray(pixel, f->view);
    const float metres = length(ray), stored = stored_depth.Load(int3(int2(pixel), 0));
    Way w;
    w.direction = ray / metres;
    w.length = stored > 0 ? min(metres * f->view.camera.w / stored, kFarthest) : kFarthest;
    w.depth = optical_depth(medium_of(f), f->view.camera.y, w.direction.y, w.length);
    w.opacity = opacity(w.depth);
    return w;
}
Medium medium_of(FogFrame* f)
{
    Medium m = {f->medium.x, f->options.w == kSameAtEveryHeight ? 0 : f->medium.y};
    return m;
}
float3 place_at(Way w, float depth, FogFrame* f)
{
    return f->view.camera.xyz + w.direction * distance_at(medium_of(f), f->view.camera.y, w.direction.y, w.length, depth, w.depth);
}

// How far two pixels may share their light: fully if they look through as
// much fog, not at all from a third less on. Behind enough fog everything
// looks alike, however far away it is, and so it counts here.
float alike(float opacity_a, float opacity_b)
{
    if (push.frame->options.w == kEdgesIgnored) return 1;
    return saturate(3 * (min(opacity_a, opacity_b) + 1e-4) / (max(opacity_a, opacity_b) + 1e-4) - 2);
}

// ---- One point --------------------------------------------------------------------

bool is_blocked(FogFrame* f, float3 origin, float3 direction)
{
    if (f->options.w == kNoShadows) return false;
    bool gave_up;
    return ray_blocked_checked(world, f->scene, origin, direction, 0, 1e9, gave_up);
}

// The light of one lamp, chosen together with a place of its own.
float3 lamp_light_in(FogFrame* f, Way way, inout Random random)
{
    const float3 camera = f->view.camera.xyz;
    const float margin = min(leaving_offset(camera + way.length * way.direction, camera), 0.5 * way.length);    // not into the surface
    const FogLine line = {camera, way.direction, way.length - margin, way.opacity, f->medium.z, medium_of(f)};
    const uint mistake = f->options.w;
    const LampInFog lamp = choose_lamp_in_fog(f->lights, f->scene, line, mistake, random);
    if (!any(lamp.light > 0)) return 0;
    if (mistake != kNoShadows) {
        bool gave_up;
        if (ray_blocked_checked(world, f->scene, lamp.place, lamp.ray, 0, 1, gave_up)) return 0;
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
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_scatter(uint3 id : SV_DispatchThreadID)
{
    FogFrame* f = push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= fog_extent()) || id.y >= push.row_count) return;

    const Way way = way_through(looked_at(pixel), f);
    if (!(way.opacity > 1e-6)) {
        to[pixel] = 0;
        return;
    }
    // A place in the fog, chosen as often as light from there arrives here.
    // So every place counts the same, and their mean is the light.
    Random random = random_start(pixel, f->options.x);
    const float hidden = way.opacity * spread_out(pixel, f->options.x);
    float3 at = place_at(way, depth_hiding(hidden), f);
    at -= way.direction * min(leaving_offset(at, f->view.camera.xyz), 0.5 * distance(at, f->view.camera.xyz));   // not into the surface

    const float g = f->medium.z, turned = f->options.w == kTurnedBack ? -1 : 1;
    float3 light = 0;
    if (any(f->sun_light.rgb > 0)) {
        const float u = random_next(random);
        const float3 to_sun = towards_sun(f->to_sun.xyz, f->to_sun.w, float2(u, random_next(random)));
        if (!is_blocked(f, at, to_sun)) light = f->sun_light.rgb * phase(g, turned * dot(way.direction, to_sun));
    }
    // Most rays to the surroundings go where the fog turns light from, some
    // to where the surroundings are bright; divided by the chance of both
    // together neither a small bright spot nor a strong phase can stand out.
    if (f->sun_light.w > 0 && any(f->environment.size.xy != 0)) {
        const bool by_table = random_next(random) < kTableShare;
        const float u = random_next(random);
        const float2 pair = float2(u, random_next(random));
        const float3 d = by_table ? environment_sample(f->environment, pair).direction : phase_sample(g, way.direction, pair);
        const float turned_here = phase(g, dot(way.direction, d));
        const float chance = lerp(turned_here, environment_pdf(f->environment, d), kTableShare);
        if (chance > 0 && !is_blocked(f, at, d)) light += f->sun_light.w * environment_light(f->environment, d) * (turned_here / chance);
    }
    if (f->lights.count > 0 && f->lights.candidates > 0) light += lamp_light_in(f, way, random);
    // Whatever is no plain number ends here: a comparison with NaN is false.
    to[pixel] = round_to_half(float4(select(light > 0, min(light, kMost), float3(0)), way.opacity));
}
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
    FogFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= fog_extent())) return;
    const float4 now = found.Load(int3(int2(pixel), 0));
    float4 mean = float4(now.rgb, 1);
    if (f->options.y != 0 && now.a > 1e-6) {
        // Light in fog has no single place. The one in the middle stands for
        // all: as much of what is seen comes from before it as from behind.
        const Way way = way_through(looked_at(pixel), f);
        const float3 middle = place_at(way, depth_hiding(0.5 * way.opacity), f) - f->view.camera.xyz;
        float2 place = in_fog(place_before(middle + f->moved.xyz, f->previous));
        if (f->options.w == kHistoryNotMoved) place = float2(pixel) + 0.5;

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
            const float frames = min(sum.a / total * saturate(total * 1.5), float(f->options.z) - 1);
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
    FogFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->view.size.xy)) return;
    const float hidden = way_through(pixel, f).opacity;     // exact, for this pixel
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
    hdr[pixel] = round_to_half(float4(lit.rgb * (1 - hidden) + sum / total * hidden, lit.a));
}
// book-end: apply
