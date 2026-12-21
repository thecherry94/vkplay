// Step 0: one triangle, no vertex buffer. Positions and colours come from
// the vertex index.

struct VsOut {
    float4 position : SV_Position;
    float3 color : COLOR0;
};

[shader("vertex")]
VsOut vs_main(uint vertex_id : SV_VertexID)
{
    // Clip space: x right, y down, so the first vertex is the top one.
    static const float2 positions[3] = { float2(0.0, -0.5), float2(0.5, 0.5), float2(-0.5, 0.5) };
    static const float3 colors[3] = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

    VsOut o;
    o.position = float4(positions[vertex_id], 0.0, 1.0);
    o.color = colors[vertex_id];
    return o;
}

[shader("fragment")]
float4 fs_main(VsOut input) : SV_Target
{
    // Linear colour; the sRGB render target encodes it.
    return float4(input.color, 1.0);
}
