// What waves make of the sun on the ground of a pool: a small picture, drawn anew in every
// frame. The surface is a fine net. Each of its triangles carries the light that falls on it
// down to the bottom, bent by the slope at its corners. Where it lands smaller than it was,
// the light is that much denser; where several land on each other, their light adds up.
// So no light is lost and none invented, and the mean of the picture is 1. With the light goes
// where it came in: from there one has to look whether something stands in the sun, so
// that the edge of a shadow trembles with the waves above it.
import clear;
import water;

// Must match Push in base/water.cpp.
struct Push {
    Water* water;
    uint2 cells;
    float4 to_sun;
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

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
    // The net reaches a little beyond the walls: light that lands inside may have begun there.
    const float2 size = w.rect.zw - w.rect.xy, step = 1.1 * size / float2(push.cells), first = w.rect.xy - 0.05 * size;
    float2 landed[3], from[3];
    for (uint i = 0; i < 3; ++i) {
        from[i] = first + float2(at + corners[corner / 3 * 3 + i]) * step;
        landed[i] = lands(w, push.to_sun.xyz, from[i], push.mistake);
    }
    const float2 a = landed[1] - landed[0], b = landed[2] - landed[0];
    const float area = abs(a.x * b.y - a.y * b.x);
    Carried o;
    const float2 place = (landed[corner % 3] - w.rect.xy) / size * 2 - 1;
    o.position = float4(place, 0, 1);
    // A triangle squeezed to a line would be infinitely bright, and a pixel has only so many of them.
    o.gathered = step.x * step.y / max(area, 0.02 * step.x * step.y);
    o.aside = from[corner % 3] - landed[corner % 3];
    return o;
}
// book-end: carried

[shader("fragment")]
float4 fs_light(Carried i) : SV_Target { return float4(i.gathered, i.aside * i.gathered, 0); }
