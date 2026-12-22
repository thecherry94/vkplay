// Lights the G-buffer: sun, surroundings, and the sky where nothing was
// drawn. The HDR image already holds what the surfaces emit.
//
// Set 0 is the texture table, set 1 the G-buffer (gbuffer.slang), whose
// bindings from 6 on are free: 6 is meant for the acceleration structure.
import gbuffer;
import model_frame;
import pbr;
import sky;

// Must match LightingPush in model_scene.cpp.
struct Push {
    FrameData* frame;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;

// How much of the sun is visible from the surface: 0 to 1.
float sun_visibility(GSurface s)
{
    return 1;
}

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
float3 reflected_light(GSurface g, float3 v)
{
    const Surface s = g.surface;
    // book-begin: lighting
    // The sun: one direction, so the BRDF is evaluated once.
    const float3 l = push.frame.to_sun.xyz;
    float3 light = brdf(s, v, l) * push.frame.sun_light.rgb * (saturate(dot(s.n, l)) * sun_visibility(g));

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
float3 debug_view(GSurface g, uint view)
{
    switch (view) {
        case 1: return g.surface.base_color;
        case 2: return g.surface.n * 0.5 + 0.5;
        case 3: return g.surface.roughness.xxx;
        case 4: return g.surface.metallic.xxx;
        case 5: return g.occlusion.xxx;
        default: return g.geometric_normal * 0.5 + 0.5;
    }
}

// book-begin: pass
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    const FrameData frame = *push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= frame.view.size.xy)) return;

    const float3 ray = normalize(view_ray(pixel, frame.view));
    const GSurface g = load_surface(pixel, frame.view);
    float3 light;
    if (!g.exists) light = sky_light(ray, 0);
    else if (frame.options.x != 0) light = debug_view(g, frame.options.x);
    else light = hdr[pixel].rgb + reflected_light(g, -ray);
    hdr[pixel] = float4(light, 1);
}
// book-end: pass
