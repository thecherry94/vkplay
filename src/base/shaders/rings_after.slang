// Rings on puddles, drawn when everything else is done (base/rain.h). The
// denoiser and the upscaler have seen level water, so rings can neither make
// them restless nor leave a trail in their memory.
//
//   cs_rings_tiles which tiles of 8 x 8 pixels have water that a ring touches,
//                  and which rings. Only they are looked at further.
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
    uint* work;                 // for vkCmdDispatchIndirect: 64, rows of 64 tiles, 1; then the number of tiles
    uint4* tiles;               // x: which one, from the left and (upper 16 bits) from the top; y: first square, zw: rings_near
    uint2* kept;                // 64 for each of them: light as three 16-bit floats, and in bit 48 whether a ring is there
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
// The middle of the pixel in which a place lies. The light is fetched from that
// pixel, so it is also asked whether there is water: beside it, the G-buffer,
// which may be smaller, can say something else.
float2 middle_near(float2 at, RingsFrame* f) { return (floor(at * float2(f->view.size.xy)) + 0.5) / float2(f->view.size.xy); }
float pixel_angle(RingsFrame* f) { return 2 * length(f->view.down.xyz) / float(f->view.size.y); }     // roughly

uint add_to(uint* counter, uint amount)
{
    uint before;
    __target_switch
    {
    case cpp: before = *counter; *counter += amount;        // a test, with a single thread
    default: InterlockedAdd(*counter, amount, before);
    }
    return before;
}

// book-begin: rings-tiles
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_rings_tiles(uint3 id : SV_DispatchThreadID)
{
    RingsFrame* f = push.frame;
    const uint2 size = f->view.size.xy, drawn = f->drawn.size.xy;
    if (any(id.xy * 8 >= size)) return;
    // The pixels of the G-buffer that this tile shows, and the rectangle in
    // which their water lies.
    const float2 scale = float2(drawn) / float2(size);
    const uint2 from = uint2((float2(id.xy * 8) + 0.5) * scale), to = min(min(uint2((float2(id.xy * 8) + 7.5) * scale), from + 7), drawn - 1);
    const float3 eye = f->view.camera.xyz;
    const float angle = pixel_angle(f);
    float2 low = 1e30, high = -1e30;
    float top = -1e30, finest = 1e30, margin = 0;
    for (uint y = from.y; y <= to.y; ++y) {
        for (uint x = from.x; x <= to.x; ++x) {
            if (roughness_at(uint2(x, y)) > kWaterRoughness) continue;      // most of a picture ends here
            const GSurface g = load_surface(uint2(x, y), f->drawn);
            if (!g.exists) continue;
            const float3 away = g.position - eye;
            const float distance = length(away);
            low = min(low, g.position.xz);
            high = max(high, g.position.xz);
            top = max(top, g.position.y);
            finest = min(finest, level_footprint(away, angle));
            // How deep a pixel reaches at a flat angle: the four looks lie around its middle.
            margin = max(margin, distance * distance * angle / (scale.y * max(abs(away.y), 0.02 * distance)));
        }
    }
    if (!(low.x <= high.x) || !(seen_share(0.8 * finest) > 0)) return;
    int2 first;
    const uint2 near_by = rings_near(f->rain, low - margin, high + margin, top, first);
    if (all(near_by == 0)) return;
    const uint slot = add_to(&f->work[3], 1);
    if (slot % 64 == 0) add_to(&f->work[1], 1);
    f->tiles[slot] = uint4(id.x | id.y << 16, uint(first.x & 0xffff) | uint(first.y) << 16, near_by);
}
// book-end: rings-tiles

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
        float2 place = middle_near(across * 0.5 + 0.5, f);
        Water there = water_at(f, place);
        // Beside the puddle, or behind something in front of it: then half as far.
        if (!any && !(there.exists && abs(there.height - here.height) < SAME_LEVEL) && f->rain.mistake != kRingsShowAnything) {
            place = middle_near(lerp(own, place, 0.5), f);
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
bool ring_light(RingsFrame* f, uint2 pixel, uint4 tile, out float3 light)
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
    const float share = seen_share(level_footprint(float3(x.x, here.height, z.x) - eye, pixel_angle(f)));
    float4 slope_x, slope_z;
    if (!(share > 0) || !slopes_of(f->rain, int2(int(tile.y << 16) >> 16, int(tile.y) >> 16), tile.zw, x, z, slope_x, slope_z)) return false;
    const float steep = f->rain.mistake == kRingsWrongWay ? -share : share;
    for (uint i = 0; i < 4; ++i) {
        const float3 n = normalize(float3(-slope_x[i] * steep, 1, -slope_z[i] * steep));
        float2 place = own;
        if (n.y < 1) find(f, own, here, float3(x[i], here.height, z[i]), reflect(normalize(float3(ray_x[i], ray_y[i], ray_z[i])), n), place);
        light += hdr[min(uint2(place * float2(view.size.xy)), view.size.xy - 1)].rgb / 4;
    }
    return true;
}

// Which pixel a thread is for: 64 for each tile, and 64 tiles in a row.
bool own_pixel(RingsFrame* f, uint2 id, out uint place, out uint4 tile, out uint2 pixel)
{
    const uint slot = id.y * 64 + (id.x >> 6);
    place = slot * 64 + (id.x & 63);
    tile = 0;
    pixel = 0;
    if (slot >= f->work[3]) return false;
    tile = f->tiles[slot];
    pixel = uint2(tile.x & 0xffff, tile.x >> 16) * 8 + uint2(id.x & 7, id.x >> 3 & 7);
    return all(pixel < f->view.size.xy);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_rings_look(uint3 id : SV_DispatchThreadID)
{
    RingsFrame* f = push.frame;
    uint place;
    uint4 tile;
    uint2 pixel;
    if (!own_pixel(f, id.xy, place, tile, pixel)) return;
    float3 light;
    const bool ring = ring_light(f, pixel, tile, light);
    const uint3 bits = half_bits(round_to_half(float4(clamp(light, 0, 65000), 0)).rgb);
    f->kept[place] = ring ? uint2(bits.x | bits.y << 16, bits.z | 1u << 16) : uint2(0);
}
// book-end: rings-look

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_rings_put(uint3 id : SV_DispatchThreadID)
{
    RingsFrame* f = push.frame;
    uint place;
    uint4 tile;
    uint2 pixel;
    if (!own_pixel(f, id.xy, place, tile, pixel)) return;
    const uint2 kept = f->kept[place];
    if (kept.y >> 16 != 0) hdr[pixel] = float4(from_half_bits(uint3(kept.x & 0xffff, kept.x >> 16, kept.y & 0xffff)), 1);
}
