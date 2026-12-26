// Tone by area: a bright sky gets darker and a dark meadow lighter, but a cloud keeps its shape and grass its blades
// (base/local_tone.h). Everything is counted in stops above middle grey, after exposure: 0 is 18 % of white, 1 twice that.
//
// `areas` below is a curve for areas alone. A thing has its contrast by differences to what lies beside it, so what is
// asked for is: large differences follow that curve, small ones stay. This is a local Laplacian filter (Paris 2011; fast:
// Aubry 2014). For seven brightnesses the whole picture is bent by a curve that leaves everything close to that
// brightness alone. Each of the seven becomes a chain of images, each half as large as the one before. What a chain loses from
// one size to the next are the differences of that size, and each pixel takes them from the picture that was
// bent for its own brightness. Put together again from coarse to fine, they are the answer.

// Must match Eye in auto_exposure.slang.
struct Eye {
    float stops, factor;
    float seen, low;         // brightness of the scene, and of its darker part; log2, before exposure
    float warm;
    float red, green, blue;  // white balance
};
// Must match LocalTonePush in base/local_tone.h.
struct Push {
    Eye* eye;
    float2 from_size;        // pixels of the smaller images read; `measure`: of the picture
    float2 glow_size;
    uint2 to_size;           // of the image written
    float stops;             // the exposure somebody has set
    float strength;          // of the difference between areas that is taken away: this much of it above middle grey
    float glow_share;        // as in tonemap.slang
    uint options;            // of these:
    uint mistake;
    uint unused;
};
static const uint kAutomatic = 1;    // and the eye's exposure counts as well
static const uint kFinest = 2;       // the first step down, the last one up: the seven pictures are made here and never stored
static const uint kCoarsest = 4;     // the first step up: nothing is finished yet
static const uint kGlowAdded = 8;    // as in tonemap.slang
static const uint kWhite = 16;       // and there is a white balance
[[vk::push_constant]] ConstantBuffer<Push> push;

[[vk::binding(0, 0)]] Texture2D<float4> here_a;       // the picture; its brightness; or brightnesses 0 to 3 of an image of the chain
[[vk::binding(1, 0)]] Texture2D<float4> here_b;       // the glow; or brightnesses 4 to 6, and the picture itself
[[vk::binding(2, 0)]] Texture2D<float4> smaller_a;    // the same of the next smaller image,
[[vk::binding(3, 0)]] Texture2D<float4> smaller_b;
[[vk::binding(4, 0)]] Texture2D<float4> smaller_done; // and the answer there
[[vk::binding(5, 0)]] SamplerState between;           // linear, stops at the edge
[[vk::binding(6, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> to_a;
[[vk::binding(7, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> to_b;
[[vk::binding(8, 0)]] [[vk::image_format("r16f")]] RWTexture2D<float> to_one;
[[vk::binding(9, 0)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> to_two;

// Deliberate mistakes (--set break=N).
static const uint kFlat = 660, kHalo = 661, kGreyDecides = 662, kNoGlow = 663, kShifted = 664, kUnexposed = 665, kPlainEnlarging = 666,
                  kBrokenSpreads = 667, kNoLow = 669, kNearestBrightness = 670, kNoEnd = 671, kOldColours = 678;

static const float kGrey = -2.473931;                 // log2(0.18)
static const uint kCount = 7;                         // brightnesses,
static const float kStep = 1.5, kFirst = -4.5;        // stops from one to the next, and the first of them
static const float kDetail = 1.5;                     // stops: what differs by less belongs to a thing, what differs by more is another area
static const float kLimit = 14;                       // stops; what is further away from grey is black, or a lamp

// book-begin: areas
// Bright areas come closer to middle grey, dark ones closer to what the eye has got used to, and that more weakly:
// night stays night. An even picture stays as it is, whatever its brightness: then all of it is `seen` and `low`. And it ends somewhere: the
// sun and lamps are not areas that should come closer, but what they are, and black stays black.
static const float kBend = 0.75;                      // stops: the curve turns over twice this distance
static const float kLift = 0.6;                       // of `strength`, for dark areas
static const float kReach = 4.5;                      // stops: what is further away than that is moved no further

struct Middle {
    float below, above;                               // from here on areas get lighter, and from here on darker
};

Middle middle()
{
    const float exposed = push.stops + ((push.options & kAutomatic) != 0 ? push.eye->stops : 0) - kGrey;
    const float low = push.mistake == kNoLow ? -kLimit : push.eye->low + exposed;
    return { push.mistake == kGreyDecides ? kBend : min(push.eye->seen + exposed, kBend), max(low, -kBend) };
}

float bent(float d) { return d <= 0 ? 0 : d < 2 * kBend ? d * d / (4 * kBend) : d - kBend; }
float moved(float d) { return bent(d) - (push.mistake == kNoEnd ? 0 : bent(d - kReach)); }
float areas(float x, Middle m) { return x - push.strength * moved(x - m.above) + push.strength * kLift * moved(m.below - x); }
// book-end: areas

// book-begin: remap
// How the picture is bent for one brightness g: as `areas` says where it differs from g by several stops, not at all where it
// hardly does. The result is counted from areas(g). (Steeper than this bell, or stronger than kMostLocalTone, and what is a little
// brighter would come out darker.)
float remap(float x, float x_area, float g, Middle m)
{
    const float d = x - g, area = x_area - areas(g, m);
    if (push.mistake == kFlat) return area;
    if (push.mistake == kHalo) return d;
    return area + (d - area) * exp(-d * d / (2 * kDetail * kDetail));
}
// book-end: remap

struct Seven {
    float4 a;                                         // brightnesses 0 to 3,
    float4 b;                                         // 4 to 6, and the picture itself
};
Seven bend(float x, Middle m)
{
    const float area = areas(x, m);
    Seven s;
    for (uint i = 0; i < 4; ++i) s.a[i] = remap(x, area, kFirst + i * kStep, m);
    for (uint i = 4; i < kCount; ++i) s.b[i - 4] = remap(x, area, kFirst + i * kStep, m);
    s.b.w = x;
    return s;
}

// ---- Brightness, at a quarter of the width and height ----------------------------

float3 whole(float3 c)
{
    if (push.mistake == kBrokenSpreads) return c;
    return select(c > 0, min(c, 65504), float3(0));   // comparisons with "not a number" are false
}

// Four reads between pixels are the mean of 4x4 of them.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_tone_measure(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const float2 at = 4 * float2(id.xy) + 2;
    float3 c = 0;
    for (uint i = 0; i < 4; ++i) c += 0.25 * whole(here_a.SampleLevel(between, (at + float2(i % 2 == 0 ? -1 : 1, i < 2 ? -1 : 1)) / push.from_size, 0).rgb);
    if (push.glow_share > 0 && push.mistake != kNoGlow) {
        const float3 scattered = here_b.SampleLevel(between, 0.5 * at / push.glow_size, 0).rgb;
        c = (push.options & kGlowAdded) != 0 ? c + push.glow_share * scattered : lerp(c, scattered, push.glow_share);
    }
    if ((push.options & kWhite) != 0 && push.mistake != kOldColours) c *= float3(push.eye->red, push.eye->green, push.eye->blue);
    float stops = log2(max(dot(c, float3(0.2126, 0.7152, 0.0722)), 1e-10)) - kGrey;
    if (push.mistake != kUnexposed) stops += push.stops + ((push.options & kAutomatic) != 0 ? push.eye->stops : 0);
    to_one[id.xy] = push.mistake == kBrokenSpreads ? stops : clamp(stops, -kLimit, kLimit);
}

// ---- Down the chain ----------------------------------------------------------------

// book-begin: shrink
// To half the size, the nearest four pixels of a row weighed 1, 3, 3 and 1 as in the bloom. The first time each pixel has to be
// bent before it is mixed with others, so all sixteen are read.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_tone_shrink(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    Seven sum;
    sum.a = 0, sum.b = 0;
    if ((push.options & kFinest) != 0) {
        const Middle m = middle();
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                const int2 at = clamp(2 * int2(id.xy) + int2(x, y) - 1, int2(0), int2(push.from_size) - 1);
                const Seven one = bend(here_a.Load(int3(at, 0)).r, m);
                const float weight = (x % 3 == 0 ? 0.125 : 0.375) * (y % 3 == 0 ? 0.125 : 0.375);
                sum.a += weight * one.a;
                sum.b += weight * one.b;
            }
        }
    } else {
        for (uint i = 0; i < 4; ++i) {
            const float2 at = (2 * float2(id.xy) + 1 + float2(i % 2 == 0 ? -0.75 : 0.75, i < 2 ? -0.75 : 0.75)) / push.from_size;
            sum.a += 0.25 * here_a.SampleLevel(between, at, 0);
            sum.b += 0.25 * here_b.SampleLevel(between, at, 0);
        }
    }
    to_a[id.xy] = sum.a;
    to_b[id.xy] = sum.b;
}
// book-end: shrink

// ---- And up again ------------------------------------------------------------------

// The two of the seven brightnesses next to x, and how far x is on the way from one to the other.
struct Between {
    uint below, above;
    float share;
};
Between between_two(float x)
{
    float place = clamp((x - kFirst) / kStep, 0, kCount - 1.001);
    if (push.mistake == kNearestBrightness) place = floor(place + 0.5);
    const uint below = uint(place);
    return { below, min(below + 1, kCount - 1), place - below };
}
float of(float4 a, float4 b, uint i) { return i < 4 ? a[i] : b[i - 4]; }

// book-begin: grow
// What is done at half the size, blown up, and the differences that only this size has: those of the picture that was bent
// for the brightness of this pixel, or rather between the two that come closest.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_tone_grow(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const bool finest = (push.options & kFinest) != 0;
    const Middle m = middle();
    Seven here;
    if (finest) {
        here = bend(here_a.Load(int3(id.xy, 0)).r, m);
    } else {
        here.a = here_a.Load(int3(id.xy, 0));
        here.b = here_b.Load(int3(id.xy, 0));
    }
    const float x = here.b.w;
    const float2 at = (0.5 * (float2(id.xy) + 0.5) + (push.mistake == kShifted ? 0.5 : 0)) / push.from_size;
    const float4 blurred_a = smaller_a.SampleLevel(between, at, 0), blurred_b = smaller_b.SampleLevel(between, at, 0);
    float done;
    if ((push.options & kCoarsest) != 0) {
        // The smallest image, which nothing is left to compare with: its areas follow the curve. What the seven lost or won when they
        // were blurred comes on top, or there would be a wide glow along the edge of every area.
        const float blurred = blurred_b.w, area = areas(blurred, m);
        const Between p = between_two(blurred);
        done = area + lerp(of(blurred_a, blurred_b, p.below) - remap(blurred, area, kFirst + p.below * kStep, m),
                           of(blurred_a, blurred_b, p.above) - remap(blurred, area, kFirst + p.above * kStep, m), p.share);
    } else {
        done = smaller_done.SampleLevel(between, at, 0).r;
    }
    const Between p = between_two(x);
    const float4 fine_a = here.a - blurred_a, fine_b = here.b - blurred_b;
    const float answer = done + lerp(of(fine_a, fine_b, p.below), of(fine_a, fine_b, p.above), p.share);
    to_two[id.xy] = finest ? float2(x, answer - x) : float2(answer, 0);
}
// book-end: grow

// book-begin: fit
// The answer is known for blocks of 4x4 pixels, in which a leaf and the sky may meet. So no pixel is given the stops of its
// block. Over 3x3 blocks this fits a line instead: stops to add = line.x * brightness + line.y. The tone mapping asks it with the
// brightness of each pixel (a guided filter, He 2010).
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_tone_fit(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    float2 mean = 0;
    float square = 0, both = 0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float2 p = here_a.Load(int3(clamp(int2(id.xy) + int2(x, y), int2(0), int2(push.to_size) - 1), 0)).rg;
            mean += p / 9;
            square += p.x * p.x / 9;
            both += p.x * p.y / 9;
        }
    }
    const float slope = clamp((both - mean.x * mean.y) / (max(square - mean.x * mean.x, 0) + 0.01), -0.95, 1);     // -1: no contrast is left
    to_two[id.xy] = push.mistake == kPlainEnlarging ? float2(0, here_a.Load(int3(id.xy, 0)).g) : float2(slope, mean.y - slope * mean.x);
}
// book-end: fit
