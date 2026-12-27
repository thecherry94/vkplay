// Puts the picture together: light times material, the sun, the sky, and what
// glows by itself, which is in the HDR image already. With --set view=N one
// of the parts alone.
import air_near;
import clear;
import surface_mark;
import cloud_shade;
import environment;
import gbuffer;
import leaves;
import material_split;
import mirrors;
import path_features;
import pbr;
import pbr_sample;
import rain_rings;
import realtime_frame;

struct ComposePush {
    RealtimeFrame* frame;
    uint level;                 // cs_shrink_mirrors: the level it writes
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

// Thin glass: what light passes it, and in alpha how much it mirrors.
[[vk::binding(23, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> pane_image;
bool clear_here(RealtimeFrame* f, uint2 pixel) { return (uint(f->paths.limits.y) & kClearInShader) != 0 && read_mark(lit[pixel].a).kind == kClearBody; }
// What lamps that travel and vanish add, material included (free_light.slang).
[[vk::binding(30, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_image;
float4 pane_here(RealtimeFrame* f, uint2 pixel) { return (uint(f->paths.limits.y) & kPanesInShader) != 0 ? pane_image[pixel] : float4(0); }
// Where there is none, the image holds the colour that other panes give the sun here.
float3 sun_tint(float4 pane) { return pane.a > 0 || all(pane.rgb == 0) ? float3(1) : pane.rgb; }

float3 seen_in_mirror(uint2 pixel)
{
    return mirror_direct[pixel].rgb + specular_image.Load(int3(int2(pixel), 0)).rgb * mirror_color[pixel].rgb;
}

// book-begin: mirror-levels
// The mirror picture and five smaller ones, each half as large as the one
// before, side by side in one image: the first on the left, the others below
// each other on its right. In alpha, how much of a pixel is mirror; the colour
// is multiplied by it.
[[vk::binding(20, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> mirror_levels;
[[vk::binding(21, 1)]] Texture2D<float4> mirror_levels_read;
[[vk::binding(22, 1)]] SamplerState between;        // linear
static const uint kMirrorLevels = 6;                // kMirrorLevels in realtime_paths.cpp

uint2 level_size(uint2 full, uint level) { return (full + (1u << level) - 1) >> level; }
uint2 level_corner(uint2 full, uint level)
{
    uint2 corner = uint2(level > 0 ? full.x : 0, 0);
    for (uint i = 1; i < level; ++i) corner.y += level_size(full, i).y;
    return corner;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_first_mirrors(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = compose.frame;
    if (any(id.xy >= f->paths.view.size.xy)) return;
    bool mirror = mirror_place[id.xy].w > 0 && !(pane_here(f, id.xy).a > 0) && !clear_here(f, id.xy);      // a pane is no neighbour of the water behind it
    if (mirror && f->paths.rain.amount > 0 && f->paths.options.z != kRingsBlurred) {
        // The rings of raindrops look elsewhere than the water around them.
        const Surface s = load_surface(id.xy, f->paths.view).surface;
        mirror = !(s.roughness <= kWaterRoughness && s.n.y >= 0.8 && s.n.y < 0.9997);
    }
    mirror_levels[id.xy] = mirror ? float4(seen_in_mirror(id.xy), 1) : float4(0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shrink_mirrors(uint3 id : SV_DispatchThreadID)
{
    const uint2 full = uint2(compose.frame->paths.view.size.xy);
    const uint level = compose.level;
    if (level == 0 || level >= kMirrorLevels || any(id.xy >= level_size(full, level))) return;
    const uint2 larger = level_size(full, level - 1), corner = level_corner(full, level - 1);
    float4 sum = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint2 at = 2 * id.xy + uint2(i & 1, i >> 1);
        if (all(at < larger)) sum += mirror_levels[corner + at];
    }
    mirror_levels[level_corner(full, level) + id.xy] = sum / 4;
}

// The mean around `place` over about side x side pixels.
float4 mirror_around(float2 place, float side, uint2 full)
{
    // Interpolating between pixels blurs as well: together as much as a square 1.7 times as wide.
    const uint level = uint(clamp(round(log2(max(side, 1)) - 0.8), 0, kMirrorLevels - 1));
    if (side < 1) place = floor(place) + 0.5;           // a pixel is what it is
    const float2 at = clamp(place / (1u << level), 0.5, float2(level_size(full, level)) - 0.5) + float2(level_corner(full, level));
    const uint2 whole = uint2(full.x + (full.x + 1) / 2, full.y + kMirrorLevels);       // as in realtime_paths_resize
    return mirror_levels_read.SampleLevel(between, at / float2(whole), 0);
}
// book-end: mirror-levels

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

// Interleaved gradient noise (Jimenez 2014): any few pixels side by side have
// numbers that are spread evenly from 0 to 1. The next frame's are others.
float even_noise(uint2 pixel, uint frame, uint seed)
{
    const float2 at = float2(pixel) + 5.588238 * (frame % 64) + 17.3 * (seed % 97);
    return frac(52.9829189 * frac(dot(at, float2(0.06711056, 0.00583715))));
}

float3 soft_mirror(uint2 pixel, GSurface g, float3 v, RealtimeFrame* f)
{
    const ViewRays view = f->paths.view;
    const uint count = min(uint(f->paths.limits.z), 64);
    if (count == 0) return sharp_mirror(pixel, g, v);
    const float turn = even_noise(pixel, f->options.x, f->paths.options.y);
    const float2 start = float2(turn, frac(turn * 7 + 0.5));
    // A bulging mirror shows things smaller, as if they stood closer behind it.
    const float way = mirror_place[pixel].w, thing = way / (1 + 2 * bulge(int2(pixel), view) * way);
    const float nv = max(dot(g.surface.n, v), 1e-4), alpha = ggx_alpha(g.surface.roughness);
    const float pixel_area = 4 * length(view.right.xyz) * length(view.down.xyz) / (view.size.x * view.size.y);     // at 1 m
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
        // As many pixels as this look stands for: one of `count` that are as
        // likely as each other. Far out they would reach back over the middle.
        const float likely = specular_pdf(g.surface.n, h, nv, alpha);
        const float pixels = thing * thing * length(image) / (count * likely * pixel_area * ahead * ahead * ahead);
        const float most = f->paths.options.z == kLooksReachBack ? 1000 : 0.7 * length(place - float2(pixel) - 0.5);
        const float side = f->paths.options.z == kLooksAtOnePixel ? 0 : min(sqrt(pixels), most);
        const float4 seen = mirror_around(place, side, uint2(view.size.xy));
        sum += share * seen.rgb;
        total += share * seen.a;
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

// The numbers are those of "view" in model_panel.cpp. Views 9 to 11 show the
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

// book-begin: through-pane
// Glass is laid over the finished light of what is behind it.
float3 through_pane(RealtimeFrame* f, uint2 pixel, float4 pane, float3 behind)
{
    return behind * (f->paths.options.z == kPaneAdds ? float3(1) : pane.rgb) + pane.a * seen_in_mirror(pixel);
}
// book-end: through-pane

// The light of a surface as it arrives here.
float3 in_air(RealtimeFrame* f, GSurface g, float3 light)
{
    const float3 way = g.position - f->paths.view.camera.xyz;
    return behind_air(f->paths.air, light, normalize(way), length(way), f->paths.to_sun.xyz, f->paths.options.z);
}

// book-begin: lay-over
// The light that goes past the denoiser. How bright it is without shadows is known (free_light.slang). How much of it is blocked, one ray says for each lamp, and at the edge of a soft
// shadow that is a matter of chance: ragged. So many neighbours are asked there, more than lie within the edge, which share of their light is missing, for each colour by itself: where a red
// lamp is blocked and a blue one is not, the shadow is blue. Nothing is remembered: what is here is never late. All of this comes after fog and steam, which leave in the alpha of the
// picture how much of the surface they let through.
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_calm;
[[vk::binding(31, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_over;
[[vk::binding(30, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_blocked;        // cs_compose has something else there
static const uint kRaggedEdges = 968,       // nobody asks the neighbours
                  kGreyShadows = 972;       // the share that is missing is the same for all colours

// How much of the light that a pixel knows of does not get there, 0 to 1.
float missing_share(float4 blocked, float4 over)
{
    const float3 bright = float3(0.2126, 0.7152, 0.0722);
    return dot(blocked.rgb, bright) / max(dot(over.rgb, bright) * (1 - blocked.a), 1e-9);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_lay_over(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = compose.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->paths.view.size.xy)) return;
    const float4 here = free_over[pixel];
    if (!any(here.rgb > 0)) {
        free_calm[pixel] = 0;
        return;
    }
    const int2 size = int2(f->paths.view.size.xy);
    const GSurface g = load_surface(pixel, f->paths.view);
    // How wide the edge is: whoever stands in the light cannot know, but somebody close by does.
    float width = 0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) width = max(width, free_over[uint2(clamp(int2(pixel) + 4 * int2(x, y), int2(0), size - 1))].a);
    }
    const float4 mine = free_blocked[pixel];
    float3 blocked = mine.rgb, known = here.rgb * (1 - mine.a);
    if (width > 0 && f->paths.options.z != kRaggedEdges) {
        const float away = max(dot(g.position - f->paths.view.camera.xyz, f->paths.view.ahead.xyz), 0.01);
        const float a_metre = f->paths.view.size.y / (2 * length(f->paths.view.down.xyz) * away);       // in pixels
        const float radius = clamp(0.5 * width * a_metre, 1.2, 12);     // a pixel to each side at least: this is enlarged as it is, and a hard edge would show steps
        const float turn = 6.2831853 * even_noise(pixel, f->options.x, 0);
        // Many pixels are close to an edge, and few are within one. So eight looks come first, spread over the whole disc, and if all of them say the same there are no others.
        const float own = missing_share(mine, here);
        float least = own, most = own;
        for (uint k = 0; k < 24; ++k) {
            if (k == 8 && most - least < 0.02) break;
            const uint i = 3 * (k % 8) + (1 + k / 8) % 3;
            const float r = radius * sqrt((float(i) + 0.5) / 24), phi = turn + 2.3999632 * float(i);
            const int2 at = int2(pixel) + int2(round(r * float2(cos(phi), sin(phi))));
            if (any(at < 0) || any(at >= size)) continue;
            const float4 there = free_over[uint2(at)];
            if (!any(there.rgb > 0)) continue;
            const GSurface n = load_surface(uint2(at), f->paths.view);
            const float off = abs(dot(n.position - g.position, g.geometric_normal)) * a_metre;
            const float weight = n.exists ? saturate(1.5 - 0.5 * off) * saturate(4 * dot(n.geometric_normal, g.geometric_normal) - 3) : 0;
            const float4 its = free_blocked[uint2(at)];
            if (weight > 0) {
                least = min(least, missing_share(its, there));
                most = max(most, missing_share(its, there));
            }
            blocked += weight * its.rgb;
            known += weight * there.rgb * (1 - its.a);
        }
    }
    if (f->paths.options.z == kGreyShadows) {
        blocked = dot(blocked, float3(0.2126, 0.7152, 0.0722));
        known = dot(known, float3(0.2126, 0.7152, 0.0722));
    }
    float3 light = here.rgb * saturate(1 - blocked / max(known, 1e-9));
    const float4 pane = pane_here(f, pixel);
    light = in_air(f, g, light) - in_air(f, g, float3(0));          // only what the air leaves of it
    if (pane.a > 0) light *= pane.rgb;
    free_calm[pixel] = float4(light * lit[pixel].a, 0);
}
// book-end: lay-over

// book-begin: compose
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_compose(uint3 id : SV_DispatchThreadID)
{
    RealtimeFrame* f = compose.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->paths.view.size.xy)) return;
    GSurface g = load_surface(pixel, f->paths.view);
    const Leaf leaf = leaf_at(g.exists ? lit[pixel].a : 1, f->paths.scene.materials, g.surface, f->paths.options.z);
    const float4 sun_light = f->paths.sun_light;
    float3 light;
    const float4 pane = pane_here(f, pixel);
    if (!g.exists) {
        const float3 ray = view_ray(pixel, f->paths.view);
        const float4 sky = f->show.x != 0 ? float4(0) : environment_seen(f->paths.environment, ray);
        light = f->show.x != 0 ? float3(0) : sun_light.w * sky.rgb + sun_disc(f->paths.environment, ray, f->paths.to_sun, sun_light.rgb, sky.a);
        if (pane.a > 0 && f->show.x == 0) light = through_pane(f, pixel, pane, light);
    } else if (clear_here(f, pixel)) {
        // Glass and water: what is mirrored and what is behind it, each already as weak as it is (clear_paths.slang).
        const int3 at = int3(int2(pixel), 0);
        light = f->show.x != 0 ? single_part(f->show.x, pixel, diffuse_image.Load(at).rgb, specular_image.Load(at), 0) : diffuse_image.Load(at).rgb + (pane.a > 0 ? float3(0) : seen_in_mirror(pixel));
        if (f->show.x == 0) light = in_air(f, g, light);
        if (pane.a > 0 && f->show.x == 0) light = through_pane(f, pixel, pane, light);
    } else {
        const int3 at = int3(int2(pixel), 0);
        const float4 diffuse = diffuse_image.Load(at), specular = specular_image.Load(at);
        const float visible = saturate(sun_image.Load(at));     // negative: how far away the thing in front of it is
        const float3 v = normalize(f->paths.view.camera.xyz - g.position), l = f->paths.to_sun.xyz;
        const MaterialShares shares = material_shares(g.surface, v);
        // In a mirror stands a surface with a colour and a light of its own. Behind
        // a pane, all light of the surface is in the diffuse image.
        const float3 mirrored = pane.a > 0 ? diffuse.rgb * shares.specular : mirror_place[pixel].w > 0 ? mirrored_light(pixel, g, v, f) : specular.rgb * shares.specular;
        light = lit[pixel].rgb;
        light += diffuse.rgb * (f->paths.options.z == kColorForgotten ? float3(1) : shares.diffuse) + mirrored;
        float3 back = v;
        if (leaf.share > 0) leaf_side(g.surface, g.geometric_normal, back, leaf, dot(g.geometric_normal, l) < 0);       // the side that the sun is on
        light += brdf(g.surface, back, l) * sunlight_on(f->paths.shade, sun_light.rgb, g.position) * (saturate(dot(g.surface.n, l)) * visible * (f->paths.options.z == kSunByPathToo ? 2 : 1)) * sun_tint(pane);
        if (f->paths.lights.free.count > 0) light += free_image[pixel].rgb;
        light = in_air(f, g, light);
        if (pane.a > 0) light = through_pane(f, pixel, pane, light);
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
