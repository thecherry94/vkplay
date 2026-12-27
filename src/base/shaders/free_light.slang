// The light of free lamps (free_lamps.slang) on what the camera sees. A pass of its own beside the paths: it needs a tenth of what they have to
// remember, and since no lamp of these can be found by chance, the two have nothing to weigh against each other. What it makes is light as it
// comes to the camera, material included; realtime_compose.slang adds it. All light that has bounced is the paths' business.
//
// Set 0 is the texture table, set 1 that of realtime_paths.slang.
import free_lamps;
import gbuffer;
import leaves;
import path_features;
import path_surface;
import pathtrace;
import pbr;
import random;
import raytrace;
import realtime_frame;
import realtime_paths;
import scene_data;
import sun_ray;         // leaving_offset
import surface_mark;

[[vk::binding(30, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_image;

// What is laid over the finished picture, for cs_lay_over (realtime_compose.slang).
// free_over: light without any shadow, which has no noise. a: how wide the edge of a shadow is here, in metres; 0: nothing is in the way.
// free_blocked: how much of that light does not get here. a: the share of it of which this pixel does not know.
[[vk::binding(31, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_over;
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_blocked;        // the paths have something else there

static const uint kFreeSeldomUnpaid = 969;  // by day a ray to a weak lamp is sent now and then, and counts once
static const float FREE_SELDOM = 1.0 / 16;

// The light of a pixel on its two ways.
struct FreeSum {
    float3 usual;               // with all other light, to the denoiser
    float3 over, blocked;       // past it: as it is without shadows, and what is missing of that
    float3 unknown;             //   the part of `over` that no ray was sent for
    float width;                // of the shadow's edge, metres
};

// book-begin: free-rays
// The lamp that is brightest here has a ray to itself, and all others share one. Chance has a part only in where on the ball a ray ends, which makes the edges of shadows soft,
// and in which of the others is asked. What a lamp lights is worked out from its middle.
//
// If the light is to go past the denoiser, the two brightest have a ray each, and there is a third for the others, if there are any. Then what all of the best bring is added up
// without any chance, and the rays only say how much of it is blocked. All of them take this way, however many: a lamp that had to change its way when another overtakes it would
// flicker, since the denoiser takes some frames to show what it gets, and to forget what it no longer gets. pixel: how large one is on this surface, metres.
void from_lamps(Frame f, Surface s, float3 plane, float3 v, float3 origin, float pixel, inout Random random, inout uint gave_up, inout FreeSum sum)
{
    const FreeLampsRef lamps = f->paths.lights.free;
    const uint mistake = f->paths.options.z;
    const bool apart = lamps.apart != 0;
    const FreeChoice c = free_choose(lamps, s, plane, v, origin, apart ? 2 : 1, mistake, random);
    float3 left = c.all;
    for (uint i = 0; i < 3; ++i) {
        const float2 u = float2(random_next(random), random_next(random));
        if (c.lamps[i] == NO_FREE_LAMP) continue;
        const FreeLamp lamp = lamps.lamps[c.lamps[i]];
        const FreeLight l = free_light(lamp, origin, mistake);
        // Before the ray, so that nothing of the surface has to be remembered while it is under way.
        Returned both = returned(l, s, v, mistake);
        if (l.claim > 0 && mistake != kBodyBlurred) both.sharp = sharp_beside_body(lamp, s, v, origin, u, mistake);
        const float times = i == 2 ? c.counts : 1;
        float3 returns = apart ? both.broad : (both.broad + both.sharp) * times, usual = apart ? both.sharp * times : float3(0);
        bool past = apart;
        if (apart && i == 2) {
            left = max(left, 0);
            past = !c.drawn;
            if (past) returns = left;                               // one ray says for all of them whether they get here
            else {
                returns *= times;                                   // it stands for lamps that are not among the best: those go the usual way
                sum.over += left;
                sum.unknown += left;
            }
        }
        left -= returns;
        // By day most of what a torch lights is nothing beside daylight. There a ray goes only now and then, and counts for more (`seldom` in lights.slang).
        const float noticed = f->paths.lights.noticed;
        if (noticed > 0 && !apart) {
            const float asks = clamp(free_bright(l.light) * (i == 2 ? c.counts : 1) / noticed, FREE_SELDOM, 1);
            if (random_next(random) >= asks) continue;
            if (mistake != kFreeSeldomUnpaid) returns /= asks;
        }
        float blocked_at;
        const float3 share = reaching(f, origin, ray_to_ball(lamp, origin, u), 1, gave_up, blocked_at);
        sum.usual += (past ? usual : usual + returns) * share;
        if (!past) continue;
        sum.over += returns;
        sum.blocked += returns * (1 - share);
        if (any(share > 0)) continue;
        sum.width = max(sum.width, 2 * abs(lamp.radius) * blocked_at / max(1 - blocked_at, 0.02));
        // Where one of several is asked by chance, neighbours have asked others, and more of them have to be heard.
        if (i == 2) sum.width = max(sum.width, 12 * pixel * (1 - c.likely));
    }
}
// book-end: free-rays

// Never: these are not features that anybody has.
bool never()
{
    __target_switch
    {
    case cpp: return false;
    default: return pipeline_features == 0xffffffff;
    }
}

void light_pixel(uint3 id)
{
    Frame f = whole_frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;
    // For the validation layers, who take the paths beside this for writers of that image, and this for a reader who does not wait: see clear_paths.slang.
    if (never()) hdr_image[pixel] = 0;
    GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists || shows_clear(f, pixel)) {           // glass and water: clear_paths.slang
        free_image[pixel] = 0;
        if (f->paths.lights.free.apart != 0) free_over[pixel] = free_blocked[pixel] = 0;
        return;
    }
    const uint mistake = f->paths.options.z;
    const float3 eye = f->paths.view.camera.xyz;
    const float offset = leaving_offset(g.position, eye);
    Random random = random_start(pixel, ((mistake == kFrozenNoise ? 0 : f->options.x) + f->paths.options.y * 0x9E3779B9u) ^ 0x3c6ef372u);
    Leaf leaf = {0, float3(1)};
    if (has(f, kLeavesInShader)) leaf = leaf_at(hdr_image[pixel].a, f->paths.scene.materials, g.surface, mistake);      // and says so if it is without a skin
    if (has(f, kBareInShader)) g.surface.finish = finish_at(hdr_image[pixel].a, mistake);
    uint gave_up = 0;
    FreeSum sum = {float3(0), float3(0), float3(0), float3(0), 0};
    const float size = 2 * length(f->paths.view.down.xyz) * max(dot(g.position - eye, f->paths.view.ahead.xyz), 0.01) / f->paths.view.size.y;
    // Cloth and leaves have two sides, and both are lit: paths choose one by chance, but here nothing else is left to chance.
    for (uint side = 0; side < (leaf.share > 0 ? 2 : 1); ++side) {
        Surface s = g.surface;
        float3 plane = g.geometric_normal, v = normalize(eye - g.position);
        if (leaf.share > 0) leaf_side(s, plane, v, leaf, side == 1);
        from_lamps(f, s, plane, v, g.position + plane * offset, size, random, gave_up, sum);
    }
    free_image[pixel] = float4(usable(f, sum.usual), 1);
    if (f->paths.lights.free.apart != 0) {
        free_over[pixel] = float4(usable(f, sum.over), sum.width);
        free_blocked[pixel] = float4(usable(f, sum.blocked), saturate(free_bright(sum.unknown) / max(free_bright(sum.over), 1e-9)));
    }
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_free_light(uint3 id : SV_DispatchThreadID) { light_pixel(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_free_light_small(uint3 id : SV_DispatchThreadID) { light_pixel(id); }
