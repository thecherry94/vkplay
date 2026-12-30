// The beams of free lamps (free_lamps.slang) in the fog: a torch, headlights. All other light in the fog is found by chance, a place per pixel and
// frame, and the mean of 32 frames makes it calm: a torch that turns would leave its beam behind for half a second. But what such a lamp gives a line of
// sight can be worked out. Only whether something stands between takes a ray, and only the answer to that is remembered.
//
//   cs_beams       for one pixel in four: that light without any shadow, and one ray
//   cs_beams_seen  how much of it gets there, over some frames
//   cs_beams_mix   both together, into the picture, or into the one that is laid over it (hdr is either)
//
// The frame's data and most images are those of fog.slang.
import fog;
import fog_lamps;
import fog_medium;
import free_lamps;
import gbuffer;
import half_float;
import random;
import raytrace;

[[vk::binding(13, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> beams;           // rgb: light if nothing is in the way, a: 1: the ray got there, 0: it did not, -1: nobody asked
[[vk::binding(14, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> seen_now;        // x: the share that gets there, y: frames in this mean, z: opacity of the fog
[[vk::binding(15, 1)]] Texture2D<float4> seen_before;

static const float BEAM_FRAMES = 8;

// Deliberate mistakes (--set break=N); those of the light itself are in fog_lamps.slang.
static const uint kBeamsThroughWalls = 973,     // nobody asks whether something is in the way
                  kBeamsSeenStay = 974;         // what was seen stays where it was in the picture while the camera moves

// book-begin: cs-beams
void find_beams(uint3 id)
{
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= fog_extent()) || id.y >= push.row_count) return;
    const Way way = way_through(looked_at(pixel));
    if (!(way.opacity > 1e-6)) {
        beams[pixel] = float4(0, 0, 0, -1);
        return;
    }
    Random random = random_start(pixel, fog.options.x ^ 0x2545f491u);
    const FogLine line = {way.origin, way.direction, way.length, way.opacity, fog.medium.z, medium_of()};
    // Steps that are elsewhere in each frame are right on average, and the denoiser takes that average. Without it they stand still, and are off by a little for good.
    const float jitter = (fog.beams & 2) != 0 ? 0.5 : spread_out(pixel, fog.options.x);
    const Beam beam = beams_in_fog(fog.lights.free, line, jitter, fog.options.w, random);
    float gets_there = any(beam.light > 0) ? 1 : -1;
    if (gets_there > 0 && fog.options.w != kBeamsThroughWalls) {
        bool gave_up;
        if (ray_blocked_checked(world, fog.scene, beam.place, beam.ray, 0, 1, gave_up)) gets_there = 0;
    }
    beams[pixel] = round_to_half(float4(select(beam.light > 0, min(beam.light, kMost), float3(0)), gets_there));
}
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_beams(uint3 id : SV_DispatchThreadID) { find_beams(id); }
// For kSmallGroups, see pathfast.slang.
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_beams_small(uint3 id : SV_DispatchThreadID) { find_beams(id); }
// book-end: cs-beams

// book-begin: cs-beams-seen
// As cs_remember, but this mean may be short: it holds no light, only shares between 0 and 1.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_beams_seen(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    if (any(pixel >= fog_extent())) return;
    const Way way = way_through(looked_at(pixel));
    const float now = beams[pixel].a;
    float2 mean = now < 0 ? float2(1, 0) : float2(now, 1);
    if ((fog.beams & 1) != 0 && way.opacity > 1e-6) {
        const float3 middle = place_at(way, depth_hiding(0.5 * way.opacity)) - fog.view.camera.xyz;
        float2 place = in_fog(place_before(middle + fog.moved.xyz, fog.previous));
        if (fog.options.w == kBeamsSeenStay) place = float2(pixel) + 0.5;
        const float2 low = floor(place - 0.5), part = place - 0.5 - low;
        float2 sum = 0;
        float total = 0;
        for (int i = 0; i < 4 && all(abs(low) < 30000); ++i) {
            const int2 at = int2(low) + int2(i & 1, i >> 1);
            if (any(at < 0) || any(at >= int2(fog_extent()))) continue;
            const float4 then = seen_before.Load(int3(at, 0));
            const float weight = ((i & 1) != 0 ? part.x : 1 - part.x) * ((i >> 1) != 0 ? part.y : 1 - part.y) * alike(then.z, way.opacity);
            if (weight > 0) sum += weight * then.xy;
            total += weight;
        }
        if (total > 0.05) {
            const float2 then = sum / total;
            const float frames = min(then.y * saturate(total * 1.5), BEAM_FRAMES - 1);
            mean = now < 0 ? float2(then.x, frames) : float2(lerp(then.x, now, 1 / (frames + 1)), frames + 1);
        }
    }
    seen_now[pixel] = float4(mean, way.opacity, 0);
}
// book-end: cs-beams-seen

// book-begin: cs-beams-mix
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_beams_mix(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    if (any(pixel >= fog.view.size.xy)) return;
    const float hidden = way_through(pixel).opacity;
    if (!(hidden > 1e-6)) return;
    const float2 place = in_fog(float2(pixel) + 0.5), low = floor(place - 0.5), part = place - 0.5 - low;
    const int2 last = int2(fog_extent()) - 1;
    float3 light = 0;
    float all = 0;
    for (int i = 0; i < 4; ++i) {
        const int2 at = clamp(int2(low) + int2(i & 1, i >> 1), 0, last);
        const float weight = ((i & 1) != 0 ? part.x : 1 - part.x) * ((i >> 1) != 0 ? part.y : 1 - part.y) * (alike(seen_now[at].z, hidden) + 0.001);
        light += weight * beams[at].rgb;
        all += weight;
    }
    if (!any(light > 0)) return;
    // The shares of the neighbours as well: shadows in fog have no edges. In a hall with a hundred lamps their light, too: its steps are few for so many, and showed as a grid.
    const bool calmer = fog.room.w > 0;
    float3 around = 0;
    float seen = 0, total = 0, all_around = 0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int2 at = clamp(int2(place) + 2 * int2(x, y), 0, last);
            const float4 there = seen_now[at];
            const float weight = (2 - abs(x)) * (2 - abs(y)) * (alike(there.z, hidden) + 0.001) * (there.y > 0 ? 1 : 0.001);
            seen += weight * there.x;
            total += weight;
            if (calmer) {
                const int2 beside = clamp(int2(place) + int2(x, y), 0, last);
                const float counts = (2 - abs(x)) * (2 - abs(y)) * (alike(seen_now[beside].z, hidden) + 0.001);
                around += counts * beams[beside].rgb;
                all_around += counts;
            }
        }
    }
    if (calmer) light = around, all = all_around;
    const float4 lit = hdr[pixel];
    hdr[pixel] = round_to_half(float4(lit.rgb + light / all * (seen / total) * hidden, lit.a));
}
// book-end: cs-beams-mix
