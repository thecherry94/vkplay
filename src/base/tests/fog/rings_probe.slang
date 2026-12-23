// The rings of rain_rings.slang at the places of a grid, for test_rain_rings.
import rain_data;
import rain_rings;

struct Probe {
    Rain* rain;
    float2 corner;
    float step;                 // metres between two places
    float height;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;
[[vk::binding(0, 1)]] RWTexture2D<float4> slopes;       // xy: slope, zw: x and z of the normal

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_rings(uint3 id : SV_DispatchThreadID)
{
    const float2 p = probe.corner + probe.step * float2(id.xy);
    const float3 at = float3(p.x, probe.height, p.y), n = ringed(*probe.rain, float3(0, 1, 0), 0.05, at, 0);
    slopes[id.xy] = float4(ring_slope(*probe.rain, at), n.xz);
}
