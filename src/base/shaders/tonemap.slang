// HDR light -> display range, drawn as one triangle covering the image.
import gt7_tone;

// Must match Push in tonemap.cpp.
struct Push {
    float* automatic;   // another factor, found by the GPU (auto_exposure.slang)
    float exposure;     // factor, not stops
    uint mapper;        // ToneMapper in tonemap.h
    float2 glow_size;   // pixels
    float glow_share;   // of all light, that the lens scatters (bloom.slang); 0: no glow
    uint options;       // of these:
    float2 areas_size;  // pixels
    float* white;       // white balance (auto_exposure.slang): factors for red, green and blue
};
static const uint kAutomatic = 1;       // `automatic` is there
static const uint kGlowAdded = 2;       // a deliberate mistake: light added instead of moved
static const uint kByArea = 4;          // `areas` is there
static const uint kWhite = 8;           // `white` is there
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float4> hdr;
[[vk::binding(1, 0)]] Texture2D<float4> glow;
[[vk::binding(2, 0)]] SamplerState between;
[[vk::binding(3, 0)]] Texture2D<float4> areas;      // of local_tone.slang: for each 4x4 pixels a line, from brightness to stops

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

// book-begin: warm
// Half Neutral, half what film does: the same shoulder, but each colour bends by itself. Of a very bright orange the red
// arrives at the top first and the green follows, so it turns yellow before it turns white. Neutral alone fades it to
// pink, since it adds as much blue as green. Below 0.76 both halves are the same.
float3 warm(float3 c)
{
    const float start = 0.8 - 0.04, d = 1 - start;
    const float x = min(c.r, min(c.g, c.b));
    const float3 each = c - (x < 0.08 ? x - 6.25 * x * x : 0.04);
    return 0.5 * (neutral(c) + select(each < start, each, 1 - d * d / (max(each, start) + d - start)));
}
// book-end: warm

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
    c = select(c > 0, min(c, 65504), float3(0));
    // book-begin: lens
    // A pixel of the glow is as wide as two of the picture.
    if (push.glow_share > 0) {
        const float3 scattered = glow.SampleLevel(between, 0.5 * position.xy / push.glow_size, 0).rgb;
        c = (push.options & kGlowAdded) != 0 ? c + push.glow_share * scattered : lerp(c, scattered, push.glow_share);
    }
    c *= push.exposure;
    if ((push.options & kAutomatic) != 0) c *= *push.automatic;
    if ((push.options & kWhite) != 0) c *= float3(push.white[0], push.white[1], push.white[2]);
    // book-end: lens
    // book-begin: by-area
    if ((push.options & kByArea) != 0) {
        const float2 fit = areas.SampleLevel(between, 0.25 * position.xy / push.areas_size, 0).rg;
        const float stops = clamp(log2(max(dot(c, float3(0.2126, 0.7152, 0.0722)), 1e-10) / 0.18), -14, 14);     // above middle grey
        c *= exp2(clamp(fit.x * stops + fit.y, -14, 14));
    }
    // book-end: by-area
    if (push.mapper == 0) c = neutral(c);
    else if (push.mapper == 1) c = aces(c);
    else if (push.mapper == 3) c = warm(c);
    else if (push.mapper == 4) c = gran_turismo(c);
    return float4(saturate(c), 1);
}
