// A ship for the displays, second half: lines where the surface turns, where something stands before something else, and around all of it; and faint faces (holo_shown.h). tools/space/holo_pictures.py
// does the same for everything that is drawn beforehand.

// Must match LinesPush in holo_shown.cpp.
struct Push {
    uint2 from;               // the corner of its square in the picture that is written; in those with twice as many pixels it lies twice as far
    uint2 low, high;          // what the ship fills of that square, pixels; outside there is nothing, and nobody looks
    uint size;                // of the square
    float step;               // from one pixel that was drawn to the next, where the ball around the ship reaches from -1 to 1
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float2> facing;
[[vk::binding(1, 0)]] Texture2D<float> nearness;
[[vk::binding(2, 0)]] Texture2D<float4> finer;
[[vk::binding(3, 0)]] SamplerState between_pixels;
[[vk::binding(4, 0)]] [[vk::image_format("rgba8")]] RWTexture2D<float4> marks;
[[vk::binding(5, 0)]] [[vk::image_format("r8")]] RWTexture2D<float> to;

static const uint kNoOutline = 1026;    // a deliberate mistake: nothing is drawn between the ship and what is behind it
static const int kSpare = 4;              // so many pixels that were drawn are looked at around it: more than `cs_lines` reaches

// Normal, and how near; below -1: nothing is there.
float4 drawn(int2 at)
{
    if (any(at >= int(2 * push.size))) return float4(0, 0, 0, -9);
    const int3 p = int3(at + int2(2 * push.from), 0);
    const float d = nearness.Load(p);
    if (d <= 0) return float4(0, 0, 0, -9);
    const float2 n = facing.Load(p);
    return float4(n, sqrt(saturate(1 - dot(n, n))), (d - 0.5) / 0.49);
}

// book-begin: lines
// How far q lies from the plane of p, or p from that of q: the smaller of both. Along a wall that runs away from the eye the depth changes fast, and that is no line; where a wing ends before the hull, neither plane meets the other.
float apart(float4 p, float4 q, float2 way)
{
    const float from_p = q.w - (p.w - dot(p.xy, way) / max(p.z, 0.05)), from_q = p.w - (q.w + dot(q.xy, way) / max(q.z, 0.05));
    return min(abs(from_p), abs(from_q));
}

// 0 to 1: how much of a line runs between these two. All around the ship the whole of it, where something stands before something else a little less, and where a surface turns at most half: so one sees first what ship it is, and then what is on it.
float between(float4 p, float4 q, float2 way)
{
    const bool there = p.w > -2, also = q.w > -2;
    if (there != also) return push.mistake == kNoOutline ? 0 : 1;
    if (!there) return 0;
    const float turns = 0.45 * saturate(1.9 * (0.5 * length(p.xyz - q.xyz) - 0.08));
    return max(turns, 0.85 * saturate(35 * (apart(p, q, way) - 0.008)));
}
// book-end: lines

// Of each pixel that was drawn: whether a line runs between it and the next one to the right, and the next one below; and how bright its face is.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_marks(uint3 pixel : SV_DispatchThreadID)
{
    const int2 at = int2(pixel.xy) + 2 * int2(push.low) - kSpare;
    if (any(at < 0) || any(at >= int2(2 * push.high) + kSpare) || any(at >= int(2 * push.size))) return;
    const float4 p = drawn(at);
    const float right = between(p, drawn(at + int2(1, 0)), float2(push.step, 0)), below = between(p, drawn(at + int2(0, 1)), float2(0, -push.step));
    const float face = p.w > -2 ? 0.10 + 0.22 * (1 - p.z) : 0;      // whatever turns away from the eye is brighter, as on a glass
    marks[2 * push.from + uint2(at)] = float4(right, below, face, 0);
}

// book-begin: widths
// Each mark becomes a line with soft sides: 1 4 7 7 4 1 of 24 across, and 3.6 times as much as that mean. The sampler reads two of these at once, each way.
// A line that runs down has a mark to the right in every row, and one that runs across has one below in every column; a slanting one has some of both, as many as the two short sides of its triangle are long. So its length is found as that of any other slope,
// and a wing is as bright whichever way it points. Where lines stand too close to be told apart they add up to more than one; then it gets no brighter, and at last darker again, or the grilles of an engine would be a white patch.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_lines(uint3 pixel : SV_DispatchThreadID)
{
    if (any(pixel.xy >= push.size)) return;
    const uint2 at = push.from + pixel.xy;
    if (any(pixel.xy + 2 < push.low) || any(pixel.xy >= push.high + 2)) {
        to[at] = 0;
        return;
    }
    static const float kAt[3] = {-1.7, 0, 1.7}, kWeights[3] = {5.0 / 24, 14.0 / 24, 5.0 / 24};
    const float2 one = 1 / float2(4 * push.size, 2 * push.size), middle = 2 * (float2(at) + 0.5);
    float3 mean = 0;
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 3; ++x) mean += kWeights[x] * kWeights[y] * finer.SampleLevel(between_pixels, (middle + float2(kAt[x], kAt[y])) * one, 0).rgb;
    const float light = 3.6 * length(mean.xy);
    to[at] = max(light / (1 + 0.3 * light * light), mean.z);
}
// book-end: widths

// book-begin: half
// The same picture at half the size, for wherever it is shown small. The mean alone would make its lines half as wide, so half as bright: the brightest of each four counts as much.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_half(uint3 pixel : SV_DispatchThreadID)
{
    if (any(pixel.xy >= push.size)) return;
    const int3 at = int3(2 * int2(push.from + pixel.xy), 0);
    const float a = finer.Load(at).r, b = finer.Load(at, int2(1, 0)).r, c = finer.Load(at, int2(0, 1)).r, d = finer.Load(at, int2(1, 1)).r;
    to[push.from + pixel.xy] = 0.5 * (0.25 * (a + b + c + d) + max(max(a, b), max(c, d)));
}
// book-end: half
