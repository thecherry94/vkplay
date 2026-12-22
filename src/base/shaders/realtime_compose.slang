// Puts the picture together: light times material, the sun, the sky, and what
// glows by itself, which is in the HDR image already. With --set view=N one
// of the parts alone.
import environment;
import gbuffer;
import material_split;
import pbr;
import realtime_frame;

struct ComposePush {
    RealtimeFrame* frame;
};
[[vk::push_constant]] ConstantBuffer<ComposePush> compose;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> lit;
// Either the images of realtime_paths.slang as they are, or filtered.
[[vk::binding(10, 1)]] Texture2D<float4> diffuse_image;
[[vk::binding(11, 1)]] Texture2D<float4> specular_image;
[[vk::binding(12, 1)]] Texture2D<float> sun_image;
[[vk::binding(13, 1)]] Texture2D<float4> history_image;     // base/denoiser.h: number of frames in alpha
[[vk::binding(14, 1)]] [[vk::image_format("rgba32f")]] RWTexture2D<float4> sum_image;

// The numbers are those of "view" in model_scene.cpp. Views 9 to 11 show the
// parts before the filter: base/realtime_paths.cpp then hands over those.
float3 single_part(uint view, uint2 pixel, float3 diffuse, float4 specular, float sun)
{
    switch (view) {
        case 9: case 12: return diffuse;
        case 10: case 13: return specular.rgb;
        case 11: case 14: return sun.xxx;
        case 15: return history_image.Load(int3(int2(pixel), 0)).a / 32;
        case 16: return diffuse_image.Load(int3(int2(pixel), 0)).a;       // variance after the last pass
        default: return specular.a / (1 + specular.a);                    // 17: distance to what is mirrored
    }
}

// book-begin: compose
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_compose(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = compose.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->paths.view.size.xy)) return;
    const GSurface g = load_surface(pixel, f->paths.view);
    const float4 sun_light = f->paths.sun_light;
    float3 light;
    if (!g.exists) {
        light = f->show.x != 0 ? float3(0) : sun_light.w * environment_light(f->paths.environment, view_ray(pixel, f->paths.view));
    } else {
        const int3 at = int3(int2(pixel), 0);
        const float4 diffuse = diffuse_image.Load(at), specular = specular_image.Load(at);
        const float visible = sun_image.Load(at);
        const float3 v = normalize(f->paths.view.camera.xyz - g.position), l = f->paths.to_sun.xyz;
        const MaterialShares shares = material_shares(g.surface, v);
        light = lit[pixel].rgb;
        light += diffuse.rgb * (f->paths.options.z == kColorForgotten ? float3(1) : shares.diffuse) + specular.rgb * shares.specular;
        light += brdf(g.surface, v, l) * sun_light.rgb * (saturate(dot(g.surface.n, l)) * visible * (f->paths.options.z == kSunByPathToo ? 2 : 1));
        if (f->show.x != 0) light = single_part(f->show.x, pixel, diffuse.rgb, specular, visible);
    }
    light = min(light, 65000);
    // Adding up many frames of a camera that stands still must lead to the
    // reference; 16 bits would be too coarse for that.
    if (f->show.y > 0) {
        const float4 total = (f->show.y > 1 ? sum_image[pixel] : float4(0)) + float4(light, 1);
        sum_image[pixel] = total;
        light = total.rgb / total.a;
    }
    lit[pixel] = float4(light, 1);
}
// book-end: compose
