// Puts the picture together: light times material, the sun, the sky, and what
// glows by itself, which is in the HDR image already. With --set view=N one
// of the parts alone.
import environment;
import gbuffer;
import material_split;
import mirrors;
import pbr;
import pbr_sample;
import rain_rings;
import random;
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

// What smooth mirrors show, from realtime_paths.slang.
[[vk::binding(15, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_place;
[[vk::binding(17, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_color;
[[vk::binding(18, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_direct;

float3 seen_in_mirror(uint2 pixel)
{
    return mirror_direct[pixel].rgb + specular_image.Load(int3(int2(pixel), 0)).rgb * mirror_color[pixel].rgb;
}

// book-begin: mirror-blur
// The exact mirror picture is too sharp: a surface mirrors through tiny
// facets that lean a little to all sides, a few of them a lot, and a neon sign
// is bright enough to be seen by way of those. Where each facet looks,
// a neighbouring pixel has looked already. So the light is collected there
// instead of by more rays: the mirrored thing's image lies behind the mirror,
// and the leaning facet sees it shifted. Each look counts as much as its facet
// returns; what facets return on average is how much the mirror does.
// How much the surface bulges here, per metre: 1 / radius for a ball.
float bulge(int2 pixel, ViewRays view)
{
    float sum = 0;
    for (int i = 0; i < 2; ++i) {
        const int2 step = i == 0 ? int2(3, 0) : int2(0, 3), a = pixel - step, b = pixel + step;
        if (any(a < 0) || any(b >= int2(view.size.xy))) continue;
        const GSurface from = load_surface(uint2(a), view), to = load_surface(uint2(b), view);
        if (!from.exists || !to.exists) continue;
        const float3 along = to.position - from.position;
        sum += dot(to.surface.n - from.surface.n, along) / max(dot(along, along), 1e-8);
    }
    return max(sum * 0.5, 0);
}

float3 sharp_mirror(uint2 pixel, GSurface g, float3 v) { return seen_in_mirror(pixel) * f_schlick(surface_f0(g.surface), dot(g.surface.n, v)); }

float3 soft_mirror(uint2 pixel, GSurface g, float3 v, RealtimeFrame* f)
{
    const ViewRays view = f->paths.view;
    const uint variant = uint(f->paths.limits.z) / 100;     // TRIAL
    const uint count = min(uint(f->paths.limits.z) % 100, 64);
    if (count == 0) return sharp_mirror(pixel, g, v);
    Random random = random_start(pixel, (f->options.x ^ 0x2f6b1d3u) + f->paths.options.y * 0x9E3779B9u);
    float2 start = float2(random_next(random), random_next(random));
    if (variant >= 4 && variant <= 7) start = 0.5;
    // Interleaved gradient noise (Jimenez 2014): neighbours differ evenly. The seed only moves it.
    const float2 place_now = float2(pixel) + 5.588238 * (f->options.x % 64) + 17.3 * (f->paths.options.y % 97);
    const float even = frac(52.9829189 * frac(dot(place_now, float2(0.06711056, 0.00583715))));
    if (variant == 8 || variant == 9) start.y = 0.5;
    if (variant >= 10) start.x = even;
    if (variant == 11 || variant == 12) start.y = 0.5;
    if (variant >= 13) start.y = frac(even * 7.0 + 0.5);
    // A bulging mirror shows things smaller, as if they stood closer behind it.
    const float way = mirror_place[pixel].w, thing = way / (1 + 2 * bulge(int2(pixel), view) * way);
    const bool rings = f->paths.rain.amount > 0 && f->paths.options.z != kRingsBlurred;
    float3 sum = 0, total = 0, returned = 0;
    for (uint i = 0; i < count; ++i) {
        const float2 u = float2(frac(start.x + i * 0.618034), (i + start.y) / count);
        const float3 h = facet_normal(g.surface, v, u), l = reflect(-v, h);
        if (dot(g.geometric_normal, l) <= 0) continue;                      // into the ground
        const float3 share = facet_returns(g.surface, v, h, l);
        returned += share / count;
        const float3 towards = reflect(reflect(-v, h), g.surface.n);        // the facet's view, folded back through the mirror
        const float3 image = g.position - view.camera.xyz + towards * thing;
        const float ahead = dot(image, view.ahead.xyz);
        if (!(ahead > 0)) continue;
        const float3 off = image / ahead - view.forward.xyz;
        const float2 at = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz), dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz));
        const float2 place = (at + 1) * 0.5 * float2(view.size.xy);
        if (!all(place >= 0) || !all(place < float2(view.size.xy))) continue;
        if (!(mirror_place[uint2(place)].w > 0)) continue;
        if (rings && dot(load_surface(uint2(place), view).surface.n, g.surface.n) < 0.9997) continue;
        // TRIAL: the mean over all pixels this look stands for.
        const float pdf = specular_pdf(g.surface.n, h, max(dot(g.surface.n, v), 1e-4), ggx_alpha(g.surface.roughness));
        const float pixel_area = 4 * length(view.right.xyz) * length(view.down.xyz) / (view.size.x * view.size.y) * ahead * ahead;
        const float area = thing * thing / (count * pdf * pixel_area * ahead / length(image));
        float side = variant == 0 || variant == 10 || variant == 14 ? 1 : clamp(sqrt(area * (variant == 3 || variant == 6 ? 4 : variant == 7 ? 0.5 : variant == 2 || variant == 5 || variant == 9 || variant == 12 ? 2 : 1)), 1, 32);
        if (variant >= 15) side = min(side, max(length(place - float2(pixel) - 0.5) * (variant == 15 ? 1.0 : variant == 16 ? 0.7 : 0.4), 1));
        const int2 a = side == 1 ? int2(place) : clamp(int2(round(place - side / 2)), int2(0), int2(view.size.xy) - 1), b = clamp(int2(round(place + side / 2)), a + 1, int2(view.size.xy));
        float3 mean = 0;
        float found = 0;
        for (int y = a.y; y < b.y; ++y) {
            for (int x = a.x; x < b.x; ++x) {
                if (!(mirror_place[uint2(x, y)].w > 0)) continue;
                mean += seen_in_mirror(uint2(x, y));
                found += 1;
            }
        }
        if (found == 0) continue;
        sum += share * mean / found;
        total += share;
    }
    return returned * (all(total > 0) ? sum / total : seen_in_mirror(pixel));
}
// book-end: mirror-blur

// book-begin: ring-mirror
// What a ring of rain_rings.slang shows is bent, and its neighbours look
// elsewhere: they cannot say what it mirrors. There the picture stays as
// sharp as it is. 0: level water, 1: a ring.
float ring_here(RealtimeFrame* f, GSurface g)
{
    if (!(f->paths.rain.amount > 0) || g.surface.roughness > kWaterRoughness || g.surface.n.y < 0.8 || f->paths.options.z == kRingsBlurred) return 0;
    return smoothstep(0.004, 0.016, length(ring_slope(f->paths.rain, g.position)));
}

float3 mirrored_light(uint2 pixel, GSurface g, float3 v, RealtimeFrame* f)
{
    const float ring = ring_here(f, g);
    if (ring >= 1) return sharp_mirror(pixel, g, v);
    const float3 soft = soft_mirror(pixel, g, v, f);
    return ring == 0 ? soft : lerp(soft, sharp_mirror(pixel, g, v), ring);
}
// book-end: ring-mirror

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
        const float visible = saturate(sun_image.Load(at));     // negative: how far away the thing in front of it is
        const float3 v = normalize(f->paths.view.camera.xyz - g.position), l = f->paths.to_sun.xyz;
        const MaterialShares shares = material_shares(g.surface, v);
        // In a mirror stands a surface with a colour and a light of its own.
        const float3 mirrored = mirror_place[pixel].w > 0 ? mirrored_light(pixel, g, v, f) : specular.rgb * shares.specular;
        light = lit[pixel].rgb;
        light += diffuse.rgb * (f->paths.options.z == kColorForgotten ? float3(1) : shares.diffuse) + mirrored;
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
