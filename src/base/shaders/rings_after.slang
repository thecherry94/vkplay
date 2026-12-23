// Rings on puddles, drawn when everything else is done (base/rain.h). The
// denoiser and the upscaler have seen level water, so rings can neither make
// them restless nor leave a trail in their memory.
//
//   cs_rings_look  a ring tilts the water, and what it mirrors then is seen
//                  somewhere else in the level picture already. Each pixel of
//                  water finds out where, and keeps the light from there.
//   cs_rings_put   puts what was kept into the picture. Two passes, because
//                  the one pixel still needs what the other has shown.
import gbuffer;
import half_float;
import rain_data;
import rain_rings;

// Must match RingsFrame in base/rain.h.
struct RingsFrame {
    ViewRays view;              // at output size, without jitter
    ViewRays drawn;             // as the G-buffer was drawn
    Rain rain;
    uint2* kept;                // per pixel of the output: light as three 16-bit floats, and in bit 48 whether a ring is there
    uint distance_in_x;         // of `mirrored`; otherwise in w
    uint unused;
};
struct Push {
    RingsFrame* frame;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] Texture2D<float4> mirrored;       // how far from the water the thing is that it mirrors; 0: no mirror

static const float SAME_LEVEL = 0.03;   // metres between two places of the same puddle

// Deliberate mistakes (--set break=N): rings shift the picture the wrong way;
// they show what stands beside the puddle.
static const uint kRingsWrongWay = 207, kRingsShowAnything = 208;

struct Water {
    bool exists;
    float height, distance;     // of its surface; to the mirrored thing
};
// at: from 0 to 1 over the picture.
Water water_at(RingsFrame* f, float2 at)
{
    Water w = {};
    if (!(all(at >= 0) && all(at < 1))) return w;
    const uint2 pixel = min(uint2(at * float2(f->drawn.size.xy)), f->drawn.size.xy - 1);
    const GSurface g = load_surface(pixel, f->drawn);
    w.exists = g.exists && g.surface.roughness <= kWaterRoughness && g.surface.n.y >= 0.8;
    w.height = g.position.y;
    if (w.exists) {
        const float4 stored = mirrored.Load(int3(int2(pixel), 0));
        w.distance = f->distance_in_x != 0 ? stored.x : stored.w;
    }
    return w;
}
float2 middle_of(uint2 pixel, RingsFrame* f) { return (float2(pixel) + 0.5) / float2(f->view.size.xy); }
uint place_of(uint2 pixel, RingsFrame* f) { return pixel.y * f->view.size.x + pixel.x; }
// Most of a picture is not smooth, and one image is enough to know that.
bool smooth(uint2 pixel, RingsFrame* f)
{
    return all(pixel < f->view.size.xy) && roughness_at(min(uint2(middle_of(pixel, f) * float2(f->drawn.size.xy)), f->drawn.size.xy - 1)) <= kWaterRoughness;
}

// book-begin: rings-shift
// Where in the level picture that is seen which water shows here, if it is
// tilted so that it mirrors `towards`. The mirror image of a thing stands as
// deep below the water as the thing above it, whoever looks; so the way to it
// leads through the place that is looked for. How far away the thing is only
// the place itself knows: a first guess, then once more.
bool find(RingsFrame* f, float2 own, Water here, float3 at, float3 towards, out float2 found)
{
    const ViewRays view = f->view;
    found = own;
    float distance = here.distance;
    bool any = false;
    for (uint i = 0; i < 2; ++i) {
        const float3 thing = towards * min(distance, 10000);
        const float3 image = at - view.camera.xyz + float3(thing.x, -thing.y, thing.z);
        const float ahead = dot(image, view.ahead.xyz);
        if (!(ahead > 0)) break;
        const float3 off = image / ahead - view.forward.xyz;
        const float2 across = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz), dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz));
        float2 place = across * 0.5 + 0.5;
        Water there = water_at(f, place);
        // Beside the puddle, or behind something in front of it: then half as far.
        if (!any && !(there.exists && abs(there.height - here.height) < SAME_LEVEL) && f->rain.mistake != kRingsShowAnything) {
            place = lerp(own, place, 0.5);
            there = water_at(f, place);
        }
        const bool fits = there.exists && there.distance > 0 && abs(there.height - here.height) < SAME_LEVEL;
        if (!fits && !(f->rain.mistake == kRingsShowAnything && all(place >= 0) && all(place < 1))) break;
        found = place;
        any = true;
        if (!fits) break;
        distance = there.distance;
    }
    return any;
}
// book-end: rings-shift

// book-begin: rings-look
// Four places in a pixel, no two of them beside or above each other: nobody
// smooths the edges of rings later.
static const float4 WITHIN_X = float4(-0.375, -0.125, 0.125, 0.375), WITHIN_Y = float4(-0.125, 0.375, -0.375, 0.125);

// What a pixel of water shows. False: there is no ring.
bool ring_light(RingsFrame* f, uint2 pixel, out float3 light)
{
    light = 0;
    const float2 own = middle_of(pixel, f);
    const Water here = water_at(f, own);
    if (!here.exists || !(here.distance > 0)) return false;
    const ViewRays view = f->view;
    const float3 eye = view.camera.xyz;
    const float4 across = own.x * 2 - 1 + WITHIN_X * (2.0 / view.size.x), down = own.y * 2 - 1 + WITHIN_Y * (2.0 / view.size.y);
    const float4 ray_x = view.forward.x + across * view.right.x + down * view.down.x, ray_y = view.forward.y + across * view.right.y + down * view.down.y,
                 ray_z = view.forward.z + across * view.right.z + down * view.down.z;
    const float4 along = (here.height - eye.y) / ray_y;
    if (!(all(along > 0) && all(along < 1000))) return false;
    const float4 x = eye.x + along * ray_x, z = eye.z + along * ray_z;
    const float share = seen_share(level_footprint(float3(x.x, here.height, z.x) - eye, 2 * length(view.down.xyz) / float(view.size.y)));
    float4 slope_x, slope_z;
    if (!(share > 0) || !ring_slopes(f->rain, x, z, here.height, slope_x, slope_z)) return false;
    const float steep = f->rain.mistake == kRingsWrongWay ? -share : share;
    for (uint i = 0; i < 4; ++i) {
        const float3 n = normalize(float3(-slope_x[i] * steep, 1, -slope_z[i] * steep));
        float2 place = own;
        if (n.y < 1) find(f, own, here, float3(x[i], here.height, z[i]), reflect(normalize(float3(ray_x[i], ray_y[i], ray_z[i])), n), place);
        light += hdr[min(uint2(place * float2(view.size.xy)), view.size.xy - 1)].rgb / 4;
    }
    return true;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_rings_look(uint3 id : SV_DispatchThreadID)
{
    RingsFrame* f = push.frame;
    if (!smooth(id.xy, f)) return;                  // the other pass asks the same
    float3 light;
    const bool ring = ring_light(f, id.xy, light);
    const uint3 bits = half_bits(round_to_half(float4(clamp(light, 0, 65000), 0)).rgb);
    f->kept[place_of(id.xy, f)] = ring ? uint2(bits.x | bits.y << 16, bits.z | 1u << 16) : uint2(0);
}
// book-end: rings-look

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_rings_put(uint3 id : SV_DispatchThreadID)
{
    RingsFrame* f = push.frame;
    if (!smooth(id.xy, f)) return;
    const uint2 kept = f->kept[place_of(id.xy, f)];
    if (kept.y >> 16 == 0) return;
    hdr[id.xy] = float4(from_half_bits(uint3(kept.x & 0xffff, kept.x >> 16, kept.y & 0xffff)), 1);
}
