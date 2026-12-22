// HDR light -> display range, drawn as one triangle covering the image.

struct Push {
    float exposure;     // factor, not stops
    uint mapper;        // ToneMapper in tonemap.h
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float4> hdr;

[shader("vertex")]
float4 vs_main(uint id : SV_VertexID) : SV_Position
{
    // (-1,-1), (3,-1), (-1,3): the part outside the image is cut away.
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

// book-begin: neutral
// Khronos PBR Neutral. Leaves colours alone up to 0.76, apart from taking
// off the 4 % a non-metal reflects of white surroundings; above that it
// compresses the brightest channel towards 1 and fades to white.
float3 neutral(float3 c)
{
    const float start = 0.8 - 0.04;
    const float x = min(c.r, min(c.g, c.b));
    c -= x < 0.08 ? x - 6.25 * x * x : 0.04;
    const float peak = max(c.r, max(c.g, c.b));
    if (peak < start) return c;
    const float d = 1 - start;
    const float new_peak = 1 - d * d / (peak + d - start);
    c *= new_peak / peak;
    return lerp(c, float3(new_peak), 1 - 1 / (0.15 * (peak - new_peak) + 1));
}
// book-end: neutral

float3 aces(float3 x)
{
    x = min(x, 1000);   // the squares below must stay finite; the curve is flat long before
    return (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
}

[shader("fragment")]
float4 fs_main(float4 position : SV_Position) : SV_Target
{
    float3 c = hdr.Load(int3(int2(position.xy), 0)).rgb;
    // One NaN would spread through every later filter; stop it here.
    // Comparisons with NaN are false, so it takes the 0 as well.
    c = select(c > 0, min(c, 65504), float3(0)) * push.exposure;
    if (push.mapper == 0) c = neutral(c);
    else if (push.mapper == 1) c = aces(c);
    return float4(saturate(c), 1);
}
