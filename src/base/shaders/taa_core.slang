// Temporal anti-aliasing with upscaling: one output pixel, from this frame's
// samples and what earlier frames have collected. Without a word about where
// the pictures come from, so that a test can run it without a GPU; the pass
// itself is taa.slang.
//
// Sources: Karis 2014, "High Quality Temporal Supersampling" (nearest
// neighbour's motion, clipping in YCoCg, weighting by brightness); Salvi
// 2016, "An Excursion in Temporal Supersampling" (variance clipping); Yang,
// Liu and Salvi 2020, "A Survey of Temporal Antialiasing Techniques"
// (samples weighted by their distance to the output pixel, counted history).
module taa_core;

import half_float;

// Must match Push in taa.cpp.
public struct TaaParams {
    public uint4 size;               // xy: render size, zw: output size
    public float4 jitter;            // xy: of this frame, zw: of the previous one; render pixels
    public float4 previous_depth;    // previous_depth_terms in base/motion.h
    public float exposure;           // factor
    public uint has_history;
    public uint mistake;             // deliberate, see below
    public uint things_move;         // 0: `came` is never asked for
    public float4 previous_ahead;    // previous_depth_of_moved in base/motion.h
};

// Positions are pixels; every pixel asked for lies inside its picture.
public interface ITaaPictures {
    float3 color(int2 pixel);             // of this frame, at render size
    float depth(int2 pixel);
    float2 motion(int2 pixel);
    float3 came(int2 pixel);              // how far the point has moved through the world since the last frame
    float previous_depth(int2 pixel);
    float4 history(float2 position);      // at output size, interpolated between the 4 nearest pixels
    float known(float2 position);         // of this frame's TaaChange, at half the render size, interpolated; only if things_move
    float2 swings(int2 pixel);            // of the previous frame's
};

// The size at which the first pass works.
public uint2 taa_half(uint2 size) { return (size + 1) / 2; }

// What the first pass finds out for each 2 x 2 pixels of the rendered picture,
// if anything moves; kept for the next frame.
public struct TaaChange {
    public float known;     // how much of the past still holds: 1 all, 0 nothing
    public float2 swings;   // how far the light usually goes up, and down, from what the past says
};

// To be kept in a 16-bit image, and rounded for that.
public struct TaaPixel {
    public float3 color;
    public float weight;    // how much light samples count that are in it
};

// Deliberate mistakes (break=N in the model scene; motion.h and
// model_scene.cpp have the others).
static const uint kMotionSign = 40, kNeverReject = 42, kHalfPixelOff = 44, kJitterIgnored = 45, kPlainAverage = 48,
                  kMovementIgnored = 105, kNoiseIsChange = 176;

// ---- Colours ----------------------------------------------------------------
static const float kBrightest = 65504;   // of a 16-bit float

// NaN, negative and infinite values end here. A comparison with NaN is false.
float3 plain_numbers(float3 c)
{
    return select(c > 0, min(c, kBrightest), float3(0));
}

// book-begin: weighted-space
// Averages are taken of c / (1 + brightness), as brightness and two colour
// differences (YCoCg). In plain light one glint of 1000 among 100 samples of
// 0 averages to 10: white, and gone in the next frame. Here it counts as 1.
float3 to_space(float3 c, TaaParams p)
{
    c = min(c * p.exposure, kBrightest);
    const float y = dot(c, float3(0.25, 0.5, 0.25));
    const float3 ycocg = float3(y, 0.5 * (c.r - c.b), 0.5 * c.g - 0.25 * (c.r + c.b));
    return p.mistake == kPlainAverage ? ycocg : ycocg / (1 + y);
}

float3 from_space(float3 s, TaaParams p)
{
    const float3 c = float3(s.x + s.y - s.z, s.x + s.z, s.x - s.y - s.z);
    const float undo = p.mistake == kPlainAverage ? 1 : 1 / max(1 - s.x, 1 / kBrightest);
    return round_to_half(float4(plain_numbers(c * undo / p.exposure), 0)).rgb;
}
// book-end: weighted-space

// ---- History -----------------------------------------------------------------
// book-begin: catmull-rom
// The four weights of a Catmull-Rom curve between the second and the third
// of four pixels. They pass through the pixels and keep edges sharp, where
// interpolating in a straight line would blur a little more every frame.
public void catmull_rom(float2 f, out float2 w0, out float2 w1, out float2 w2, out float2 w3)
{
    w0 = f * (-0.5 + f * (1 - 0.5 * f));
    w1 = 1 + f * f * (-2.5 + 1.5 * f);
    w2 = f * (0.5 + f * (2 - 1.5 * f));
    w3 = f * f * (-0.5 + 0.5 * f);
}

// 16 pixels with 9 reads: the two in the middle are read as one, from the
// place between them where the GPU's own interpolation gives their ratio.
float3 sharp_history<P : ITaaPictures>(P pictures, float2 position, float2 size)
{
    const float2 centre = floor(position - 0.5) + 0.5;
    float2 w0, w1, w2, w3;
    catmull_rom(position - centre, w0, w1, w2, w3);
    const float2 middle = w1 + w2;
    const float2 at[3] = { centre - 1, centre + w2 / middle, centre + 2 };
    const float2 weight[3] = { w0, middle, w3 };
    float3 sum = 0;
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x) {
            const float2 from = clamp(float2(at[x].x, at[y].y), 0.5, size - 0.5);
            sum += weight[x].x * weight[y].y * pictures.history(from).rgb;
        }
    }
    return plain_numbers(sum);   // the curve can dip below zero beside something bright
}
// book-end: catmull-rom

// book-begin: disocclusion
// Was the surface at `pixel` hidden in the previous picture? Its depth back
// then is calculated and compared with what was there. Nearer things in all
// four pixels around the place: they were in front of it.
bool was_hidden<P : ITaaPictures>(P pictures, int2 pixel, float2 motion, TaaParams p)
{
    const float2 size = float2(p.size.xy);
    const float2 ndc = (float2(pixel) + 0.5) / size * 2 - 1;
    const float depth = pictures.depth(pixel);
    float divisor = p.previous_depth.x + dot(p.previous_depth.yz, ndc) + p.previous_depth.w * depth;
    if (p.things_move != 0 && p.mistake != kMovementIgnored) divisor -= dot(p.previous_ahead.xyz, pictures.came(pixel)) * depth;
    if (!(divisor > 0)) return true;      // it was behind the camera
    const float expected = depth / divisor;

    // Where in the previous picture, whose own jitter shifted it.
    const float2 then = float2(pixel) + 0.5 - p.jitter.xy + motion + p.jitter.zw;
    const int2 corner = int2(floor(then - 0.5));
    for (int i = 0; i < 4; ++i) {
        const int2 at = clamp(corner + int2(i & 1, i >> 1), int2(0), int2(p.size.xy) - 1);
        if (pictures.previous_depth(at) <= expected * 1.02) return false;   // greater is nearer
    }
    return true;
}
// book-end: disocclusion

// book-begin: light-changed
// Things that move cast shadows on things that do not. The ground's motion
// vector says that all is as it was, and on grainy ground no single old
// colour is out of place. But the grain cancels out in the mean of 16
// pixels, and the shadow does not: that mean is compared with the old
// picture's in the same place.
//
// The first two numbers are a compromise, found with test_taa: smaller ones let
// shadows follow faster, larger ones calm light that wavers.
static const float kGrain = 0.1;         // the mean of 16 is this uncertain, in standard deviations of one,
static const float kFlicker = 0.03;      // and light this unsteady, as a share of the brightness
static const float kUsual = 8;           // or this many times further than it usually swings,
static const float kSwingFrames = 8;     // which is a mean of about so many frames

// Noisy light goes up and down from what the past says. A shadow goes one way,
// and the past is right again as soon as it has been given up. So both ways are
// remembered apart, and the smaller one is what is usual here.
//
// This is about areas, so half the size is enough: `block` stands for 2 x 2
// pixels of the rendered picture and looks at 4 x 4.
public TaaChange taa_compare<P : ITaaPictures>(P pictures, int2 block, TaaParams p)
{
    TaaChange o;
    o.known = 1;
    o.swings = 0;
    if (p.has_history == 0) return o;

    const int2 last = int2(p.size.xy) - 1;
    const float2 output_size = float2(p.size.zw), scale = float2(p.size.xy) / output_size;
    float3 mean = 0, square = 0;
    float count = 0, front_depth = -1;
    int2 front = min(2 * block, last);
    for (int i = 0; i < 16; ++i) {
        const int2 step = int2(i & 3, i >> 2) - 1, at = 2 * block + step;
        if (any(at < 0) || any(at > last)) continue;
        const float3 c = to_space(plain_numbers(pictures.color(at)), p);
        mean += c;
        square += c * c;
        count += 1;
        if (any(step < 0) || any(step > 1)) continue;
        const float depth = pictures.depth(at);
        if (depth > front_depth) {
            front = at;
            front_depth = depth;
        }
    }
    mean /= count;
    const float3 deviation = sqrt(max(square / count - mean * mean, 0));

    // Where the middle of the 16 was. Four reads around it, each between four
    // pixels, are the mean of the same 16.
    const float2 then = 2 * float2(block) + 1 + pictures.motion(front);
    if (!(all(then >= 0) && all(then <= float2(p.size.xy)))) return o;      // false for NaN
    float3 before = 0;
    for (int i = 0; i < 4; ++i) {
        const float2 place = (then - p.jitter.xy + float2((i & 1) * 2 - 1, (i >> 1) * 2 - 1)) / scale;
        before += 0.25 * to_space(plain_numbers(pictures.history(clamp(place, 0.5, output_size - 0.5)).rgb), p);
    }

    // How far is it off, and which way does the colour go that is off the most?
    const float3 off = (mean - before) / (kGrain * deviation + kFlicker * max(mean.x, before.x) + 1e-4), size = abs(off);
    const float most = min(max(size.x, max(size.y, size.z)), 100);
    const bool up = (size.x >= most ? off.x : size.y >= most ? off.y : off.z) > 0;

    // Four neighbours tell more than one pixel. The smaller first and then the
    // mean: at a shadow's edge one of them goes up and the next one down.
    const int2 there = int2(then / 2), last_block = int2(taa_half(p.size.xy)) - 1;
    const float2 swings = min(pictures.swings(clamp(there, int2(0), last_block)), 100);
    float smaller = 0;
    for (int i = 0; i < 4; ++i) {
        const int2 at = there + 2 * int2(i & 1, i >> 1) - 1;
        const float2 others = min(pictures.swings(clamp(at, int2(0), last_block)), 100);
        smaller += 0.25 * min(others.x, others.y);
    }
    const float usual = p.mistake == kNoiseIsChange ? 0 : kUsual * smaller;
    o.known = 1 - saturate((most - max(usual, 1)) / 2);
    o.swings = lerp(swings, most * float2(up ? 1 : 0, up ? 0 : 1), 1 / kSwingFrames);
    o.swings = lerp(min(o.swings.x, o.swings.y), o.swings, o.known);        // what has been given up does not count
    return o;
}
// book-end: light-changed

// book-begin: resolve
public TaaPixel taa_resolve<P : ITaaPictures>(P pictures, uint2 pixel, TaaParams p)
{
    const int2 last = int2(p.size.xy) - 1;
    const float2 output_size = float2(p.size.zw);
    const float2 scale = float2(p.size.xy) / output_size;   // render pixels per output pixel
    const float2 jitter = p.mistake == kJitterIgnored ? float2(0) : p.jitter.xy;

    // This output pixel's centre, in render pixels. Because the picture was
    // shifted by the jitter, pixel i holds what belongs at i + 0.5 - jitter.
    float2 centre = (float2(pixel) + 0.5) * scale;
    if (p.mistake == kHalfPixelOff) centre += 0.5;
    const int2 nearest = clamp(int2(floor(centre + jitter)), int2(0), last);

    float3 sum = 0, wide_sum = 0, mean = 0, square = 0;
    float weight = 0, wide_weight = 0, count = 0;
    int2 front = nearest;
    float front_depth = pictures.depth(nearest);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int2 at = nearest + int2(x, y);
            if (any(at < 0) || any(at > last)) continue;
            const float3 c = to_space(plain_numbers(pictures.color(at)), p);
            // A Gauss curve, close to the Blackman-Harris filter of 3.3
            // output pixels that Karis uses: samples far from the centre
            // count for little.
            const float2 away = float2(at) + 0.5 - jitter - centre;
            const float2 away_output = away / scale;
            const float w = exp(-2.29 * dot(away_output, away_output)), wide = exp(-2.29 * dot(away, away));
            sum += w * c;
            weight += w;
            wide_sum += wide * c;
            wide_weight += wide;
            mean += c;
            square += c * c;
            count += 1;
            const float depth = pictures.depth(at);
            if (depth > front_depth) {
                front = at;
                front_depth = depth;
            }
        }
    }

    // On its own, a frame that is to be enlarged has a sample near only some
    // of the output pixels. The wide filter fills the gaps between them, and
    // `weight` remembers how little it knew.
    TaaPixel o;
    const float3 alone = wide_sum / wide_weight;
    o.color = from_space(alone, p);
    o.weight = clamp(weight, 1e-4, 16);
    if (p.has_history == 0) return o;

    // The motion of the nearest of the nine, so that the smoothed edge of a
    // thing in front moves with it and not with what is behind.
    float2 motion = pictures.motion(front);
    if (p.mistake == kMotionSign) motion = -motion;
    const float2 from = float2(pixel) + 0.5 + motion / scale;
    const bool inside = all(from >= 0) && all(from <= output_size);   // false for NaN
    if (!inside) return o;
    if (p.mistake != kNeverReject && was_hidden(pictures, front, motion, p)) return o;

    // What does not move may collect more samples, and is trusted further.
    const float moving = saturate(2 * length(motion / scale));
    float3 history = to_space(sharp_history(pictures, from, output_size), p);

    // Variance clipping: a colour unlike anything around this pixel now is
    // old. It is pulled towards the mean until it is `reach` standard
    // deviations away. None of 9 numbers can be more than 2.83 from their
    // mean, so 3 keeps every colour that is still there.
    float known = 1;        // how much of the past still holds
    if (p.mistake != kNeverReject) {
        const float reach = lerp(3, 1.25, moving);
        mean /= count;
        const float3 deviation = sqrt(max(square / count - mean * mean, 0));
        if (p.things_move != 0 && p.mistake != kMovementIgnored) known = pictures.known((centre + jitter) / 2);
        const float3 extent = reach * deviation + 1e-4;
        const float3 off = (history - mean) / extent;
        const float beyond = max(abs(off.x), max(abs(off.y), abs(off.z)));
        if (beyond > 1) history = mean + (history - mean) / beyond;
    }

    // The mean of all samples so far, each with its weight. The limit turns
    // it into a mean that slowly forgets.
    const float collected = pictures.history(clamp(from, 0.5, output_size - 0.5)).a;
    const float past = collected > 0 ? min(collected, lerp(48, 12, moving)) * known : 0;
    if (!(past > 0)) return o;
    o.color = from_space((history * past + sum) / (past + weight), p);
    o.weight = min(past + weight, 64);
    return o;
}
// book-end: resolve
