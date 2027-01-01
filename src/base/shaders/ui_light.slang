// Two soft pictures for the user interface (base/ui_light.h): what lies behind a screen, out of focus, and the glow around what
// shines. Both go the same way: to a quarter of the size, to a quarter of that, softened there, and back to the first quarter.
// All numbers are colours as the display stores them, not light: the UI is blended in those as well.

// Must match Push in ui_light.cpp.
struct Push {
    float2 ratio;       // pixels of the image read for each one of the image written
    float2 from_size;   // pixels of the image read
    uint2 to_size;      // and of the one written
    float2 spread;      // soften, glow: standard deviation, in pixels
    uint reach;         // and pairs of pixels to each side
    float strength;     // glow: from 0 to 1
    uint mistake;
    uint unused;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float4> from;
[[vk::binding(1, 0)]] SamplerState between;     // linear; beyond the edge comes the mirror image, so that nothing gets lost there
[[vk::binding(2, 0)]] [[vk::image_format("rgb10_a2")]] RWTexture2D<float4> to;
[[vk::binding(3, 0)]] Texture2D<float4> close;  // a second image. glow: what shines, as large as what is written; where the glow is laid over the picture: its wide part

// Deliberate mistakes; ui_light.h has the others.
static const uint kOneRead = 1031, kNotSoftened = 1032, kBlocks = 1033, kNoGlow = 1034, kGlowsInside = 1038;

float3 read_at(float2 position) { return from.SampleLevel(between, position / push.from_size, 0).rgb; }

// book-begin: shrink
// To a fraction of the size, which need not be a whole number. Each pixel read is shared between the two nearest ones written, by how
// close it is to each. Whatever moves over the picture so moves evenly in the small one as well, and never gets brighter or darker.
// Two neighbours are read at once: a place between them gives them the right weights.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_ui_shrink(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const float2 centre = (float2(id.xy) + 0.5) * push.ratio;
    if (push.mistake == kOneRead) {
        to[id.xy] = float4(read_at(centre), 1);
        return;
    }
    const float2 first = ceil(centre - push.ratio - 0.5) + 0.5;
    const uint2 pairs = min((uint2(ceil(2 * push.ratio)) + 1) / 2, 16);
    float3 sum = 0;
    float weights = 0;
    for (uint y = 0; y < pairs.y; ++y) {
        for (uint x = 0; x < pairs.x; ++x) {
            const float2 here = first + 2 * float2(x, y);
            const float2 one = max(0, 1 - abs(here - centre) / push.ratio), other = max(0, 1 - abs(here + 1 - centre) / push.ratio);
            const float2 both = one + other;
            const float weight = both.x * both.y;
            if (weight <= 0) continue;
            sum += weight * read_at(here + other / both);
            weights += weight;
        }
    }
    to[id.xy] = float4(sum / weights, 1);
}
// book-end: shrink

// The pixels around this one, weighed by a bell curve that is cut off after `reach` pairs to each side.
float3 softened(Texture2D<float4> image, uint2 pixel)
{
    const float2 centre = float2(pixel) + 0.5, steep = 0.5 / max(push.spread * push.spread, 1e-4);
    const int reach = push.mistake == kNotSoftened ? 0 : int(min(push.reach, 4));
    float3 sum = 0;
    float weights = 0;
    for (int y = -reach; y <= reach; ++y) {
        for (int x = -reach; x <= reach; ++x) {
            const float2 pair = abs(float2(x, y)), side = sign(float2(x, y));
            const float2 inner = max(2 * pair - 1, 0), outer = 2 * pair;    // pixels away; the middle one is its own pair
            const float2 one = exp(-steep * inner * inner) * abs(side), other = exp(-steep * outer * outer);
            const float2 both = one + other;
            const float weight = both.x * both.y;
            if (weight <= 0) continue;
            sum += weight * image.SampleLevel(between, (centre + side * (inner * one + outer * other) / both) / float2(push.to_size), 0).rgb;
            weights += weight;
        }
    }
    return sum / weights;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_ui_soften(uint3 id : SV_DispatchThreadID)
{
    if (all(id.xy < push.to_size)) to[id.xy] = float4(softened(from, id.xy), 1);
}

// book-begin: grow
// To the larger size by a cubic curve through 4 x 4 pixels, which four reads give. Straight lines between the pixels would do with
// fewer, and one would see them: as a pattern of squares in everything that should be smooth.
float3 grown(float2 at)
{
    const float2 position = at * push.from_size;
    if (push.mistake == kBlocks) return read_at(floor(position) + 0.5);
    const float2 middle = floor(position - 0.5) + 0.5, f = position - middle, g = 1 - f;
    const float2 w0 = g * g * g / 6, w1 = (4 - 6 * f * f + 3 * f * f * f) / 6, w3 = f * f * f / 6, w2 = 1 - w0 - w1 - w3;
    const float2 low = w0 + w1, high = w2 + w3, a = middle - 1 + w1 / low, b = middle + 1 + w3 / high;
    return low.y * (low.x * read_at(a) + high.x * read_at(float2(b.x, a.y))) + high.y * (low.x * read_at(float2(a.x, b.y)) + high.x * read_at(b));
}
// book-end: grow

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_ui_grow(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    to[id.xy] = float4(grown((float2(id.xy) + 0.5) / float2(push.to_size)), 1);
}

// book-begin: glow
// The glow: a narrow part, and a wide one.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_ui_glow(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.to_size)) return;
    const float3 wide = grown((float2(id.xy) + 0.5) / float2(push.to_size)), narrow = softened(close, id.xy);
    // Where everything around is bright already there is none, or the dark words in a bright row would turn grey. The narrow part knows that
    // within thin strokes only. But beside a row less than half of what the wide part sees is bright, however close one is, and in a row more.
    const float around = max(narrow.r, max(narrow.g, narrow.b)), farther = max(wide.r, max(wide.g, wide.b));
    const float outside = push.mistake == kGlowsInside ? 1 : saturate(1 - 1.6 * around) * (1 - smoothstep(0.4, 0.55, farther));
    to[id.xy] = float4(push.mistake == kNoGlow ? float3(0) : push.strength * outside * (0.55 * narrow + 0.45 * wide), 1);
}
// book-end: glow

struct Inside {
    float4 position : SV_Position;
    float2 at : TEXCOORD0;      // from 0 to 1 over the picture
};
// book-begin: tiles
// The picture in tiles of 4 x 4 pixels of the smallest image, 64 x 64 of a picture with 1440 lines. Most of them are far from everything that
// shines, and drawing nothing there is cheaper than adding nothing: such a tile becomes a point.
static const int kTile = 4;

[shader("vertex")]
Inside vs_ui_glow(uint id : SV_VertexID)
{
    uint2 size;
    close.GetDimensions(size.x, size.y);        // here the wide part of the glow
    const uint2 tiles = (size + kTile - 1) / kTile;
    const uint tile = id / 6, corner = id % 6;
    const int2 first = int2(tile % tiles.x, tile / tiles.x) * kTile;
    // What a pixel gets comes from up to two pixels farther out. Four are read at once.
    float3 light = 0;
    for (int y = 0; y < kTile / 2 + 2; ++y) {
        for (int x = 0; x < kTile / 2 + 2; ++x) light += close.SampleLevel(between, float2(first - 1 + 2 * int2(x, y)) / float2(size), 0).rgb;
    }
    const bool dark = all(light <= 0);
    const uint2 along = uint2(corner == 1 || corner == 2 || corner == 4, corner == 2 || corner == 4 || corner == 5);
    const float2 at = min(float2(first + int2(along) * kTile) / float2(size), 1);
    return {float4(dark ? float2(-2) : at * 2 - 1, 0, 1), at};
}
// book-end: tiles

// Laid over the finished picture. Each colour gets that share of what it lacks to full brightness: blending does that.
[shader("fragment")]
float4 fs_ui_glow(Inside inside) : SV_Target
{
    const float3 glow = from.SampleLevel(between, inside.at, 0).rgb;
    if (all(glow <= 0)) discard;
    return float4(glow, 0);
}
