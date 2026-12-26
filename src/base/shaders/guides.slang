// The guide images for DLSS Ray Reconstruction, from the G-buffer. Runs after
// the G-buffer is drawn and before anything adds light to the HDR image,
// which until then holds what the surfaces emit. Driven by base/guides.cpp;
// the maths is guides_core.slang.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 the G-buffer
// (gbuffer.slang) and what is declared here.
import clear;
import surface_mark;
import gbuffer;
import guides_core;
import leaves;
import mirror_image;
import mirrors;
import motion;
import raytrace;
import scene_data;
import sun_ray;
import ways;

// Must match Push in guides.cpp.
struct Push {
    ViewRays* view;
    SceneRef scene;
    MotionCamera* motion;
    WaysRef ways;
    uint mistake;               // see kMirrorItself below
    uint2 first, size;          // cs_guides_panes: this rectangle only
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_image;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_image;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> normal_roughness_image;
[[vk::binding(10, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> distance_image;
[[vk::binding(11, 1)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> guide_motion_image;
[[vk::binding(12, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> guide_depth_image;
[[vk::binding(13, 1)]] Texture2D<float2> surface_motion;    // of the surfaces themselves
[[vk::binding(14, 1)]] Texture2D<float4> moved_image;       // how far they have come; only where something can move
[[vk::binding(15, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> pane_image;      // cs_guides_panes: LightSignals::pane

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_guides(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    GSurface g = load_surface(pixel, view);
    Guides guides = sky_guides();
    if (g.exists) leaf_at(hdr[pixel].a, push.scene.materials, g.surface, 0);         // what is bare mirrors nothing
    if (g.exists) guides = surface_guides(g.surface, normalize(view.camera.xyz - g.position), hdr[pixel].rgb);
    diffuse_image[pixel] = float4(guides.diffuse_albedo, 1);
    specular_image[pixel] = float4(guides.specular_albedo, 1);
    normal_roughness_image[pixel] = guides.normal_roughness;
}

// book-begin: guides-panes
// Where glass stands before a surface, the colour has the light of both in it.
// Depth, normal and distance to what is mirrored go on describing the surface
// behind, all three: the guide wants them to agree (3.4.1). The shares may be
// blended: less comes from behind, and what the pane mirrors is mirrored light.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_guides_panes(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy + push.first;
    if (any(id.xy >= push.size)) return;
    const float4 pane = pane_image[pixel];
    if (!(pane.a > 0)) return;
    diffuse_image[pixel] = float4(diffuse_image[pixel].rgb * pane.rgb, 1);
    specular_image[pixel] = float4(specular_image[pixel].rgb * pane.rgb + pane.a, 1);
}
// book-end: guides-panes

// book-begin: reflection-distance
// How far away the thing is that a surface mirrors. One ray per pixel, along
// the exact mirror direction even for rough surfaces: a guide must not be
// noisy, and a ray in a random direction would make it so.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_reflection_distance(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    const GSurface g = load_surface(pixel, view);
    float distance = kNoReflection;
    if (g.exists) {
        const float3 direction = mirror_direction(normalize(view.camera.xyz - g.position), g.surface.n, g.geometric_normal);
        const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, view.camera.xyz);
        const Hit hit = trace_closest(world, push.scene, origin, direction, 0, kNoReflection);
        if (hit.found) distance = hit.t;
    }
    distance_image[pixel] = distance;
}
// book-end: reflection-distance

// Deliberate mistakes (--set break=N).
static const uint kMirrorItself = 250;      // depth and motion are always those of the surface
static const uint kThingsStandStill = 251;  // as if only the camera and the mirror could move

// book-begin: through-mirrors
// In place of the pass above: where a surface is a mirror that one can look into, the
// depth and the motion of the pixel are those of the image it shows. What is seen there
// is a thing behind a window, not the window. Unlike a distance, that is also right
// when mirror or thing move by themselves. Only such pixels send a ray. In anything rougher the
// image is blurred until it sticks to the surface, and so its motion is that of the surface.
void through_mirrors(uint2 pixel, bool moves)
{
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    const int3 here = int3(int2(pixel), 0);
    const GSurface g = load_surface(pixel, view);
    float2 motion = surface_motion.Load(here);
    float way = kNoReflection, depth = 0;
    if (g.exists) {
        const float3 surface = g.position - view.camera.xyz, n = g.surface.n;
        depth = view.camera.w / dot(surface, view.ahead.xyz);     // as the rasterizer writes it
        // What one sees in a clear body is found later (guides_clear.slang).
        if (is_mirror(g.surface) && push.mistake != kMirrorItself && read_mark(hdr[pixel].a).kind != kClearBody) {
            const float3 direction = mirror_direction(-normalize(surface), n, g.geometric_normal);
            const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, view.camera.xyz);
            const Hit hit = trace_closest(world, push.scene, origin, direction, 0, kNoReflection);
            if (hit.found) way = hit.t;

            float3 came = 0, thing_came = 0;
            if (moves) came = moved_image.Load(here).xyz;
            if (moves && hit.found && push.mistake != kThingsStandStill) thing_came = way_of(hit, push.scene, push.ways);
            const MotionCamera camera = *push.motion;
            motion = motion_in_mirror(surface, n, way, 0, came, thing_came, camera);
            const float bulge = curvature_along(int2(pixel), motion, view);
            if (bulge > 0) motion = motion_in_mirror(surface, n, way, bulge, came, thing_came, camera);

            const float eye = length(surface);
            depth *= hit.found ? eye / (eye + way) : 0;           // the sky is infinitely far
        }
    }
    distance_image[pixel] = way;
    guide_motion_image[pixel] = motion;
    guide_depth_image[pixel] = depth;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_through_mirrors(uint3 id : SV_DispatchThreadID) { through_mirrors(id.xy, false); }

// For scenes in which something can move by itself.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_through_mirrors_moving(uint3 id : SV_DispatchThreadID) { through_mirrors(id.xy, true); }
// book-end: through-mirrors
