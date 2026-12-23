// Shadows of moving things, kept apart from all other light (base/moving_shadows.h).
//
// realtime_paths.slang has found two things for each pixel: the light that would
// arrive without moving things in the way ("whole"), and what of it they take
// away ("lost"). The first is what denoisers and upscalers get, and they may
// remember it for long, because it does not change while somebody walks by. Here
// the share lost / whole is made calm, with a short memory, and laid over the
// finished picture.
//
//   cs_shadow_tiles     sums of 4 x 4 pixels; all that follows works with such tiles
//   cs_shadow_ways      averages with neighbours: how far have shadows come, how sharp are they
//   cs_shadow_widen     averages lost and whole light, as widely as the shadow is soft
//   cs_shadow_remember  and with earlier frames, along the way the shadow has come
//   cs_shadow_left      per pixel: which share of the picture's light is left?
//   cs_shadow_even      hands sharp edges in that to the upscaler
//   cs_shadow_lay       multiplies the finished picture by the rest, at its full size
import gbuffer;
import half_float;
import material_split;
import mirrors;

// Must match MovingShadowFrame in base/moving_shadows.h.
struct ShadowFrame {
    ViewRays view, previous;
    float4 moved;               // xyz: camera position now minus before; w: metres a shadow is averaged over per metre to what casts it
    float4 jitter;              // xy: of this frame, in pixels; zw: size of the finished picture
    uint4 options;              // x: kRemembers and so on, y: most frames in the mean, z: deliberate mistake, w: passes of cs_shadow_widen
};
struct Push {
    ShadowFrame* frame;
    int spacing;                // between the tiles that a pass reads
    uint number;                // of the pass
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> picture;      // lit, at render size; for cs_shadow_lay the finished one
[[vk::binding(6, 1)]] Texture2D<float2> motion_image;
[[vk::binding(7, 1)]] Texture2D<float4> moved_image;         // a: 1 = the surface belongs to something that can move
[[vk::binding(8, 1)]] Texture2D<float4> diffuse_image;       // what the picture was made of: as the paths found it, or filtered
[[vk::binding(9, 1)]] Texture2D<float4> specular_image;
[[vk::binding(10, 1)]] Texture2D<float4> lost_light;         // rgb: lost, diffuse and specular
[[vk::binding(26, 1)]] Texture2D<float4> whole_light;        // rgb: what would arrive without them
[[vk::binding(11, 1)]] Texture2D<float4> shadow_way;         // xy: where the shadow was a frame ago, in pixels from here; z: metres to what casts it
[[vk::binding(27, 1)]] Texture2D<float4> pane_image;         // LightSignals::pane; only with kPanes
// Of tiles.
[[vk::binding(12, 1)]] Texture2D<float4> in_guide;           // xy: normal, z: distance along the viewing direction, 0 = nothing; w: which pixel
[[vk::binding(13, 1)]] Texture2D<float4> in_lost;            // rgb
[[vk::binding(14, 1)]] Texture2D<float4> in_whole;           // rgb; a: number of frames
[[vk::binding(15, 1)]] Texture2D<float4> in_ways;            // xy: shadow_way, z: metres to what casts it, all times w: brightness of the lost light
[[vk::binding(16, 1)]] Texture2D<float4> past_guide;
[[vk::binding(17, 1)]] Texture2D<float4> past_lost;
[[vk::binding(18, 1)]] Texture2D<float4> past_whole;
[[vk::binding(19, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_guide;
[[vk::binding(20, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_lost;
[[vk::binding(21, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_whole;
[[vk::binding(22, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_ways;
// Of pixels again.
[[vk::binding(23, 1)]] Texture2D<float4> in_left;
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_left;
[[vk::binding(25, 1)]] SamplerState between;                 // linear

static const int kTile = 4;     // kShadowTile in base/moving_shadows.h
static const float kMost = 65000;
static const float kUnseen = 0.002;     // half a step of the 255 on a screen
static const float kCloseBy = 0.25, kLittle = 0.05;     // metres, and what such a place counts that is not alike

// Deliberate mistakes (--set break=N).
static const uint kShadowStays = 220,       // the memory of a shadow does not follow it
                  kCameraForgotten = 221,   // nor the camera
                  kNoEvenEdges = 222,       // edges are left to the finished picture
                  kBlackStaysLit = 224,     // where no light was found, none can be taken away. 223: realtime_frame.slang
                  kOnlyAlike = 225,         // what is close by does not count
                  kPaneForgotten = 226;     // what a pane mirrors is taken for light on the surface behind it

static const uint kRemembers = 1, kShow = 2, kPanes = 4;    // in options.x

float brightness(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }
int2 tiles(ShadowFrame* f) { return (int2(f->view.size.xy) + kTile - 1) / kTile; }
bool inside(int2 tile) { return all(tile >= 0) && all(tile < tiles(push.frame)); }

// A tile stands for the surface that one of its pixels shows.
int2 pixel_of(int2 tile, float which, ShadowFrame* f)
{
    return min(tile * kTile + int2(int(which) % kTile, int(which) / kTile), int2(f->view.size.xy) - 1);
}
float3 point_of(int2 tile, float4 guide, ViewRays view)
{
    return view_ray(uint2(pixel_of(tile, guide.w, push.frame)), view) * guide.z;
}

// book-begin: alike
// Do two places lie in one plane, and face the same way? point: relative to the
// camera, as `other`. What is close by counts a little in any case: among bottles
// and leaves nothing lies in one plane, and in every frame, as the camera is
// shaken, a tile shows another of them. Each alone would be nothing but noise.
float alike(float3 point, float3 plane, float3 other, float3 other_plane)
{
    const float3 way = other - point;
    const float off = abs(dot(plane, way)) / (0.01 * length(point));
    const float close_by = (push.frame->options.z == kOnlyAlike ? 0 : kLittle) * exp(-dot(way, way) / (kCloseBy * kCloseBy));
    return max(exp(-off - 20 * (1 - saturate(dot(plane, other_plane)))), close_by);
}
// book-end: alike

// book-begin: tiles
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_tiles(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    const int2 tile = int2(id.xy);
    if (!inside(tile)) return;
    // Which surface shall it be, if there are several? In turns the nearest and the
    // farthest, like the fields of a chessboard: so both are found close by. What
    // moves is left alone: its own shadow on itself goes along with it.
    const bool nearest = ((tile.x + tile.y) & 1) == 0;
    float ahead[16], chosen = 0;
    int which = 0;
    for (int i = 0; i < 16; ++i) {
        const int2 pixel = tile * kTile + int2(i % 4, i / 4);
        ahead[i] = 0;
        if (any(pixel >= int2(f->view.size.xy))) continue;
        if (moved_image.Load(int3(pixel, 0)).a > 0) continue;
        ahead[i] = distance_at(uint2(pixel), f->view);
        if (ahead[i] == 0) continue;
        if (chosen == 0 || (ahead[i] < chosen) == nearest) {
            chosen = ahead[i];
            which = i;
        }
    }
    float3 lost = 0, whole = 0;
    float4 ways = 0, guide = 0;
    if (chosen > 0) {
        const int2 own = tile * kTile + int2(which % 4, which / 4);
        const float3 point = view_ray(uint2(own), f->view) * chosen, plane = geometric_normal_at(uint2(own));
        guide = float4(oct_encode(plane), min(chosen, kMost), which);
        for (int i = 0; i < 16; ++i) {
            if (ahead[i] == 0) continue;
            const int3 at = int3(tile * kTile + int2(i % 4, i / 4), 0);
            // Within a tile the plane alone is asked: to read 16 normals took a tenth of all these passes' time.
            const float weight = alike(point, plane, view_ray(uint2(at.xy), f->view) * ahead[i], plane) / 16;
            if (weight < 0.01 / 16) continue;
            whole += weight * whole_light.Load(at).rgb;
            const float3 here = lost_light.Load(at).rgb;
            if (!any(here > 0)) continue;               // mostly so
            const float3 way = shadow_way.Load(at).xyz;
            lost += weight * here;
            ways += (way.z > 0 ? weight * brightness(here) : 0) * float4(way, 1);
        }
    }
    out_guide[id.xy] = guide;
    out_lost[id.xy] = round_to_half(float4(lost, 0));
    out_whole[id.xy] = round_to_half(float4(whole, 0));
    out_ways[id.xy] = round_to_half(ways);
}
// book-end: tiles

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_ways(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    const int2 tile = int2(id.xy);
    if (!inside(tile)) return;
    const float4 guide = in_guide.Load(int3(tile, 0));
    float4 sum = 0;
    float total = 0;
    if (guide.z > 0) {
        const float3 point = point_of(tile, guide, f->view), plane = oct_decode(guide.xy);
        for (int i = 0; i < 9; ++i) {
            const int2 at = tile + push.spacing * int2(i % 3 - 1, i / 3 - 1);
            if (!inside(at)) continue;
            const float4 there = in_guide.Load(int3(at, 0));
            if (there.z <= 0) continue;
            const float weight = (i == 4 ? 4 : i % 2 != 0 ? 2 : 1) * alike(point, plane, point_of(at, there, f->view), oct_decode(there.xy));
            sum += weight * in_ways.Load(int3(at, 0));
            total += weight;
        }
    }
    out_ways[id.xy] = round_to_half(total > 0 ? sum / total : float4(0));
}

// book-begin: widen
// How many passes a place gets: the farther away the thing is that casts a shadow,
// the softer is its edge, and the wider the light may be averaged without
// washing it out. A pass with `spacing` s adds s * s / 2 to the variance of the
// pixels' distances, so n of them make (4^n - 1) / 6 tiles squared.
float passes_wanted(ShadowFrame* f, float4 ways, float distance_ahead)
{
    if (!(ways.w > 0)) return f->options.w;
    const float metres = f->moved.w * ways.z / ways.w;
    const float pixels = metres / (distance_ahead * 2 * length(f->view.down.xyz) / f->view.size.y);
    const float wide = pixels / kTile;
    return 0.5 * log2(1 + 6 * max(wide * wide - 1.0 / 12, 0));      // a tile is a mean already
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_widen(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    const int2 tile = int2(id.xy);
    if (!inside(tile)) return;
    const int3 here = int3(tile, 0);
    const float4 guide = in_guide.Load(here);
    float3 lost = in_lost.Load(here).rgb, whole = in_whole.Load(here).rgb;
    if (guide.z > 0) {
        const float part = saturate(passes_wanted(f, in_ways.Load(here), guide.z) - push.number);
        if (part > 0) {
            const float3 point = point_of(tile, guide, f->view), plane = oct_decode(guide.xy);
            float3 lost_sum = 0, whole_sum = 0;
            float total = 0;
            for (int i = 0; i < 9; ++i) {
                const int2 at = tile + push.spacing * int2(i % 3 - 1, i / 3 - 1);
                if (!inside(at)) continue;
                const float4 there = in_guide.Load(int3(at, 0));
                if (there.z <= 0) continue;
                const float weight = (i == 4 ? 4 : i % 2 != 0 ? 2 : 1) * alike(point, plane, point_of(at, there, f->view), oct_decode(there.xy));
                lost_sum += weight * in_lost.Load(int3(at, 0)).rgb;
                whole_sum += weight * in_whole.Load(int3(at, 0)).rgb;
                total += weight;
            }
            lost = lerp(lost, lost_sum / total, part);
            whole = lerp(whole, whole_sum / total, part);
        }
    }
    out_lost[id.xy] = round_to_half(float4(lost, 0));
    out_whole[id.xy] = round_to_half(float4(whole, 0));
}
// book-end: widen

// book-begin: remember
// What earlier frames knew of the place a shadow has come from.
struct Past {
    float3 lost, whole;
    float frames;               // 0: nothing is known of it
};
// place: in the previous picture, in tiles, their middles at halves. point: relative to the previous camera.
Past past_at(ShadowFrame* f, float2 place, float3 point, float3 plane)
{
    Past past = {};
    const float2 from = place - 0.5, low = floor(from), part = from - low;
    if (!all(abs(from) < 30000)) return past;           // also false for NaN
    float total = 0;
    for (int i = 0; i < 4; ++i) {
        const int2 step = int2(i & 1, i >> 1), at = int2(low) + step;
        if (!inside(at)) continue;
        const float4 there = past_guide.Load(int3(at, 0));
        if (there.z <= 0) continue;
        const float weight = (step.x == 1 ? part.x : 1 - part.x) * (step.y == 1 ? part.y : 1 - part.y) *
                             alike(point, plane, point_of(at, there, f->previous), oct_decode(there.xy));
        const float4 whole = past_whole.Load(int3(at, 0));
        past.lost += weight * past_lost.Load(int3(at, 0)).rgb;
        past.whole += weight * whole.rgb;
        past.frames += weight * whole.a;
        total += weight;
    }
    if (total < 0.1 * kLittle) return {};
    past.lost /= total;
    past.whole /= total;
    past.frames /= total;
    return past;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_remember(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    const int2 tile = int2(id.xy);
    if (!inside(tile)) return;
    const int3 here = int3(tile, 0);
    const float4 guide = in_guide.Load(here), ways = in_ways.Load(here);
    float3 lost = in_lost.Load(here).rgb, whole = in_whole.Load(here).rgb;
    float frames = 0;
    if (guide.z > 0) {
        frames = 1;
        if ((f->options.x & kRemembers) != 0) {
            // The ground has moved in the picture, if the camera has; and the shadow over the ground.
            const float2 ground = f->options.z == kCameraForgotten ? float2(0) : motion_image.Load(int3(pixel_of(tile, guide.w, f), 0));
            const float2 shadow = ways.w > 0 && f->options.z != kShadowStays ? ways.xy / ways.w : float2(0);
            const float3 point = point_of(tile, guide, f->view) + f->moved.xyz, plane = oct_decode(guide.xy);
            Past past = past_at(f, float2(tile) + 0.5 + (ground + shadow) / kTile, point, plane);
            if (past.frames == 0) past = past_at(f, float2(tile) + 0.5 + ground / kTile, point, plane);
            if (past.frames > 0) {
                frames = min(past.frames + 1, float(f->options.y));
                lost = lerp(past.lost, lost, 1 / frames);
                whole = lerp(past.whole, whole, 1 / frames);
            }
        }
    }
    out_lost[id.xy] = round_to_half(float4(lost, 0));
    out_whole[id.xy] = round_to_half(float4(whole, frames));
}
// book-end: remember

// book-begin: left
// The share of a surface's light that moving things take away: from the four
// tiles around it, as far as they show the same surface. One that no tile has
// looked at, such as a leaf, gets what is known around it.
float3 share_at(ShadowFrame* f, int2 pixel, float3 point)
{
    const float2 from = (float2(pixel) + 0.5) / kTile - 0.5, low = floor(from), part = from - low;
    const float3 plane = geometric_normal_at(uint2(pixel));
    float3 lost = 0, whole = 0;
    for (int i = 0; i < 4; ++i) {
        const int2 step = int2(i & 1, i >> 1), at = clamp(int2(low) + step, 0, tiles(f) - 1);
        const float4 guide = in_guide.Load(int3(at, 0));
        if (guide.z <= 0) continue;
        const float weight = (step.x == 1 ? part.x : 1 - part.x) * (step.y == 1 ? part.y : 1 - part.y) *
                             (alike(point, plane, point_of(at, guide, f->view), oct_decode(guide.xy)) + 0.001);
        lost += weight * in_lost.Load(int3(at, 0)).rgb;
        whole += weight * in_whole.Load(int3(at, 0)).rgb;
    }
    return saturate(lost / max(whole, 1e-6));
}

// In the picture stands more than the light in question: what glows, the sun,
// mirrors, panes, and fog in front of everything. That does not get darker.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_left(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    if (any(id.xy >= f->view.size.xy)) return;
    const int3 here = int3(int2(id.xy), 0);
    float3 left = 1;
    const float ahead = distance_at(id.xy, f->view);
    if (ahead > 0 && moved_image.Load(here).a == 0) {
        const float3 share = share_at(f, here.xy, view_ray(id.xy, f->view) * ahead);
        // Mostly nothing is taken away, and then the material need not be read.
        if (any(share > kUnseen)) {
            const GSurface g = load_surface(id.xy, f->view);
            const MaterialShares shares = material_shares(g.surface, normalize(f->view.camera.xyz - g.position));
            const float4 pane = (f->options.x & kPanes) != 0 && f->options.z != kPaneForgotten ? pane_image.Load(here) : float4(0);
            float3 light = diffuse_image.Load(here).rgb * shares.diffuse;
            if (pane.a > 0) light = diffuse_image.Load(here).rgb * (shares.diffuse + shares.specular) * pane.rgb;    // as realtime_compose does it
            else if (!is_mirror(g.surface)) light += specular_image.Load(here).rgb * shares.specular;
            const float4 lit = picture[id.xy];      // a: how much of it fog and steam let through
            // Asked for the others' part, not for this light's: where a path has found
            // nothing, and nobody has filtered that yet, both are 0 and all of it gets darker.
            const float3 others = max(lit.rgb - light * lit.a, 0) / max(lit.rgb, 1e-6);
            left = 1 - share * (f->options.z == kBlackStaysLit ? saturate(light * lit.a / max(lit.rgb, 1e-6)) : 1 - others);
        }
    }
    out_left[id.xy] = round_to_half(float4(left, 1));
}
// book-end: left

// book-begin: even
// Where one surface ends in front of another, what is left jumps. The finished
// picture is larger than this one, and its edges are smooth: a jump laid over it
// would show as a jagged seam. So only a blurred version is laid over it, and
// what that lacks goes into the picture that the upscaler gets: to it, that is
// an edge like any other.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_even(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    if (any(id.xy >= f->view.size.xy)) return;
    const int2 pixel = int2(id.xy), last = int2(f->view.size.xy) - 1;
    const float3 own = in_left.Load(int3(pixel, 0)).rgb;
    float3 even = 0;
    for (int i = 0; i < 9; ++i) {
        const int2 at = clamp(pixel + int2(i % 3 - 1, i / 3 - 1), 0, last);
        even += (i == 4 ? 4 : i % 2 != 0 ? 2 : 1) * in_left.Load(int3(at, 0)).rgb;
    }
    even = f->options.z == kNoEvenEdges ? own : max(even / 16, 0.01);
    out_left[id.xy] = float4(even, 1);
    if (all(even == own)) return;
    const float4 lit = picture[id.xy];
    picture[id.xy] = round_to_half(float4(min(lit.rgb * own / even, kMost), lit.a));
}
// book-end: even

// book-begin: lay
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_shadow_lay(uint3 id : SV_DispatchThreadID)
{
    ShadowFrame* f = push.frame;
    const float2 size = f->jitter.zw;
    if (any(float2(id.xy) >= size)) return;
    const float2 at = (float2(id.xy) + 0.5) / size + f->jitter.xy / float2(f->view.size.xy);
    const float3 left = in_left.SampleLevel(between, at, 0).rgb;
    const bool show = (f->options.x & kShow) != 0;
    if (all(left == 1) && !show) return;
    const float4 lit = show ? float4(1) : picture[id.xy];
    picture[id.xy] = round_to_half(float4(lit.rgb * left, lit.a));
}
// book-end: lay
