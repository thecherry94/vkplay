// Asks pane_water.slang for the drops on a pane, for test_pane_drops.cpp.
import pane_water;

struct Probe {
    PaneRain rain;
    float2 from;                // the first place, in metres along right and down
    uint2 size;                 // of the grid of places
    WetPane* pane;
    float step;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;
[[vk::binding(0, 0)]] [[vk::image_format("rgba32f")]] RWTexture2D<float4> found;    // xy: lean, z: 1 if there is water

// First what runs, for all places.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_probe_tracks(uint3 id : SV_DispatchThreadID) { find_tracks(probe.rain, *probe.pane, id.x, id.y); }

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_pane_water(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= probe.size)) return;
    const Water w = water_at(around(probe.rain, *probe.pane, probe.from + float2(id.xy) * probe.step, 0), 0);
    found[id.xy] = float4(w.lean, w.there ? 1 : 0, 0);
}
