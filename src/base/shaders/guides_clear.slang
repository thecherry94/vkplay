// The guide images of Ray Reconstruction for pixels in which one looks into glass or water,
// once clear_paths.slang has found what lies there. One pixel, two pictures, one set of guides:
// the colours are those of both, as NVIDIA's guide allows; place and movement are those of
// what one sees more of. Driven by base/guides.cpp.
import clear;
import gbuffer;
import guides_core;
import motion;
import water;

// Must match ClearPush in guides.cpp.
struct ClearPush {
    ViewRays* view;
    MotionCamera* motion;
    Water* water;
    uint pool;                  // 1: there is one
    uint mistake;
    uint2 first, size;          // this rectangle only
};
[[vk::push_constant]] ConstantBuffer<ClearPush> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_image;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_image;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> normal_roughness_image;
[[vk::binding(11, 1)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> guide_motion_image;
[[vk::binding(12, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> guide_depth_image;
// What clear_paths.slang has left, see there.
[[vk::binding(15, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> behind_color;
[[vk::binding(16, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> behind_normals;
[[vk::binding(17, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> behind_light;
[[vk::binding(18, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> shown_light;
[[vk::binding(19, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> behind_place;
[[vk::binding(20, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> behind_direct;

// Deliberate mistakes (--set break=N).
static const uint kSurfaceMoves = 511,      // what is in the water moves as the surface of the water does
                  kUnbentPast = 512;        // or as if it were seen through air

// book-begin: enters-water
// Through which point of a level surface one sees a point below it. By Snell's law
// sin(outside) = n sin(inside), one equation for one number: how far from the eye, along the water, the
// point is. Newton's way finds it in a few steps from a good guess.
float3 enters_water(float3 eye, float3 thing, float level, float n)
{
    const float high = max(eye.y - level, 1e-3), deep = max(level - thing.y, 1e-4);
    const float2 across = thing.xz - eye.xz;
    const float far = length(across);
    float x = far * high / (high + deep / n);
    for (uint i = 0; i < 4; ++i) {
        const float a = x * x + high * high, y = far - x, b = y * y + deep * deep;
        const float off = x / sqrt(a) - n * y / sqrt(b);
        const float slope = high * high / (a * sqrt(a)) + n * deep * deep / (b * sqrt(b));
        x = clamp(x - off / slope, 0, far);
    }
    const float2 at = eye.xz + across * (far > 1e-5 ? x / far : 0);
    return float3(at.x, level, at.y);
}
// book-end: enters-water

// book-begin: guides-clear
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_guides_clear(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy + push.first;
    if (any(id.xy >= push.size) || !(hdr[pixel].a >= kClearMark)) return;
    const ViewRays view = *push.view;
    const GSurface g = load_surface(pixel, view);
    if (!g.exists || shown_light[pixel].a < 0) return;      // behind a window pane
    const MotionCamera camera = *push.motion;
    const float3 eye = view.camera.xyz, surface = g.position - eye, ahead = normalize(surface);
    const float4 behind = behind_light[pixel], color = behind_color[pixel], place = behind_place[pixel];
    const bool exists = any(behind_normals[pixel] != 0);

    // Whether this is the pool, seen from above, and something in it.
    bool in_water = false;
    if (push.pool != 0 && color.a > 0) in_water = in_pool(push.water, g.position.xz) && abs(g.position.y - push.water.level.x) < 0.01 && place.y + eye.y < push.water.level.x;
    // Of the level surface, so that waves do not decide what a pixel stands for.
    const float3 flat = in_water ? float3(0, 1, 0) : g.surface.n;
    const float share = face_share(saturate(dot(flat, -ahead)), 1 / 1.4, 0);

    // Foam is there in one frame and not in the next, as chance will have it. The guides must not tremble with it: they get its share.
    const float white = push.pool != 0 && on_pool(push.water, g.geometric_normal, g.position) ? foam_at(push.water, g.position.xz) : 0;
    const bool foamy = place.w < 1e-3;
    const float3 below = foamy ? float3(0.3, 0.5, 0.5) : exists ? color.rgb : float3(0.5);
    diffuse_image[pixel] = float4(max(lerp(below, foam_surface().base_color, white), 1e-4), 1);
    specular_image[pixel] = float4(share.xxx, 1);
    const float3 normal = exists ? oct_decode(behind_normals[pixel].xy) : -ahead;
    normal_roughness_image[pixel] = float4(normalize(lerp(normal, g.surface.n, share)), lerp(exists ? behind_direct[pixel].a : 0, g.surface.roughness, share));

    float2 motion;
    float depth = view.camera.w / dot(surface, view.ahead.xyz);
    if (push.mistake == kSurfaceMoves) {
        motion = motion_vector(surface, where_it_was(surface, camera), camera);
    } else if (share > 0.5) {
        const float way = shown_light[pixel].a;
        motion = motion_in_mirror(surface, flat, way, 0, float3(0), float3(0), camera);
        depth *= way >= NOTHING_MIRRORED ? 0 : length(surface) / (length(surface) + way);
    } else if (in_water && push.mistake != kUnbentPast) {
        // Where the same point of the ground was seen a frame ago, through still water. How the waves
        // bend it now and how they did then is left out: that is a trembling, not a way.
        const float3 thing = eye + place.xyz, eye_before = eye - camera.moved.xyz;
        const float level = push.water.level.x, n = push.water.clearness.a;
        motion = motion_vector(enters_water(eye, thing, level, n) - eye, enters_water(eye_before, thing, level, n) - eye_before, camera);
        depth *= length(surface) / (length(surface) + place.w);
    } else {
        const float3 image = exists ? surface + ahead * place.w : ahead;
        motion = exists ? motion_vector(image, where_it_was(image, camera), camera) : motion_vector(ahead, ahead, camera);
        depth *= exists ? length(surface) / (length(surface) + place.w) : 0;
    }
    guide_motion_image[pixel] = motion;
    guide_depth_image[pixel] = depth;
}
// book-end: guides-clear
