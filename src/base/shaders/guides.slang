// The guide images for DLSS Ray Reconstruction, from the G-buffer. Runs after
// the G-buffer is drawn and before anything adds light to the HDR image,
// which until then holds what the surfaces emit. Driven by base/guides.cpp;
// the maths is guides_core.slang.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 the G-buffer
// (gbuffer.slang) and what is declared here.
import gbuffer;
import guides_core;
import raytrace;
import scene_data;
import sun_ray;

// Must match Push in guides.cpp.
struct Push {
    ViewRays* view;
    SceneRef scene;
    uint2 first, size;          // cs_guides_panes: this rectangle only
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_image;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_image;
[[vk::binding(9, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> normal_roughness_image;
[[vk::binding(10, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> distance_image;
[[vk::binding(11, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> pane_image;      // cs_guides_panes: LightSignals::pane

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
