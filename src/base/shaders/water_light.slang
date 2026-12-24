// What waves make of the sun on the ground of a pool: a small picture, drawn anew in every
// frame. The surface is a fine net. Each of its triangles carries the light that falls on it
// down to the bottom, bent by the slope at its corners. Where it lands smaller than it was,
// the light is that much denser; where several land on each other, their light adds up.
// So no light is lost and none invented, and the mean of the picture is 1. With the light goes
// where it came in: from there one has to look whether something stands in the sun, so
// that the edge of a shadow trembles with the waves above it.
import water;

// Must match Push in base/water.cpp.
struct Push {
    Water* water;
    float4* net;                // of each corner of the net: where its light comes in and where it lands, x and z each
    float4 to_sun;
    uint2 cells;
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

// Each corner belongs to six triangles, and the slope of the water is the dear part of it. So
// first every corner once.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_net(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy > push.cells)) return;
    Water* w = push.water;
    // The net reaches a little beyond the walls: light that lands inside may have begun there.
    const float2 size = w.rect.zw - w.rect.xy, from = w.rect.xy + size * (1.1 * float2(id.xy) / float2(push.cells) - 0.05);
    push.net[id.y * (push.cells.x + 1) + id.x] = float4(from, lands(w, push.to_sun.xyz, from, push.mistake));
}

struct Carried {
    float4 position : SV_Position;
    nointerpolation float gathered : TEXCOORD0;     // its area on the surface, divided by that on the bottom
    float2 aside : TEXCOORD1;                       // from where still water would have let this light in to where it came in
};

// book-begin: carried
[shader("vertex")]
Carried vs_light(uint id : SV_VertexID)
{
    Water* w = push.water;
    const uint cell = id / 6, corner = id % 6;
    const uint2 at = uint2(cell % push.cells.x, cell / push.cells.x);
    static const uint2 corners[6] = {uint2(0, 0), uint2(1, 0), uint2(1, 1), uint2(0, 0), uint2(1, 1), uint2(0, 1)};
    float4 ways[3];
    for (uint i = 0; i < 3; ++i) {
        const uint2 c = at + corners[corner / 3 * 3 + i];
        ways[i] = push.net[c.y * (push.cells.x + 1) + c.x];
    }
    const float2 a = ways[1].zw - ways[0].zw, b = ways[2].zw - ways[0].zw;
    const float area = abs(a.x * b.y - a.y * b.x);
    const float2 size = w.rect.zw - w.rect.xy, step = 1.1 * size / float2(push.cells);
    const float4 way = ways[corner % 3];
    Carried o;
    o.position = float4((way.zw - w.rect.xy) / size * 2 - 1, 0, 1);
    // A triangle squeezed to a line would be infinitely bright, and a pixel has only so many of them.
    o.gathered = step.x * step.y / max(area, 0.02 * step.x * step.y);
    o.aside = way.xy - way.zw;
    return o;
}
// book-end: carried

[shader("fragment")]
float4 fs_light(Carried i) : SV_Target { return float4(i.gathered, i.aside * i.gathered, 0); }
