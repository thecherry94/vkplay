// Lights the G-buffer: sun, surroundings, and the sky where nothing was
// drawn. The HDR image already holds what the surfaces emit.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 the
// G-buffer (gbuffer.slang) and, as binding 6, the scene to trace rays in.
import gbuffer;
import model_frame;
import pbr;
import raytrace;
import scene_data;
import sky;

// Must match LightingPush in model_scene.cpp.
struct Push {
    FrameData* frame;
    SceneRef scene;
    uint first_row;           // the image is lit in bands, see ModelScene::light
    uint row_count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;

[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;

// Deliberate mistakes (--set break=N), to prove that the tests notice them.
// None reads anything it should not.
static const uint kNoRays = 1, kSunOff = 2, kOffset1cm = 3, kOffset2mm = 4, kStart5cm = 5, kStart1cm = 6,
                  kTurnedAwayLit = 7, kNoOffset = 8, kDoubleSize = 9, kShadingNormal = 10;

// book-begin: sun-direction
// Two numbers from 0 to 1, evenly spread over the rays of a pixel (Roberts'
// R2 sequence) and shifted differently for each pixel.
float2 ray_sample(uint2 pixel, uint ray)
{
    uint h = pixel.x * 0x9E3779B1u ^ pixel.y * 0x85EBCA77u;   // well mixed bits of the pixel's position
    h = (h ^ (h >> 15)) * 0xC2B2AE3Du;
    h ^= h >> 13;
    const float2 shift = float2(h & 0xffff, h >> 16) / 65536;
    return frac(shift + (ray + 0.5) * float2(0.7548776662, 0.5698402910));
}

// Towards a random point of the sun's disk; every part equally likely.
float3 towards_sun(float3 centre, float tan_radius, float2 u)
{
    const float r = sqrt(u.x) * tan_radius, phi = 2 * 3.14159265 * u.y;
    const float3 side = normalize(cross(centre, abs(centre.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    return normalize(centre + r * (cos(phi) * side + sin(phi) * cross(centre, side)));
}
// book-end: sun-direction

// book-begin: sun-visibility
// How much of the sun is visible from the surface: 0 to 1.
float sun_visibility(GSurface g, uint2 pixel)
{
    const FrameData frame = *push.frame;
    const uint mistake = frame.options.z;
    float3 centre = frame.to_sun.xyz;
    float radius = frame.to_sun.w;
    if (mistake == kSunOff) centre = normalize(centre + 0.0052 * normalize(cross(centre, float3(0, 1, 0))));   // 0.3 degrees
    if (mistake == kDoubleSize) radius *= 2;

    // The triangle's own normal decides which side the point is on. The
    // shading normal bends with the normal map and would let light through.
    const float3 n = mistake == kShadingNormal ? g.surface.n : g.geometric_normal;

    // The point is known only so precisely; started exactly there, some rays
    // would hit the very surface they leave. So a little off it: more for
    // points far from the camera, and for points far from the origin, where
    // the numbers themselves get coarser (5e-7 is about four of the smallest
    // steps a 32-bit number can take).
    const float away = distance(g.position, frame.view.camera.xyz);
    const float3 a = max(abs(g.position), abs(frame.view.camera.xyz));
    float offset = 1e-4 + 1e-5 * away + 5e-7 * max(a.x, max(a.y, a.z));
    if (mistake == kOffset1cm) offset = 0.01;
    if (mistake == kOffset2mm) offset = 0.002;
    if (mistake == kNoOffset) offset = 0;
    const float start = mistake == kStart5cm ? 0.05 : mistake == kStart1cm ? 0.01 : 0;
    const float3 origin = g.position + n * offset;

    const uint count = clamp(frame.options.y, 1, 64);
    uint reached = 0;
    for (uint i = 0; i < count; ++i) {
        const float3 direction = radius > 0 ? towards_sun(centre, radius, ray_sample(pixel, i)) : centre;
        const bool turned_away = dot(n, direction) <= 0;
        if (turned_away && mistake != kTurnedAwayLit) continue;
        if (mistake == kNoRays || turned_away || !ray_blocked(world, push.scene, origin, direction, start, 1e9)) ++reached;
    }
    return float(reached) / count;
}
// book-end: sun-visibility

// book-begin: rays-against-raster
// Does a ray from the camera find what the rasterizer drew? White: yes.
// Black: something else, somewhere else, or nothing. The two share the
// model's data but not the way to the screen, so a wrong transform, offset
// or facing on either side shows.
float3 compare_with_ray(GSurface g, uint2 pixel)
{
    const FrameData frame = *push.frame;
    const float3 ray = view_ray(pixel, frame.view);        // 1 long along the viewing direction, so t is that distance
    const float3 camera = frame.view.camera.xyz;
    const Hit hit = trace_drawn(world, push.scene, camera, ray, frame.view.camera.w, 1e9);
    if (!g.exists || !hit.found) return g.exists == hit.found ? float3(0.2159) : float3(0);

    const Instance instance = push.scene.instances[hit.instance];
    float3 p[3];
    for (uint i = 0; i < 3; ++i) {
        const uint index = push.scene.indices[instance.geometry.x + 3 * hit.triangle + i];
        p[i] = mul(instance.world, float4(push.scene.vertices[instance.geometry.y + index].position_u.xyz, 1)).xyz;
    }
    float3 n = normalize(cross(p[1] - p[0], p[2] - p[0]));
    if (dot(n, ray) > 0) n = -n;

    // Surfaces seen at a flat angle: a tiny shift on screen is a long way
    // in depth.
    const float raster_t = dot(g.position - camera, frame.view.forward.xyz);
    const float pixel_size = 2 * length(frame.view.down.xyz) / frame.view.size.y;
    const float slope = 1 / max(abs(dot(n, normalize(ray))), 0.01);
    const bool same_place = abs(hit.t - raster_t) <= raster_t * (1e-5 + 0.05 * pixel_size * slope);
    return same_place && dot(n, g.geometric_normal) > 0.999 ? float3(1) : float3(0);
}
// book-end: rays-against-raster

// Reflection of the surroundings by a surface: an established fit
// (Karis 2014) of what the specular part of the BRDF returns in uniform
// light, as f0 * x + y.
float2 environment_fit(float roughness, float nv)
{
    const float4 r = roughness * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04);
    const float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    return float2(-1.04, 1.04) * a + r.zw;
}

// Light leaving the surface towards v.
float3 reflected_light(GSurface g, float3 v, uint2 pixel)
{
    const Surface s = g.surface;
    // book-begin: lighting
    // The sun: one direction, so the BRDF is evaluated once.
    const float3 l = push.frame.to_sun.xyz;
    // No ray where the surface could not reflect sunlight anyway.
    const float facing = saturate(dot(s.n, l));
    float3 light = 0;
    if (facing > 0) light = brdf(s, v, l) * push.frame.sun_light.rgb * (facing * sun_visibility(g, pixel));

    // The surroundings: light from everywhere, approximated in two parts.
    const float nv = max(dot(s.n, v), 1e-3);
    const float2 fit = environment_fit(s.roughness, nv);
    const float3 f0 = surface_f0(s);
    const float3 mirrored = reflect(-v, s.n);
    light += g.occlusion * (f0 * fit.x + fit.y) * sky_light(mirrored, s.roughness);
    light += g.occlusion * s.base_color * (1 - s.metallic) * (1 - (0.04 * fit.x + fit.y)) * sky_light(s.n, 1);
    // book-end: lighting
    return light;
}

// The numbers are those of "view" in model_scene.cpp.
float3 debug_view(GSurface g, uint2 pixel, uint view)
{
    switch (view) {
        case 1: return g.surface.base_color;
        case 2: return g.surface.n * 0.5 + 0.5;
        case 3: return g.surface.roughness.xxx;
        case 4: return g.surface.metallic.xxx;
        case 5: return g.occlusion.xxx;
        case 6: return g.geometric_normal * 0.5 + 0.5;
        default: return sun_visibility(g, pixel).xxx;
    }
}

// book-begin: pass
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    const FrameData frame = *push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= frame.view.size.xy) || id.y >= push.row_count) return;

    const float3 ray = normalize(view_ray(pixel, frame.view));
    const GSurface g = load_surface(pixel, frame.view);
    float3 light;
    if (frame.options.x == 8) light = compare_with_ray(g, pixel);
    else if (!g.exists) light = frame.options.x == 7 ? float3(0.2159) : sky_light(ray, 0);   // 0.2159 is stored as 128
    else if (frame.options.x != 0) light = debug_view(g, pixel, frame.options.x);
    else light = hdr[pixel].rgb + reflected_light(g, -ray, pixel);
    hdr[pixel] = float4(light, 1);
}
// book-end: pass
