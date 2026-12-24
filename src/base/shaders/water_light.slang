// What waves make of the sun on the ground of a pool: a small picture, drawn anew in every
// frame. The surface is a fine net. Each of its triangles carries the light that falls on it
// down to the bottom, bent by the slope at its corners. Where it lands smaller than it was,
// the light is that much denser; where several land on each other, their light adds up.
// So no light is lost and none invented, and the mean of the picture is 1.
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
};

// book-begin: carried
// Where the light of this point of the surface lands, given by the point through which it would have come had
// the water been still. In that way the picture covers the surface, wherever the sun stands.
float2 lands(Water* w, float2 from)
{
    const float deep = w.level.x - w.level.y, ratio = 1 / w.clearness.a;
    float3 still, waved;
    bend(-push.to_sun.xyz, float3(0, 1, 0), ratio, 0, still);
    bend(-push.to_sun.xyz, water_normal(w, from, 0, push.mistake), ratio, 0, waved);
    return from + deep * (waved.xz / max(-waved.y, 0.05) - still.xz / max(-still.y, 0.05));
}

[shader("vertex")]
Carried vs_light(uint id : SV_VertexID)
{
    Water* w = push.water;
    const uint cell = id / 6, corner = id % 6;
    const uint2 at = uint2(cell % push.cells.x, cell / push.cells.x);
    static const uint2 corners[6] = {uint2(0, 0), uint2(1, 0), uint2(1, 1), uint2(0, 0), uint2(1, 1), uint2(0, 1)};
    // The net reaches a little beyond the walls: light that lands inside may have begun there.
    const float2 size = w.rect.zw - w.rect.xy, step = 1.1 * size / float2(push.cells), first = w.rect.xy - 0.05 * size;
    float2 landed[3];
    for (uint i = 0; i < 3; ++i) landed[i] = lands(w, first + float2(at + corners[corner / 3 * 3 + i]) * step);
    const float2 a = landed[1] - landed[0], b = landed[2] - landed[0];
    const float area = abs(a.x * b.y - a.y * b.x);
    Carried o;
    const float2 place = (landed[corner % 3] - w.rect.xy) / size * 2 - 1;
    o.position = float4(place, 0, 1);
    // A triangle squeezed to a line would be infinitely bright, and a pixel has only so many of them.
    o.gathered = step.x * step.y / max(area, 0.02 * step.x * step.y);
    return o;
}
// book-end: carried

[shader("fragment")]
float4 fs_light(Carried i) : SV_Target { return float4(i.gathered, 0, 0, 0); }
