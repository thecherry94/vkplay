// The guide images for DLSS Ray Reconstruction, from the G-buffer. Runs after
// the G-buffer is drawn and before anything adds light to the HDR image,
// which until then holds what the surfaces emit. Driven by base/guides.cpp;
// the maths is guides_core.slang.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 the G-buffer
// (gbuffer.slang) and what is declared here.
import gbuffer;
import guides_core;
import mirror_image;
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
    uint blended;               // 1: the rougher a surface, the more its mirrored light moves with it
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_image;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_image;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> normal_roughness_image;
[[vk::binding(10, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> distance_image;
[[vk::binding(11, 1)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> reflection_motion_image;
[[vk::binding(12, 1)]] Texture2D<float2> motion_image;      // of the surfaces themselves
[[vk::binding(13, 1)]] Texture2D<float4> moved_image;       // how far they have come

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_guides(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    const GSurface g = load_surface(pixel, view);
    Guides guides = sky_guides();
    if (g.exists) guides = surface_guides(g.surface, normalize(view.camera.xyz - g.position), hdr[pixel].rgb);
    diffuse_image[pixel] = float4(guides.diffuse_albedo, 1);
    specular_image[pixel] = float4(guides.specular_albedo, 1);
    normal_roughness_image[pixel] = guides.normal_roughness;
}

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

// book-begin: reflection-motion
// Where what a surface mirrors was seen a frame ago. A distance is enough to
// work that out as long as only the camera moves. Where things do, the ray has
// to say how far what it hit has come. In place of the pass above.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_reflection_motion(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    const int3 here = int3(int2(pixel), 0);
    const GSurface g = load_surface(pixel, view);
    const float2 own = motion_image.Load(here);
    if (!g.exists) {
        reflection_motion_image[pixel] = own;
        return;
    }
    const float3 surface = g.position - view.camera.xyz, n = g.surface.n;
    const float3 direction = mirror_direction(-normalize(surface), n, g.geometric_normal);
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, view.camera.xyz);
    const Hit hit = trace_closest(world, push.scene, origin, direction, 0, kNoReflection);
    const float way = hit.found ? hit.t : kNoReflection;
    const float3 came = moved_image.Load(here).xyz, seen_came = hit.found ? way_of(hit, push.scene, push.ways) : float3(0);
    const MotionCamera camera = *push.motion;
    float2 motion = motion_in_mirror(surface, n, way, 0, came, seen_came, camera);
    const float bulge = curvature_along(int2(pixel), motion, view);
    if (bulge > 0) motion = motion_in_mirror(surface, n, way, bulge, came, seen_came, camera);
    reflection_motion_image[pixel] = push.blended != 0 ? lerp(own, motion, image_share(g.surface.roughness)) : motion;
}
// book-end: reflection-motion
