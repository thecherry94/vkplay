// Light scattered in a lens: the picture blurred by a chain of images, each
// half as large as the one before (base/bloom.h). First down the chain, then
// back up, where every image gets mixed with all the blurrier ones.
//
// No light is made or lost on the way. A read between pixels gives each of the
// four nearest its share, and with the distances below every pixel gives
// away exactly as much as every other, wherever it lies.

// Must match BloomPush in base/bloom.h.
struct Push {
    float2 from_end;     // where the picture ends in the image read; pixels, perhaps in the middle of one
    float2 from_size;    // pixels of the image read
    uint2 to_size;       // of the image written
    float blurrier;      // up: share of the light that comes from the blurrier images
    uint small_format;   // the image written holds 11, 11 and 10 bits
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float4> from;
[[vk::binding(1, 0)]] SamplerState between;      // linear, stops at the edge
[[vk::binding(2, 0)]] [[vk::image_format("r11f_g11f_b10f")]] RWTexture2D<float4> to;

// Deliberate mistakes (--set break=N); bloom.h has the others.
static const uint kHalfPixelOff = 111, kOneRead = 112, kNoMirror = 113, kBrokenPixelSpreads = 114;

static const float kBrightest = 64512;   // the largest number all three channels of the format hold

// Light at a place between pixels. Beyond the end of the picture comes its
// mirror image: what would be scattered out of the picture stays in it.
float3 read_at(float2 position)
{
    const float2 inside = push.mistake == kNoMirror ? position : min(position, 2 * push.from_end - position);
    const float3 c = from.SampleLevel(between, inside / push.from_size, 0).rgb;
    if (push.mistake == kBrokenPixelSpreads) return c;
    // One pixel that is not a number would otherwise blacken a large part of
    // the picture. Comparisons with such a value are false.
    return select(c > 0, min(c, kBrightest), float3(0));
}

float3 four_reads(float2 centre, float distance)
{
    if (push.mistake == kHalfPixelOff) centre += 0.5;
    return 0.25 * (read_at(centre + float2(-distance, -distance)) + read_at(centre + float2(distance, -distance)) +
                   read_at(centre + float2(-distance, distance)) + read_at(centre + float2(distance, distance)));
}

// book-begin: rounding
// The format keeps 6 bits behind the first digit of red and green, 5 of blue.
// Vulkan lets a GPU simply cut off the rest. Thirteen passes would then lose
// 3 % of the glow, and 6 % of its blue. Rounded here to numbers the format
// holds exactly, nothing is left to cut off.
float4 stored(float3 c)
{
    if (push.small_format == 0) return float4(c, 1);
    const uint3 dropped = uint3((1 << 17) - 1, (1 << 17) - 1, (1 << 18) - 1);     // of the 23 bits of a 32-bit number
    return float4(asfloat((asuint(c) + (dropped + 1) / 2) & ~dropped), 1);
}
// book-end: rounding

// book-begin: down
// To half the size. Four reads weigh the nearest four pixels of a row 1, 3, 3
// and 1. The plain average of 2x2 pixels, one read, would let the glow
// of a small light pulse while the light moves across the pixels.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_bloom_down(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const float2 centre = 2 * float2(id.xy) + 1;
    to[id.xy] = stored(four_reads(centre, push.mistake == kOneRead ? 0 : 0.75));
}
// book-end: down

// book-begin: up
// Back to twice the size, and mixed with what this image already holds.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_bloom_up(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const float3 blurrier = four_reads(0.5 * (float2(id.xy) + 0.5), 0.5);
    to[id.xy] = stored(lerp(to[id.xy].rgb, blurrier, push.blurrier));
}
// book-end: up
