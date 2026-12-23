// Rain on window panes, over the finished picture (base/pane_drops.h).
//
//   cs_pane_tracks what runs down the pane, once for all pixels.
//   cs_pane_look   for every pixel of a pane: which drop is there, and what one
//                  sees through it. A drop is a small, strong lens. It shows what
//                  is behind the pane upside down, and nearly all of that is in
//                  the picture already.
//   cs_pane_put    puts what was found into the picture. Two passes, because
//                  the one pixel still needs what the other has shown.
//
// Where drops are: pane_water.slang.
import gbuffer;
import pane_water;

static const uint MOST_PANES = 4;       // kMostWetPanes
// Must match PaneDropsFrame there.
struct PaneDropsFrame {
    ViewRays view;                  // at output size, without jitter
    PaneRain rain;
    uint2 depths;                   // size of the depth picture
    uint* kept;                     // for each pixel of the output: the light that a drop there shows, packed; 0: there is none
    WetPane panes[MOST_PANES];
};
struct Push {
    uint pane, first;               // first: the first tile, x, and in the upper 16 bits y
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
// A uniform buffer: every pixel reads nearly all of it, and a GPU keeps such a one close by.
[[vk::binding(6, 1)]] ConstantBuffer<PaneDropsFrame> frame;

// In metres: kDropsSeenTo. From there on nothing is drawn, up to CLEAR_TO all of it.
static const float SEEN_TO = 3.2, CLEAR_TO = 2.0;
static const float WATER = 1.333;       // how much it bends light

// Deliberate mistakes (--set break=N): drops show what is behind them the right
// way up; they are seen through what stands before the pane. More are in
// pane_water.slang and pane_drops.h.
static const uint kUpright = 300, kThroughAll = 304;

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_pane_tracks(uint3 id : SV_DispatchThreadID)
{
    if (id.x < LANES && id.y < ROWS) find_tracks(frame.rain, frame.panes[min(push.pane, MOST_PANES - 1)], id.x, id.y);
}

// ---- What it shows ----------------------------------------------------------------------

// book-begin: bend
// Light on its way through a surface, after Snell. `into`: how much slower light is
// behind it than before it. False: none gets through, all of it is thrown back.
bool bend(float3 way, float3 normal, float into, out float3 bent)
{
    const float cosine = -dot(way, normal), k = 1 - (1 - cosine * cosine) / (into * into);
    bent = way / into + (cosine / into - sqrt(max(k, 0))) * normal;
    return cosine > 0 && k > 0;
}
// Through the round side of a drop and through the flat one, on which the pane
// is: glass between two parallel faces changes nothing. From inside a room it is the
// other way round. False: no light comes this way. That happens to one who looks along the
// pane, on the far side of a drop.
bool through_drop(WetPane p, float2 lean, float3 way, out float3 bent)
{
    const float3 out = p.out.xyz, round = normalize(p.right.xyz * lean.x + p.down.xyz * lean.y + out * sqrt(max(1 - dot(lean, lean), 0)));
    float3 inside;
    if (dot(way, out) < 0) return bend(way, round, WATER, inside) && bend(inside, out, 1 / WATER, bent);
    bent = way;
    return bend(way, -out, WATER, inside) && bend(inside, -round, 1 / WATER, bent);
}
// book-end: bend

// Into the space from 0 to 1, by folding what is outside over its edges.
float2 folded(float2 x) { return 1 - abs(1 - 2 * frac(x / 2)); }

// Light in 32 bits: one exponent for all three colours, and 9 bits for each. Never 0.
uint packed_light(float3 light)
{
    const float3 x = select(light > 0, min(light, 65000), float3(0));
    const float most = max(max(x.r, x.g), max(x.b, 1.0 / 32768));
    const uint exponent = (asuint(most) >> 23) - 111;       // most < 2^(exponent - 15)
    const uint3 parts = min(uint3(x * exp2(24 - float(exponent)) + 0.5), 511);
    return parts.r | parts.g << 9 | parts.b << 18 | exponent << 27;
}
float3 unpacked_light(uint bits) { return float3(bits & 511, bits >> 9 & 511, bits >> 18 & 511) * exp2(float(bits >> 27) - 24); }

struct Seen {
    float3 eye, own;                // own: the light of the pixel without the drop
    float away;                     // metres to what is behind the pane there, from the pane
};
// book-begin: fetch
// The light that comes to the pane from a direction. What lies there is assumed to
// be as far behind the pane as what the pixel shows without the drop. The eye
// sees that place through the pane, too, at another spot: from there the light is fetched. Beyond the
// edge of the pane there is only the wall, so the way there is folded back.
float3 behind(WetPane p, Seen s, float3 at, float3 way)
{
    const float3 thing = at + way * s.away, out = p.out.xyz;
    const float to_pane = dot(p.corner.xyz - s.eye, out), to_thing = dot(thing - s.eye, out);
    const float3 spot = s.eye + (thing - s.eye) * (to_pane / to_thing) - p.corner.xyz;
    const float2 along = float2(dot(spot, p.right.xyz), dot(spot, p.down.xyz));
    float2 edges = folded(in_edges(p, along));
    if (p.corner.w > 0 && edges.x + edges.y > 1) edges = 1 - edges.yx;
    const float3 from_eye = p.corner.xyz + edges.x * p.edge1.xyz + edges.y * p.edge2.xyz - s.eye;
    const ViewRays view = frame.view;
    const float ahead = dot(from_eye, view.ahead.xyz);
    if (!(ahead > 0.01)) return s.own;
    const float3 off = from_eye / ahead - view.forward.xyz;
    const float2 place = folded(float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz), dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz)) * 0.5 + 0.5);
    // Somebody may stand between the eye and the pane there. The depths may have
    // fewer pixels than the picture: at an edge, one of the two closest knows of it.
    const float2 depth = place * float2(frame.depths) - 0.5;
    const float2 closest = float2(distance_at(min(uint2(max(depth, 0)), frame.depths - 1), view), distance_at(min(uint2(max(depth + 1, 0)), frame.depths - 1), view));
    if (any(closest > 0 && closest < ahead) && frame.rain.mistake != kThroughAll) return s.own;
    return hdr[min(uint2(place * float2(view.size.xy)), view.size.xy - 1)].rgb;
}
// book-end: fetch

// book-begin: pane-look
// Four places in a pixel, no two of them beside or above each other: nobody
// smooths the edges of drops later.
static const float2 WITHIN[4] = { float2(-0.375, -0.125), float2(-0.125, 0.375), float2(0.125, -0.375), float2(0.375, 0.125) };

// The place on the pane that the middle of a block of 2 x 2 pixels shows.
struct Place {
    float2 at;                      // metres along right and down, from the pane's corner
    float2 right, down;             // how far one goes on the pane with a step of one pixel to the right, and down
    float3 ray, ray_right, ray_down;        // the line of sight, advancing by 1 along the viewing direction, and its steps
    float ahead, distance;          // of the pane, along the viewing direction and along the ray
};
// False: it shows no pane, or one that is too far away.
bool place_of(WetPane p, uint2 pixel, out Place place)
{
    place = {};
    const ViewRays view = frame.view;
    const float3 out = p.out.xyz, to_corner = p.corner.xyz - view.camera.xyz;
    const float2 middle = (float2(pixel) + 1) / float2(view.size.xy) * 2 - 1;
    const float3 ray = view.forward.xyz + middle.x * view.right.xyz + middle.y * view.down.xyz;
    const float towards = 1 / dot(ray, out), ahead = dot(to_corner, out) * towards;
    place.ray = ray;
    place.ray_right = 2.0 / float(view.size.x) * view.right.xyz;
    place.ray_down = 2.0 / float(view.size.y) * view.down.xyz;
    place.ahead = ahead;
    place.distance = ahead * length(ray);
    if (!(ahead > 0.05 && place.distance < SEEN_TO)) return false;
    const float3 on_pane = ray * ahead - to_corner;
    place.at = float2(dot(on_pane, p.right.xyz), dot(on_pane, p.down.xyz));
    const float3 step_right = ahead * (place.ray_right - ray * dot(place.ray_right, out) * towards), step_down = ahead * (place.ray_down - ray * dot(place.ray_down, out) * towards);
    place.right = float2(dot(step_right, p.right.xyz), dot(step_right, p.down.xyz));
    place.down = float2(dot(step_down, p.right.xyz), dot(step_down, p.down.xyz));
    return true;
}

// What a pixel shows, given how water leans there on average, and in how much of it there is some. Packed.
uint shown(WetPane p, Place place, uint2 pixel, float2 aside, float2 lean, float covered)
{
    const ViewRays view = frame.view;
    const float2 at = place.at + aside.x * place.right + aside.y * place.down, edges = in_edges(p, at), middle = (float2(pixel) + 0.5) / float2(view.size.xy);
    if (!(all(edges >= 0) && all(edges <= 1) && (p.corner.w == 0 || edges.x + edges.y <= 1))) return 0;
    const float stands = distance_at(min(uint2(middle * float2(frame.depths)), frame.depths - 1), view), surface = stands > 0 ? stands : 1000;
    if (surface < place.ahead + 0.004 && frame.rain.mistake != kThroughAll) return 0;
    const float3 ray = place.ray + aside.x * place.ray_right + aside.y * place.ray_down;
    Seen s;
    s.eye = view.camera.xyz;
    s.own = hdr[pixel].rgb;
    s.away = clamp((surface - place.ahead) * length(ray), 0.3, 10);
    float3 bent;
    const bool passes = through_drop(p, frame.rain.mistake == kUpright ? -lean : lean, normalize(ray), bent);
    const float3 light = passes ? behind(p, s, p.corner.xyz + at.x * p.right.xyz + at.y * p.down.xyz, bent) : 0.25 * s.own;
    return packed_light(lerp(s.own, light, covered * (1 - smoothstep(CLEAR_TO, SEEN_TO, place.distance))));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_pane_look(uint3 id : SV_DispatchThreadID)
{
    const WetPane p = frame.panes[min(push.pane, MOST_PANES - 1)];
    const uint2 size = frame.view.size.xy, block = id.xy * 2 + uint2(push.first & 0xffff, push.first >> 16) * 8;
    if (any(block >= size)) return;
    // The water of all four pixels is looked for at once.
    Place place;
    Around a = nothing_around();
    if (place_of(p, block, place)) a = around(frame.rain, p, place.at, 0.9 * (length(place.right) + length(place.down)));
    for (uint i = 0; i < 4; ++i) {
        const uint2 pixel = block + uint2(i & 1, i >> 1);
        if (any(pixel >= size)) continue;
        const float2 aside = float2(i & 1, i >> 1) - 0.5;
        float3 lean = 0;                // the sum of how water leans at four places, and at how many there is some
        for (uint k = 0; k < 4 && a.any; ++k) {
            const Water w = water_at(a, (aside.x + WITHIN[k].x) * place.right + (aside.y + WITHIN[k].y) * place.down);
            if (w.there) lean += float3(w.lean, 1);
        }
        frame.kept[pixel.y * size.x + pixel.x] = lean.z > 0 ? shown(p, place, pixel, aside, lean.xy / lean.z, lean.z / 4) : 0;
    }
}
// book-end: pane-look

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_pane_put(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy + uint2(push.first & 0xffff, push.first >> 16) * 8, size = frame.view.size.xy;
    if (any(pixel >= size)) return;
    const uint kept = frame.kept[pixel.y * size.x + pixel.x];
    if (kept != 0) hdr[pixel] = float4(unpacked_light(kept), 1);
}
